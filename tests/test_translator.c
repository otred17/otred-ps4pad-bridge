#include "hid_translator.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_dualsense_usb(void) {
    uint8_t in[64] = {
        0x01,             /* Report ID */
        0x80, 0x7F,       /* LX, LY */
        0x90, 0x80,       /* RX, RY */
        0x00, 0xFF,       /* L2=0, R2=255 */
        0x05,             /* seq=5 */
        0x22,             /* D-pad E (2) | Cross */
        0x28,             /* R2 btn | Options */
        0x03              /* PS + Touchpad click */
    };
    uint8_t out[DS4_USB_REPORT_SIZE];
    int rc = pad_translate_to_ds4_usb(in, sizeof(in), INPUT_SRC_DUALSENSE_USB, out, sizeof(out));
    assert(rc == HID_OK);
    assert(out[0] == 0x01);
    assert(out[1] == 0x80 && out[2] == 0x7F);
    assert(out[3] == 0x90 && out[4] == 0x80);
    assert(out[5] == 0x22);
    assert(out[6] == 0x28);
    assert(out[7] == ((5u << 2) | 0x03u));
    assert(out[8] == 0x00 && out[9] == 0xFF);
    for (size_t i = 10; i < DS4_USB_REPORT_SIZE; i++) assert(out[i] == 0);
}

static void test_dualsense_bt_ext(void) {
    uint8_t in[78] = {
        0x31, 0x02,       /* Report ID + BT tag */
        0x40, 0xC0,       /* LX, LY */
        0x80, 0x80,       /* RX, RY */
        180, 12,          /* L2=180, R2=12 */
        0x0A,             /* seq=10 */
        0x8F,             /* invalid D-pad (15 -> Neutral 8) | Triangle */
        0x10,             /* Create -> Share */
        0x02              /* Touchpad click */
    };
    uint8_t out[DS4_BT_REPORT_SIZE];
    int rc = pad_translate_to_ds4_bt(in, sizeof(in), INPUT_SRC_DUALSENSE_BT_EXT, out, sizeof(out));
    assert(rc == HID_OK);
    assert(out[0] == 0x11 && out[1] == 0xC0 && out[2] == 0x00);
    assert(out[3] == 0x40 && out[4] == 0xC0);
    assert(out[7] == 0x88); /* clamped neutral + Triangle */
    assert(out[8] == 0x10);
    assert(out[9] == ((10u << 2) | 0x02u));
    assert(out[10] == 180 && out[11] == 12);

    uint32_t expected_crc = ds4_bt_crc32(out, 74u);
    uint32_t stored_crc = (uint32_t)out[74] |
                          ((uint32_t)out[75] << 8) |
                          ((uint32_t)out[76] << 16) |
                          ((uint32_t)out[77] << 24);
    assert(stored_crc == expected_crc);
}

static void test_dualsense_bt_min(void) {
    uint8_t in[10] = {
        0x01,
        0x10, 0x20, 0x30, 0x40,
        0x14,             /* D-pad S (4) | Square */
        0xC3,             /* L1 | R1 | L3 | R3 */
        0x1D,             /* seq=7 (7<<2=0x1C) | PS (0x01) */
        0xAA, 0x55        /* L2, R2 */
    };
    uint8_t out[DS4_USB_REPORT_SIZE];
    int rc = pad_translate_to_ds4_usb(in, sizeof(in), INPUT_SRC_DUALSENSE_BT_MIN, out, sizeof(out));
    assert(rc == HID_OK);
    assert(out[1] == 0x10 && out[2] == 0x20 && out[3] == 0x30 && out[4] == 0x40);
    assert(out[5] == 0x14 && out[6] == 0xC3 && out[7] == 0x1D);
    assert(out[8] == 0xAA && out[9] == 0x55);
}

static void test_xbox_bt_hid(void) {
    uint8_t in[16] = {
        0x01,
        0x00, 0x80,       /* LX = 32768 -> 0x80 */
        0xFF, 0xFF,       /* LY = 65535 -> 0xFF */
        0x00, 0x00,       /* RX = 0     -> 0x00 */
        0x00, 0x40,       /* RY = 16384 -> 0x40 */
        0x00, 0x02,       /* LT = 512   -> 128 */
        0xFF, 0x03,       /* RT = 1023  -> 255 */
        0x01,             /* Xbox N (1) -> Sony N (0) */
        0x01 | 0x02 | 0x08 | 0x10 | 0x40 | 0x80, /* A+B+X+Y+LB+RB */
        0x04 | 0x08 | 0x10 | 0x20 | 0x40         /* View+Menu+Guide+LS+RS */
    };
    CanonicalPad pad;
    assert(xbox_bt_parse(in, sizeof(in), &pad) == HID_OK);
    assert(pad.lx == 0x80 && pad.ly == 0xFF && pad.rx == 0x00 && pad.ry == 0x40);
    assert(pad.l2_analog == 128 && pad.r2_analog == 255);
    assert(pad.l2_btn == 1 && pad.r2_btn == 1);
    assert(pad.dpad == 0);
    assert(pad.cross && pad.circle && pad.square && pad.triangle);
    assert(pad.l1 && pad.r1);
    assert(pad.share && pad.options && pad.ps && pad.l3 && pad.r3);

    /* Test Neutral hat (0 -> 8) and NW hat (8 -> 7) + legacy guide report 0x02 */
    in[13] = 0x00;
    in[15] = 0x00;
    assert(xbox_bt_parse(in, sizeof(in), &pad) == HID_OK);
    assert(pad.dpad == DS4_DPAD_NEUTRAL && pad.ps == 0);
    uint8_t guide_on[2] = {0x02, 0x01};
    assert(xbox_bt_apply_guide_report(guide_on, sizeof(guide_on), &pad) == HID_OK);
    assert(pad.ps == 1);

    in[13] = 0x08;
    assert(xbox_bt_parse(in, sizeof(in), &pad) == HID_OK);
    assert(pad.dpad == 7);
}

static void test_deadzone_and_errors(void) {
    CanonicalPad pad;
    canonical_init_neutral(&pad);
    pad.lx = 123;
    pad.ly = 135;
    pad.rx = 160;
    canonical_apply_deadzone(&pad, 8);
    assert(pad.lx == 0x80 && pad.ly == 0x80 && pad.rx == 160);

    uint8_t buf[8] = {0x99};
    uint8_t out[DS4_BT_REPORT_SIZE];
    assert(dualsense_parse_usb(NULL, 11, &pad) == HID_ERR_NULL);
    assert(dualsense_parse_usb(buf, 5, &pad) == HID_ERR_LEN);
    assert(dualsense_parse_usb(buf, 11, &pad) == HID_ERR_REPORT_ID);
    assert(pad_parse_report(buf, 8, INPUT_SRC_UNKNOWN, &pad) == HID_ERR_SOURCE);
    assert(canonical_to_ds4_usb(&pad, out, 10) == HID_ERR_LEN);
    assert(canonical_to_ds4_bt(&pad, out, 64) == HID_ERR_LEN);
    assert(xbox_bt_apply_guide_report(buf, 2, &pad) == HID_ERR_REPORT_ID);
}

int main(void) {
    test_dualsense_usb();
    test_dualsense_bt_ext();
    test_dualsense_bt_min();
    test_xbox_bt_hid();
    test_deadzone_and_errors();
    printf("OK: All otred-ps4pad-bridge unit tests passed.\n");
    return 0;
}
