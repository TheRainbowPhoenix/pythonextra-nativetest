#include <gui/peg/mcs_stub.hpp>

namespace MCS {
namespace {
TCHAR folders[MaxFolders][9] = {u"main", u"library"};
unsigned folderCount = 2;
File records[MaxFiles] = {
    {0, 0, u"hello", u"", u"Print \"Hello\"\n"},
    {1, 0, u"demo", u"", u"Print 1\n"},
};
unsigned count = 2;

bool Equal(const TCHAR *a, const TCHAR *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

bool Valid(const TCHAR *name) {
    unsigned n = 0;
    for (; name[n]; ++n) {
        TCHAR c = name[n];
        if (n == 8 || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (n && c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return n != 0;
}
} // namespace

void Copy(TCHAR *dest, const TCHAR *source, unsigned capacity) {
    unsigned i = 0;
    for (; i < capacity && source[i]; ++i) {
        dest[i] = source[i];
    }
    dest[i] = 0;
}

unsigned FolderCount() {
    return folderCount;
}

const TCHAR *FolderName(unsigned index) {
    return index < folderCount ? folders[index] : u"";
}

unsigned FileCount(unsigned folder) {
    unsigned result = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (records[i].folder == folder) {
            ++result;
        }
    }
    return result;
}

File *Find(unsigned folder, unsigned index) {
    for (unsigned i = 0; i < count; ++i) {
        if (records[i].folder == folder && index-- == 0) {
            return &records[i];
        }
    }
    return nullptr;
}

File *Create(unsigned folder, const TCHAR *name, unsigned type) {
    if (folder >= folderCount || count == MaxFiles || !Valid(name) || type > 2) {
        return nullptr;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (records[i].folder == folder && Equal(records[i].name, name)) {
            return nullptr;
        }
    }
    File *file = &records[count++];
    file->folder = folder;
    file->type = type;
    Copy(file->name, name, 8);
    file->parameter[0] = file->text[0] = 0;
    return file;
}

bool AddFolder(const TCHAR *name) {
    if (folderCount == MaxFolders || !Valid(name)) {
        return false;
    }
    for (unsigned i = 0; i < folderCount; ++i) {
        if (Equal(folders[i], name)) {
            return false;
        }
    }
    Copy(folders[folderCount++], name, 8);
    return true;
}
} // namespace MCS
