/* ROM-free services; signatures follow Hollyhock-3 sdk/os headers.
 * Not the Casio OS. Unsupported writes fail explicitly. */
#include "abi.h"
#define SCIF_TX (*(volatile uint8_t *)0xa441000cu)

/* HH3 can leave the hardware FIFO active when returning to the launcher. */
static void serial_byte(uint8_t byte) {
    while ((*(volatile uint16_t *)0xa441001cu >> 8) >= 16) {
    }
    SCIF_TX = byte;
}

void serial(const char *s) {
    while (*s) {
        if (*s == '\n')
            serial_byte('\r');
        serial_byte(*s++);
    }
}

void hex(uint32_t n) {
    for (int i = 28; i >= 0; i -= 4)
        serial_byte("0123456789abcdef"[(n >> i) & 15]);
}

void halt(void) {
    for (;;)
        __asm__ volatile("sleep");
}

void *copy(void *d, const void *s, size_t n) {
    uint8_t *a = d;
    const uint8_t *b = s;
    while (n--)
        *a++ = *b++;
    return d;
}

void *zero(void *d, int c, size_t n) {
    uint8_t *a = d;
    while (n--)
        *a++ = (uint8_t)c;
    return d;
}

void *memcpy(void *d, const void *s, size_t n) {
    return copy(d, s, n);
}

void *memset(void *d, int c, size_t n) {
    return zero(d, c, n);
}

static unsigned slen(const char *s) {
    unsigned n = 0;
    while (s[n])
        n++;
    return n;
}

