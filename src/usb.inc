/* SH7305 USB function controller. Vendor-specific, full speed, emulator IDs. */
#define U(off) R16(0xa4d80000u + (off))
#define IN_CTL U(0x70)
#define OUT_CTL U(0x72)
#define BRDY U(0x46)
#define BEMP U(0x4a)
static const uint8_t device_desc[] = {18,   1,    0,    2, 0, 0, 0, 64, 0xfe,
                                      0xca, 0x01, 0xc1, 0, 1, 0, 0, 0,  1};
static const uint8_t config_desc[] = {9,  2, 32, 0,    1, 1,    0, 0x80, 50, 9,    4,
                                      0,  0, 2,  0xff, 0, 0,    0, 7,    5,  0x81, 2,
                                      64, 0, 0,  7,    5, 0x02, 2, 64,   0,  0};
static uint8_t configured, busy;
// Single producer and consumer in the device task. Keep the oldest keys
// while an IN transaction is outstanding.
static uint8_t keys_in[64];
static unsigned first_key, queued;

static void usb_key(uint8_t c) {
    if (!configured || queued == 64)
        return;
    keys_in[(first_key + queued) & 63] = c;
    queued++;
}

static void commit_in(unsigned n) {
    busy = 1;
    // Full banks commit automatically. BVAL is only for short packets.
    if (n < 64)
        U(0x2a) = 0x8000;
    IN_CTL = 1;
}

static void configure(unsigned on) {
    queued = first_key = 0;
    IN_CTL = OUT_CTL = 0;
    U(0x28) = U(0x2c) = 0;
    configured = on;
    busy = 0;
    if (!on)
        return;
    for (unsigned i = 1; i <= 2; i++) {
        U(0x64) = i;
        U(0x68) = i == 1 ? 0x4011 : 0x4082;
        U(0x6a) = 7 + i;
        U(0x6c) = 64;
    }
    U(0x64) = 0;
    U(0x36) = 4;
    U(0x3a) = 2;
    BRDY = 0;
    BEMP = 0;
    U(0x28) = 1;
    U(0x2c) = 2;
    OUT_CTL = 1;
}

static void control_in(const uint8_t *data, unsigned n, unsigned limit) {
    U(0x20) = 0x20;
    for (unsigned i = 0; i < n && i < limit; i++)
        R8(0xa4d80014) = data[i];
    U(0x22) = 0x8000;
    U(0x60) = 5;
}

static void setup_packet(void) {
    unsigned req = U(0x54), value = U(0x56), index = U(0x58), len = U(0x5a);
    USB_STATUS = (uint16_t)~0x808;
    uint8_t reply[2] = {0, 0};
    if (index) {
        U(0x60) = 6;
        return;
    }
    if (req == 0x0680 && value == 0x100 && len)
        control_in(device_desc, sizeof device_desc, len);
    else if (req == 0x0680 && value == 0x200 && len)
        control_in(config_desc, sizeof config_desc, len);
    else if (req == 0x0500 && value < 128 && !len)
        U(0x60) = 5;
    else if (req == 0x0900 && value <= 1 && !len) {
        configure(value);
        U(0x60) = 5;
    } else if (req == 0x0880 && !value && len == 1)
        control_in(&configured, 1, len);
    else if ((req == 0x80 || req == 0x02c0) && !value && len == 2) {
        if (req == 0x02c0) {
            reply[0] = sequence;
            reply[1] = last_local;
        }
        control_in(reply, 2, len);
    } else if (req == 0x0140 && value < 128 && !len) {
        send_char(value);
        U(0x60) = 5;
    } else
        U(0x60) = 6;
}

static void usb(void) {
    unsigned status = USB_STATUS;
    if (status & 0x1000) {
        USB_STATUS = (uint16_t)~0x1000;
        if ((status & 0x70) == 0x10)
            configure(0);
    }
    if (status & 0x800)
        setup_packet();
    if (!configured)
        return;
    if (BEMP & 2) {
        BEMP = 0xfffd;
        busy = 0;
    }
    if (busy)
        return;
    if (queued) {
        unsigned n = queued;
        while (queued) {
            R8(0xa4d80018) = keys_in[first_key];
            first_key = (first_key + 1) & 63;
            queued--;
        }
        commit_in(n);
        return;
    }
    if (!(BRDY & 4))
        return;
    unsigned n = U(0x2e) & 0xfff;
    BRDY = 0xfffb;
    if (n > 64) {
        U(0x2e) = 0x4000;
        OUT_CTL = 1;
        return;
    }
    uint8_t packet[64];
    for (unsigned i = 0; i < n; i++)
        packet[i] = R8(0xa4d8001c);
    U(0x2e) = 0x4000;
    for (unsigned i = 0; i < n; i++) {
        send_char(packet[i]);
        R8(0xa4d80018) = packet[i];
    }
    commit_in(n);
    OUT_CTL = 1;
}
