#ifndef OTRED_HID_TRANSLATOR_H
#define OTRED_HID_TRANSLATOR_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Neutral D-Pad hat value used by DualSense and DualShock 4 */
#define DS4_DPAD_NEUTRAL       0x08u

/* Standard DualShock 4 report sizes */
#define DS4_USB_REPORT_SIZE    64u
#define DS4_BT_REPORT_SIZE     78u

/* Bluetooth HIDP DATA_INPUT header byte used in Sony CRC-32 */
#define DS4_BT_CRC_SEED_BYTE   0xA1u

/* Error codes */
#define HID_OK                  0
#define HID_ERR_NULL           -1
#define HID_ERR_LEN            -2
#define HID_ERR_REPORT_ID      -3
#define HID_ERR_SOURCE         -4

typedef enum {
    INPUT_SRC_UNKNOWN = 0,
    INPUT_SRC_DUALSENSE_USB,      /* Report 0x01, >= 11 bytes (64 typical) */
    INPUT_SRC_DUALSENSE_BT_EXT,   /* Report 0x31, >= 12 bytes (78 typical) */
    INPUT_SRC_DUALSENSE_BT_MIN,   /* Report 0x01, >= 10 bytes (compact BT) */
    INPUT_SRC_XBOX_BT_HID         /* Report 0x01, >= 16 bytes (BLE/HID std) */
} InputSource;

/* Unified internal controller state (expandable for more pads) */
typedef struct {
    uint8_t lx, ly;               /* 0x00..0xFF, center 0x80 */
    uint8_t rx, ry;               /* 0x00..0xFF, center 0x80 */
    uint8_t l2_analog;            /* 0x00..0xFF */
    uint8_t r2_analog;            /* 0x00..0xFF */
    uint8_t dpad;                 /* 0=N, 1=NE, 2=E, 3=SE, 4=S, 5=SW, 6=W, 7=NW, 8=Neutral */
    uint8_t square, cross, circle, triangle;
    uint8_t l1, r1, l2_btn, r2_btn;
    uint8_t share, options, l3, r3;
    uint8_t ps, touchpad_click;
    uint8_t seq;                  /* 6-bit rolling packet counter (0..63) */
} CanonicalPad;

/* Initialize CanonicalPad to a centered, all-released neutral state. */
void canonical_init_neutral(CanonicalPad *pad);

/* Optional symmetric axial deadzone around 0x80 (0 disables deadzone). */
void canonical_apply_deadzone(CanonicalPad *pad, uint8_t deadzone);

/* DualSense parsers */
int dualsense_parse_usb(const uint8_t *in, size_t len, CanonicalPad *out);
int dualsense_parse_bt_ext(const uint8_t *in, size_t len, CanonicalPad *out);
int dualsense_parse_bt_min(const uint8_t *in, size_t len, CanonicalPad *out);

/* Xbox Wireless Controller BT HID parser (16-byte report 0x01, firmware 5.x/BLE style).
 * Note: older Xbox BT firmwares emit the Guide button in separate report 0x02;
 * use xbox_bt_apply_guide_report() to update pad->ps for those devices. */
int xbox_bt_parse(const uint8_t *in, size_t len, CanonicalPad *out);
int xbox_bt_apply_guide_report(const uint8_t *in, size_t len, CanonicalPad *pad);

/* Unified input parser */
int pad_parse_report(const uint8_t *in, size_t len, InputSource src, CanonicalPad *out);

/* Sony DualShock 4 Bluetooth CRC-32 (IEEE 802.3, prefixed with 0xA1). */
uint32_t ds4_bt_crc32(const uint8_t *report, size_t payload_len);

/* Encoders */
int canonical_to_ds4_usb(const CanonicalPad *pad, uint8_t *out, size_t out_len);
int canonical_to_ds4_bt(const CanonicalPad *pad, uint8_t *out, size_t out_len);

/* One-step helpers */
int pad_translate_to_ds4_usb(const uint8_t *in, size_t in_len, InputSource src,
                             uint8_t *out, size_t out_len);
int pad_translate_to_ds4_bt(const uint8_t *in, size_t in_len, InputSource src,
                            uint8_t *out, size_t out_len);

/* Utility: return human-readable name for InputSource */
const char *input_source_name(InputSource src);

#ifdef __cplusplus
}
#endif

#endif /* OTRED_HID_TRANSLATOR_H */