static int eq(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int prefix(const char *a, const char *b) {
    while (*b)
        if (*a++ != *b++)
            return 0;
    return 1;
}

/* ClassPad malloc ABI: a 4-byte PAYLOAD size immediately before the
 * returned pointer. Only FREE blocks overlay the first payload word with
 * a next pointer. gint's HH3 realloc directly reads that size word and may
 * return a split tail via Mem_Free, so an 8-byte private header is wrong. */
struct block {
    uint32_t size;
    struct block *next;
};
static struct block *free_head;
static uintptr_t heap_end;
struct block **free_list_head = &free_head;

static uintptr_t block_end(const struct block *b) {
    return (uintptr_t)b + 4u + b->size;
}

void init_heap(uint32_t app_entry) {
    heap_end = app_entry >= HIGH_APP_START ? HIGH_APP_START : HEAP_END;
    free_head = (void *)HEAP_START;
    free_head->size = heap_end - HEAP_START - 4u;
    free_head->next = 0;
}

void *os_malloc(size_t n) {
    if (!n || n > heap_end - HEAP_START - 4u)
        return 0;
    n = (n + 3u) & ~3u;
    struct block **link = &free_head;
    while (*link) {
        struct block *b = *link;
        if (b->size >= n) {
            uint32_t remaining = b->size - n;
            if (remaining >= 8u) {
                /* Match the original allocator: split from the high end. */
                b->size = remaining - 4u;
                b = (void *)block_end(b);
                b->size = n;
            } else {
                *link = b->next;
            }
            return (uint8_t *)b + 4u;
        }
        link = &b->next;
    }
    serial("PE: OOM\n");
    return 0;
}

void os_free(void *p) {
    if (!p)
        return;
    uintptr_t addr = (uintptr_t)p;
    if ((addr & 3u) || addr < HEAP_START + 4u || addr >= heap_end) {
        serial("PE: invalid free pointer\n");
        halt();
    }
    struct block *b = (void *)(addr - 4u);
    if (b->size < 4u || (b->size & 3u) || b->size > heap_end - addr) {
        serial("PE: invalid free size\n");
        halt();
    }
    struct block **link = &free_head, *prev = 0;
    while (*link && (uintptr_t)*link < (uintptr_t)b) {
        prev = *link;
        link = &prev->next;
    }
    if ((*link && block_end(b) > (uintptr_t)*link) ||
        (prev && block_end(prev) > (uintptr_t)b)) {
        serial("PE: overlapping free\n");
        halt();
    }
    b->next = *link;
    *link = b;
    if (b->next && block_end(b) == (uintptr_t)b->next) {
        b->size += 4u + b->next->size;
        b->next = b->next->next;
    }
    if (prev && block_end(prev) == (uintptr_t)b) {
        prev->size += 4u + b->size;
        prev->next = b->next;
    }
}

void *os_sbrk(long n) {
    (void)n;
    return (void *)-1;
}

int os_sbrk_mode(int n) {
    (void)n;
    return 1;
}
static const struct fs_header *fs = (const void *)FS_ADDR;
static const struct fs_entry *entries = (const void *)(FS_ADDR + sizeof(struct fs_header));
/* PEFS remains immutable. Opt-in volatile overlay in the reserved RAM
 * above both heap profiles. The host can snapshot this documented format.
 * One writer at a time; each growth allocates from a bounded arena.
 * Files and directories are only visible under the guest fixture root. */
#define RW_MAX 16u
#define RW_DATA 4096u

struct rw_entry {
    char path[128];
    uint32_t state, size, offset, capacity;
};

struct rw_header {
    uint32_t magic, version, generation, used;
    struct rw_entry entries[RW_MAX];
    uint32_t active_writer; /* host snapshot must wait for close */
};

_Static_assert(sizeof(struct rw_entry) == 144, "overlay wire ABI");
_Static_assert(sizeof(struct rw_header) <= RW_DATA, "overlay metadata");
static struct rw_header *const rw = (void *)RW_ADDR;
static unsigned rw_enabled;

static struct {
    const struct fs_entry *e;
    struct rw_entry *w;
    unsigned pos, flags;
} fd[32];

static int writer;

static int valid_fd(int n) {
    return n >= 3 && n < 32 && (fd[n].e || fd[n].w);
}

static int path_safe(const char *p) {
    if (!*p)
        return 0;
    while (*p) {
        const char *q = p;
        while (*p && *p != '/') {
            unsigned c = (unsigned char)*p;
            if (c < 32 || c > 126 || c == ':')
                return 0;
            p++;
        }
        if ((p - q == 1 && q[0] == '.') || (p - q == 2 && q[0] == '.' && q[1] == '.'))
            return 0;
        if (*p)
            p++;
    }
    return 1;
}

static struct rw_entry *rw_lookup(const char *name) {
    if (!rw_enabled)
        return 0;
    for (unsigned i = 0; i < RW_MAX; i++)
        if (rw->entries[i].state && eq(rw->entries[i].path, name))
            return &rw->entries[i];
    return 0;
}

static struct rw_entry *rw_create(const char *name, unsigned state) {
    for (unsigned i = 0; i < RW_MAX; i++)
        if (!rw->entries[i].state) {
            struct rw_entry *e = &rw->entries[i];
            zero(e, 0, sizeof(*e));
            copy(e->path, name, slen(name) + 1);
            e->state = state;
            return e;
        }
    return 0;
}

static unsigned file_size(int n) {
    return fd[n].w ? fd[n].w->size : fd[n].e->size;
}

static const void *file_data(int n) {
    return fd[n].w ? (const void *)(RW_ADDR + fd[n].w->offset)
                   : (const void *)(FS_ADDR + fd[n].e->offset);
}

static int reserve(struct rw_entry *e, unsigned size) {
    if (size <= e->capacity)
        return 0;
    if (size > RW_SIZE - RW_DATA)
        return -13;
    unsigned cap = (size + 4095u) & ~4095u;
    if (e->capacity && e->offset + e->capacity == rw->used) {
        if (cap > RW_SIZE - e->offset)
            return -13;
        rw->used = e->offset + cap;
        e->capacity = cap;
        return 0;
    }
    if (cap > RW_SIZE - rw->used)
        return -13;
    unsigned off = rw->used;
    rw->used += cap;
    if (e->size)
        copy((void *)(RW_ADDR + off), (const void *)(RW_ADDR + e->offset), e->size);
    e->offset = off;
    e->capacity = cap;
    return 0;
}

static void published(void) {
    rw->generation++;
}

static struct {
    unsigned active, index;
    char dir[128], pattern[128];
} find[8];

void init_fs(void) {
    rw_enabled = ((const struct boot_info *)BOOT_ADDR)->rw_enable == RW_MAGIC;
    if (rw_enabled) {
        zero(rw, 0, RW_DATA);
        rw->magic = RW_MAGIC;
        rw->version = 1;
        rw->used = RW_DATA;
        serial("PE: writable fls0 overlay enabled\n");
    }
    if (fs->magic != 0x50454653u || fs->size > FS_LIMIT - FS_ADDR || fs->size < sizeof(*fs) ||
        fs->count > (fs->size - sizeof(*fs)) / sizeof(*entries)) {
        serial("PE: invalid filesystem\n");
        halt();
    }
}

static int normalize(const char *in, char *out) {
    while (*in == '\\' || *in == '/')
        in++;
    if (prefix(in, "fls0") && (in[4] == '/' || in[4] == '\\' || !in[4]))
        in += 4;
    while (*in == '\\' || *in == '/')
        in++;
    unsigned n = 0;
    while (*in) {
        char c = *in++;
        if (c == '\\')
            c = '/';
        if (n >= 127)
            return -1;
        if (c == '/' && (!n || out[n - 1] == '/'))
            continue;
        out[n++] = c;
    }
    while (n && out[n - 1] == '/')
        n--;
    out[n] = 0;
    return 0;
}

static const struct fs_entry *lookup(const char *path) {
    char name[128];
    if (normalize(path, name))
        return 0;
    for (unsigned i = 0; i < fs->count; i++)
        if (eq(entries[i].path, name))
            return entries + i;
    return 0;
}

static int parent_ok(const char *name) {
    char parent[128];
    copy(parent, name, slen(name) + 1);
    unsigned n = slen(parent);
    while (n && parent[n - 1] != '/')
        n--;
    if (!n)
        return 1;
    parent[n - 1] = 0;
    struct rw_entry *w = rw_lookup(parent);
    if (w)
        return w->state == 2;
    const struct fs_entry *e = lookup(parent);
    return e && e->directory;
}

int os_open(const char *path, int flags) {
    serial("PE: File_Open ");
    serial(path);
    serial("\n");
    if (flags == 0)
        flags = 1; /* preserve old stub read-open behavior */
    if (flags & ~0x17 || !(flags & 3))
        return -2;
    if (!rw_enabled && (flags & ~1))
        return -5;
    char name[128];
    if (normalize(path, name) || !path_safe(name))
        return -2;
    struct rw_entry *w = rw_lookup(name);
    const struct fs_entry *e = lookup(name);
    if ((w && w->state == 2) || (!w && e && e->directory))
        return -15;
    if (w && w->state == 3) {
        w = 0;
        e = 0;
    }
    int n;
    for (n = 3; n < 32 && valid_fd(n); n++) {
    }
    if (n == 32)
        return -17;
    if (flags & 2) {
        if (writer)
            return -16;
        if (!parent_ok(name))
            return -8;
        if (!w && !e && !(flags & 4))
            return -14;
        rw->active_writer = 1;
        if (!w) {
            w = rw_lookup(name);
            if (w) {
                zero(w, 0, sizeof(*w));
                copy(w->path, name, slen(name) + 1);
                w->state = 1;
            } else
                w = rw_create(name, 1);
            if (!w) {
                rw->active_writer = 0;
                return -13;
            }
            if (e) {
                int rc = reserve(w, e->size);
                if (rc) {
                    w->state = 0;
                    rw->active_writer = 0;
                    return rc;
                }
                if (e->size)
                    copy((void *)(RW_ADDR + w->offset), (const void *)(FS_ADDR + e->offset),
                         e->size);
                w->size = e->size;
            }
        }
        writer = n;
    } else if (!w && !e)
        return -14;
    fd[n].e = w ? 0 : e;
    fd[n].w = w;
    fd[n].flags = flags;
    fd[n].pos = (flags & 16) ? file_size(n) : 0;
    return n;
}

int os_close(int n) {
    if (!valid_fd(n))
        return -18;
    if (writer == n) {
        writer = 0;
        published();
        rw->active_writer = 0;
        serial("PE: File_Close committed ");
        serial(fd[n].w->path);
        serial(" bytes=");
        hex(fd[n].w->size);
        serial("\n");
    }
    zero(&fd[n], 0, sizeof(fd[n]));
    return 0;
}

int os_read(int n, void *buf, int count) {
    if (!valid_fd(n))
        return -18;
    if (count < 0)
        return -2;
    if (!(fd[n].flags & 1))
        return -5;
    unsigned size = file_size(n);
    if (fd[n].pos >= size)
        return 0;
    if ((unsigned)count > size - fd[n].pos)
        count = size - fd[n].pos;
    copy(buf, (const uint8_t *)file_data(n) + fd[n].pos, count);
    fd[n].pos += count;
    serial("PE: File_Read ");
    serial(fd[n].w ? fd[n].w->path : fd[n].e->path);
    serial(" bytes=");
    hex(count);
    serial("\n");
    return count;
}

int os_write(int n, const void *buf, int count) {
    if (!valid_fd(n))
        return -18;
    if (count < 0)
        return -2;
    if (writer != n || !(fd[n].flags & 2))
        return -5;
    if (!count)
        return 0;
    struct rw_entry *e = fd[n].w;
    unsigned pos = fd[n].pos;
    if ((unsigned)count > RW_SIZE - pos)
        return -13;
    unsigned end = pos + (unsigned)count;
    int rc = reserve(e, end);
    if (rc)
        return rc;
    if (pos > e->size)
        zero((void *)(RW_ADDR + e->offset + e->size), 0, pos - e->size);
    if (count)
        copy((void *)(RW_ADDR + e->offset + pos), buf, count);
    fd[n].pos = end;
    if (end > e->size)
        e->size = end;
    return count;
}

int os_lseek(int n, int off, int whence) {
    if (!valid_fd(n))
        return -18;
    int base = whence == 0   ? 0
               : whence == 1 ? (int)fd[n].pos
               : whence == 2 ? (int)file_size(n)
                             : -1;
    int limit = writer == n ? (int)(RW_SIZE - RW_DATA) : (int)file_size(n);
    if (base < 0 || off < -base || off > limit - base)
        return -11;
    fd[n].pos = base + off;
    return fd[n].pos;
}

static int stat_entry(const struct fs_entry *e, struct file_stat *s) {
    if (!e)
        return -14;
    zero(s, 0, sizeof(*s));
    s->attributes = e->directory ? 0x10 : 0x20;
    s->size = e->size;
    return 0;
}

static int stat_rw(const struct rw_entry *w, struct file_stat *s) {
    if (w->state == 3)
        return -14;
    zero(s, 0, sizeof(*s));
    s->attributes = w->state == 2 ? 0x10 : 0x20;
    s->size = w->size;
    return 0;
}

int os_stat(const char *path, struct file_stat *s) {
    char name[128];
    if (normalize(path, name))
        return -2;
    if (!*name) {
        zero(s, 0, sizeof(*s));
        s->attributes = 0x10;
        return 0;
    }
    struct rw_entry *w = rw_lookup(name);
    return w ? stat_rw(w, s) : stat_entry(lookup(name), s);
}

int os_fstat(int n, struct file_stat *s) {
    if (!valid_fd(n))
        return -18;
    return fd[n].w ? stat_rw(fd[n].w, s) : stat_entry(fd[n].e, s);
}

int os_getaddr(int n, int off, const void **addr) {
    if (!valid_fd(n))
        return -18;
    if (off < 0 || (unsigned)off >= file_size(n))
        return -2;
    *addr = (const uint8_t *)file_data(n) + off;
    return 0;
}

int os_readonly(void) {
    serial("PE: read-only filesystem operation denied\n");
    return -5;
}

int os_flush(int n) {
    if (!valid_fd(n))
        return -18; /* Publish only on close for stable mirror. */
    return 0;
}

int os_mkdir(const char *path) {
    if (!rw_enabled)
        return -5;
    char name[128];
    if (normalize(path, name) || !path_safe(name))
        return -2;
    if (!parent_ok(name))
        return -8;
    if (rw_lookup(name) || lookup(name))
        return -9;
    if (!rw_create(name, 2))
        return -13;
    published();
    serial("PE: File_Mkdir ");
    serial(name);
    serial("\n");
    return 0;
}

int os_remove(const char *path) {
    if (!rw_enabled)
        return -5;
    char name[128];
    if (normalize(path, name) || !path_safe(name))
        return -2;
    struct rw_entry *w = rw_lookup(name);
    const struct fs_entry *e = lookup(name);
    if (!w && !e)
        return -14;
    if ((w && w->state == 2) || (!w && e && e->directory))
        return -5;
    for (int n = 3; n < 32; n++)
        if (valid_fd(n) && ((w && fd[n].w == w) || (!w && fd[n].e == e)))
            return -16;
    if (!w)
        w = rw_create(name, 3);
    if (!w)
        return -13;
    w->state = 3;
    w->size = 0;
    published();
    return 0;
}

/* Iterative wildcard matching, no recursion; *.* is Casio's all-files alias. */
static int match(const char *s, const char *p) {
    if (eq(p, "*.*"))
        return 1;
    const char *star = 0, *retry = 0;
    while (*s) {
        if (*p == '?' || *p == *s) {
            s++;
            p++;
        } else if (*p == '*') {
            star = p++;
            retry = s;
        } else if (star) {
            p = star + 1;
            s = ++retry;
        } else
            return 0;
    }
    while (*p == '*')
        p++;
    return !*p;
}

static int next_entry(int h, uint16_t *name, struct find_info *info) {
    if (h < 1 || h > 8 || !find[h - 1].active)
        return -2;
    unsigned d = slen(find[h - 1].dir);
    while (find[h - 1].index < fs->count + (rw_enabled ? RW_MAX : 0)) {
        unsigned idx = find[h - 1].index++;
        const char *s;
        unsigned directory, size;
        if (idx < fs->count) {
            const struct fs_entry *e = entries + idx;
            if (rw_lookup(e->path))
                continue;
            s = e->path;
            directory = e->directory;
            size = e->size;
        } else {
            const struct rw_entry *w = &rw->entries[idx - fs->count];
            if (w->state != 1 && w->state != 2)
                continue;
            s = w->path;
            directory = w->state == 2;
            size = w->size;
        }
        const char *full_path = s;
        if (d) {
            if (!prefix(s, find[h - 1].dir) || s[d] != '/')
                continue;
            s += d + 1;
        }
        if (!*s)
            continue;
        const char *t = s;
        while (*t && *t != '/')
            t++;
        if (*t || !match(s, find[h - 1].pattern))
            continue;
        zero(info, 0, sizeof(*info));
        info->length = 20;
        info->type = directory ? 5 : 1;
        info->size = size;
        unsigned i = 0;
        while (s[i]) {
            name[i] = (uint8_t)s[i];
            i++;
        }
        name[i] = 0;
        serial("PE: File_FindEntry ");
        serial(full_path);
        serial("\n");
        serial("PE: File_FindSize ");
        hex(size);
        serial("\n");
        return 0;
    }
    serial("PE: File_FindEnd\n");
    return -16;
}

int os_findfirst(const uint16_t *pattern, int *handle, uint16_t *name, struct find_info *info) {
    char p[128], norm[128];
    unsigned i = 0;
    for (; i < 127 && pattern[i]; i++) {
        if (pattern[i] > 127)
            return -2;
        p[i] = (char)pattern[i];
    }
    if (pattern[i])
        return -2;
    p[i] = 0;
    serial("PE: File_FindFirst ");
    serial(p);
    serial("\n");
    if (normalize(p, norm))
        return -2;
    unsigned len = slen(norm);
    while (len && norm[len - 1] != '/')
        len--;
    char pattern_copy[128];
    copy(pattern_copy, norm + len, slen(norm + len) + 1);
    if (len)
        len--;
    norm[len] = 0;
    for (i = 0; i < 8; i++)
        if (!find[i].active) {
            find[i].active = 1;
            find[i].index = 0;
            copy(find[i].dir, norm, slen(norm) + 1);
            copy(find[i].pattern, pattern_copy, slen(pattern_copy) + 1);
            *handle = i + 1;
            int rc = next_entry(*handle, name, info);
            if (rc < 0)
                find[i].active = 0;
            return rc;
        }
    return -30;
}

int os_findnext(int h, uint16_t *name, struct find_info *info) {
    return next_entry(h, name, info);
}

int os_findclose(int h) {
    if (h < 1 || h > 8 || !find[h - 1].active)
        return -2;
    find[h - 1].active = 0;
    serial("PE: File_FindClose\n");
    return 0;
}

uint16_t *os_vram(void) {
    return (uint16_t *)VRAM;
}

void os_lcd_size(unsigned *w, unsigned *h) {
    *w = WIDTH;
    *h = HEIGHT;
}

void os_lcd_clear(void) {
    for (unsigned i = 0; i < WIDTH * HEIGHT; i++)
        VRAM[i] = 0xffff;
}

void os_lcd_refresh(void) {
    serial("PE: LCD_Refresh\n");
}

int os_any_key(void) {
    volatile uint16_t *matrix = (volatile uint16_t *)0xa44b0000u;
    for (unsigned i = 0; i < 6; i++)
        if (matrix[i])
            return 1;
    return 0;
}
