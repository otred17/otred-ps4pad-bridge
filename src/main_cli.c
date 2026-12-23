#include "hid_translator.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *dpad_name(uint8_t d) {
    static const char *names[9] = {
        "N", "NE", "E", "SE", "S", "SW", "W", "NW", "NEUTRAL"
    };
    return (d <= 8u) ? names[d] : "NEUTRAL";
}

static void print_hex(const char *label, const uint8_t *buf, size_t len) {
    printf("%s (%zu bytes):\n", label, len);
    for (size_t i = 0; i < len; i++) {
        printf("%02X%s", buf[i], ((i + 1u) % 16u == 0u || i + 1u == len) ? "\n" : " ");
    }
}

static void print_pad(const CanonicalPad *p) {
    printf("Sticks  : LX=%3u LY=%3u RX=%3u RY=%3u\n", p->lx, p->ly, p->rx, p->ry);
    printf("Triggers: L2=%3u (%u) R2=%3u (%u)\n", p->l2_analog, p->l2_btn, p->r2_analog, p->r2_btn);
    printf("D-Pad   : %s (%u) | Seq=%u\n", dpad_name(p->dpad), p->dpad, p->seq);
    printf("Buttons :");
    if (p->square)         printf(" SQUARE");
    if (p->cross)          printf(" CROSS");
    if (p->circle)         printf(" CIRCLE");
    if (p->triangle)       printf(" TRIANGLE");
    if (p->l1)             printf(" L1");
    if (p->r1)             printf(" R1");
    if (p->share)          printf(" SHARE");
    if (p->options)        printf(" OPTIONS");
    if (p->l3)             printf(" L3");
    if (p->r3)             printf(" R3");
    if (p->ps)             printf(" PS");
    if (p->touchpad_click) printf(" TOUCHPAD");
    printf("\n");
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

static size_t parse_hex_string(const char *s, uint8_t *out, size_t max_out) {
    size_t count = 0;
    while (*s && count < max_out) {
        while (*s && !isxdigit((unsigned char)*s)) s++;
        if (!*s) break;
        int hi = hex_val(*s++);
        if (hi < 0) break;
        if (*s && isxdigit((unsigned char)*s)) {
            int lo = hex_val(*s++);
            out[count++] = (uint8_t)((hi << 4) | lo);
        } else {
            out[count++] = (uint8_t)hi;
        }
    }
    return count;
}

static InputSource parse_source(const char *name) {
    if (strcmp(name, "ds-usb") == 0)  return INPUT_SRC_DUALSENSE_USB;
    if (strcmp(name, "ds-bt") == 0)   return INPUT_SRC_DUALSENSE_BT_EXT;
    if (strcmp(name, "ds-min") == 0)  return INPUT_SRC_DUALSENSE_BT_MIN;
    if (strcmp(name, "xbox-bt") == 0) return INPUT_SRC_XBOX_BT_HID;
    return INPUT_SRC_UNKNOWN;
}

static int run_demo(void) {
    const uint8_t ds_usb[11] = {
        0x01, 0x80, 0x7F, 0x90, 0x80, 0x00, 0xFF, 0x05, 0x22, 0x28, 0x01
    };
    const uint8_t xbox_bt[16] = {
        0x01,
        0x00, 0x80, 0x00, 0x80, 0x00, 0xC0, 0x00, 0x40,
        0x00, 0x00, 0xFF, 0x03, /* LT=0, RT=1023 */
        0x03,                   /* D-pad E -> Sony 2 */
        0x01 | 0x08 | 0x40,     /* A + X + LB */
        0x08 | 0x10             /* Menu + Xbox/Guide */
    };

    CanonicalPad pad;
    uint8_t ds4_usb[DS4_USB_REPORT_SIZE];
    uint8_t ds4_bt[DS4_BT_REPORT_SIZE];

    printf("=== DEMO 1: DualSense USB (0x01) -> DS4 USB (0x01) ===\n");
    if (dualsense_parse_usb(ds_usb, sizeof(ds_usb), &pad) != HID_OK) return 1;
    print_pad(&pad);
    canonical_to_ds4_usb(&pad, ds4_usb, sizeof(ds4_usb));
    print_hex("DS4 USB", ds4_usb, 16u);

    printf("\n=== DEMO 2: Xbox BT HID (0x01) -> DS4 BT (0x11 + CRC32) ===\n");
    if (xbox_bt_parse(xbox_bt, sizeof(xbox_bt), &pad) != HID_OK) return 1;
    print_pad(&pad);
    canonical_to_ds4_bt(&pad, ds4_bt, sizeof(ds4_bt));
    print_hex("DS4 BT (first 16)", ds4_bt, 16u);
    printf("CRC-32 trailer (LE bytes 74..77): %02X %02X %02X %02X\n",
           ds4_bt[74], ds4_bt[75], ds4_bt[76], ds4_bt[77]);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 2 && strcmp(argv[1], "--demo") == 0) {
        return run_demo();
    }
    if (argc < 4) {
        fprintf(stderr,
                "Usage:\n"
                "  %s --demo\n"
                "  %s <ds-usb|ds-bt|ds-min|xbox-bt> <usb|bt> \"<hex bytes>\"\n",
                argv[0], argv[0]);
        return 1;
    }

    InputSource src = parse_source(argv[1]);
    if (src == INPUT_SRC_UNKNOWN) {
        fprintf(stderr, "Error: unknown source '%s'\n", argv[1]);
        return 2;
    }

    int use_bt = 0;
    if (strcmp(argv[2], "bt") == 0) use_bt = 1;
    else if (strcmp(argv[2], "usb") != 0) {
        fprintf(stderr, "Error: output must be 'usb' or 'bt'\n");
        return 2;
    }

    uint8_t raw[128];
    size_t raw_len = parse_hex_string(argv[3], raw, sizeof(raw));

    CanonicalPad pad;
    int rc = pad_parse_report(raw, raw_len, src, &pad);
    if (rc != HID_OK) {
        fprintf(stderr, "Error: failed to parse %s report (code=%d, len=%zu)\n",
                input_source_name(src), rc, raw_len);
        return 3;
    }

    print_pad(&pad);
    if (use_bt) {
        uint8_t out[DS4_BT_REPORT_SIZE];
        canonical_to_ds4_bt(&pad, out, sizeof(out));
        print_hex("DS4 BT Output", out, sizeof(out));
    } else {
        uint8_t out[DS4_USB_REPORT_SIZE];
        canonical_to_ds4_usb(&pad, out, sizeof(out));
        print_hex("DS4 USB Output", out, sizeof(out));
    }
    return 0;
}
