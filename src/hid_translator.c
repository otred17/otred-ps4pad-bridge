#include "hid_translator.h"
#include <string.h>

static uint8_t clamp_sony_dpad(uint8_t raw) {
    return (raw <= 7u) ? raw : DS4_DPAD_NEUTRAL;
}

static uint8_t xbox_hat_to_sony(uint8_t hat) {
    /* Xbox BT HID hat: 0=Neutral, 1=N .. 8=NW
     * Sony DS4/DS5 hat: 0=N .. 7=NW, 8=Neutral */
    if (hat >= 1u && hat <= 8u) {
        return (uint8_t)(hat - 1u);
    }
    return DS4_DPAD_NEUTRAL;
}

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint8_t apply_axis_dz(uint8_t v, uint8_t dz) {
    int diff = (int)v - 128;
    if (diff >= -(int)dz && diff <= (int)dz) {
        return 0x80u;
    }
    return v;
}

static void parse_sony_ds_common(const uint8_t *p, CanonicalPad *out) {
    out->lx        = p[0];
    out->ly        = p[1];
    out->rx        = p[2];
    out->ry        = p[3];
    out->l2_analog = p[4];
    out->r2_analog = p[5];
    out->seq       = (uint8_t)(p[6] & 0x3Fu);

    uint8_t b0 = p[7];
    uint8_t b1 = p[8];
    uint8_t b2 = p[9];

    out->dpad     = clamp_sony_dpad((uint8_t)(b0 & 0x0Fu));
    out->square   = (uint8_t)((b0 >> 4) & 1u);
    out->cross    = (uint8_t)((b0 >> 5) & 1u);
    out->circle   = (uint8_t)((b0 >> 6) & 1u);
    out->triangle = (uint8_t)((b0 >> 7) & 1u);

    out->l1       = (uint8_t)((b1 >> 0) & 1u);
    out->r1       = (uint8_t)((b1 >> 1) & 1u);
    out->l2_btn   = (uint8_t)((b1 >> 2) & 1u);
    out->r2_btn   = (uint8_t)((b1 >> 3) & 1u);
    out->share    = (uint8_t)((b1 >> 4) & 1u); /* DualSense Create -> DS4 Share */
    out->options  = (uint8_t)((b1 >> 5) & 1u);
    out->l3       = (uint8_t)((b1 >> 6) & 1u);
    out->r3       = (uint8_t)((b1 >> 7) & 1u);

    out->ps             = (uint8_t)((b2 >> 0) & 1u);
    out->touchpad_click = (uint8_t)((b2 >> 1) & 1u);
    /* Note: b2 bit 2 (Mute button) has no direct DS4 equivalent */
}

void canonical_init_neutral(CanonicalPad *pad) {
    if (!pad) return;
    memset(pad, 0, sizeof(*pad));
    pad->lx   = 0x80u;
    pad->ly   = 0x80u;
    pad->rx   = 0x80u;
    pad->ry   = 0x80u;
    pad->dpad = DS4_DPAD_NEUTRAL;
}

void canonical_apply_deadzone(CanonicalPad *pad, uint8_t deadzone) {
    if (!pad || deadzone == 0u) return;
    pad->lx = apply_axis_dz(pad->lx, deadzone);
    pad->ly = apply_axis_dz(pad->ly, deadzone);
    pad->rx = apply_axis_dz(pad->rx, deadzone);
    pad->ry = apply_axis_dz(pad->ry, deadzone);
}

int dualsense_parse_usb(const uint8_t *in, size_t len, CanonicalPad *out) {
    if (!in || !out) return HID_ERR_NULL;
    if (len < 11u) return HID_ERR_LEN;
    if (in[0] != 0x01u) return HID_ERR_REPORT_ID;

    canonical_init_neutral(out);
    parse_sony_ds_common(in + 1, out);
    return HID_OK;
}

int dualsense_parse_bt_ext(const uint8_t *in, size_t len, CanonicalPad *out) {
    if (!in || !out) return HID_ERR_NULL;
    if (len < 12u) return HID_ERR_LEN;
    if (in[0] != 0x31u) return HID_ERR_REPORT_ID;

    canonical_init_neutral(out);
    /* Skip 0x31 report ID + 1-byte BT tag */
    parse_sony_ds_common(in + 2, out);
    return HID_OK;
}

int dualsense_parse_bt_min(const uint8_t *in, size_t len, CanonicalPad *out) {
    if (!in || !out) return HID_ERR_NULL;
    if (len < 10u) return HID_ERR_LEN;
    if (in[0] != 0x01u) return HID_ERR_REPORT_ID;

    canonical_init_neutral(out);
    out->lx = in[1];
    out->ly = in[2];
    out->rx = in[3];
    out->ry = in[4];

    uint8_t b0 = in[5];
    uint8_t b1 = in[6];
    uint8_t b2 = in[7];

    out->dpad     = clamp_sony_dpad((uint8_t)(b0 & 0x0Fu));
    out->square   = (uint8_t)((b0 >> 4) & 1u);
    out->cross    = (uint8_t)((b0 >> 5) & 1u);
    out->circle   = (uint8_t)((b0 >> 6) & 1u);
    out->triangle = (uint8_t)((b0 >> 7) & 1u);

    out->l1       = (uint8_t)((b1 >> 0) & 1u);
    out->r1       = (uint8_t)((b1 >> 1) & 1u);
    out->l2_btn   = (uint8_t)((b1 >> 2) & 1u);
    out->r2_btn   = (uint8_t)((b1 >> 3) & 1u);
    out->share    = (uint8_t)((b1 >> 4) & 1u);
    out->options  = (uint8_t)((b1 >> 5) & 1u);
    out->l3       = (uint8_t)((b1 >> 6) & 1u);
    out->r3       = (uint8_t)((b1 >> 7) & 1u);

    out->ps             = (uint8_t)((b2 >> 0) & 1u);
    out->touchpad_click = (uint8_t)((b2 >> 1) & 1u);
    out->seq            = (uint8_t)((b2 >> 2) & 0x3Fu);

    out->l2_analog = in[8];
    out->r2_analog = in[9];
    return HID_OK;
}

int xbox_bt_parse(const uint8_t *in, size_t len, CanonicalPad *out) {
    if (!in || !out) return HID_ERR_NULL;
    if (len < 16u) return HID_ERR_LEN;
    if (in[0] != 0x01u) return HID_ERR_REPORT_ID;

    canonical_init_neutral(out);

    /* 16-bit unsigned sticks (0..65535, center 32768) -> 8-bit (0..255, center 128) */
    out->lx = (uint8_t)(read_u16_le(in + 1) >> 8);
    out->ly = (uint8_t)(read_u16_le(in + 3) >> 8);
    out->rx = (uint8_t)(read_u16_le(in + 5) >> 8);
    out->ry = (uint8_t)(read_u16_le(in + 7) >> 8);

    /* 10-bit unsigned triggers (0..1023) -> 8-bit (0..255) */
    uint16_t lt_raw = (uint16_t)(read_u16_le(in + 9) & 0x03FFu);
    uint16_t rt_raw = (uint16_t)(read_u16_le(in + 11) & 0x03FFu);
    out->l2_analog = (uint8_t)((lt_raw >> 2) & 0xFFu);
    out->r2_analog = (uint8_t)((rt_raw >> 2) & 0xFFu);
    out->l2_btn    = (uint8_t)(out->l2_analog > 16u ? 1u : 0u);
    out->r2_btn    = (uint8_t)(out->r2_analog > 16u ? 1u : 0u);

    out->dpad = xbox_hat_to_sony((uint8_t)(in[13] & 0x0Fu));

    uint8_t b0 = in[14];
    uint8_t b1 = in[15];

    /* Standard Xbox BT HID layout (Xbox One S / Series X|S BLE firmware) */
    out->cross    = (uint8_t)((b0 >> 0) & 1u); /* A -> Cross */
    out->circle   = (uint8_t)((b0 >> 1) & 1u); /* B -> Circle */
    out->square   = (uint8_t)((b0 >> 3) & 1u); /* X -> Square */
    out->triangle = (uint8_t)((b0 >> 4) & 1u); /* Y -> Triangle */
    out->l1       = (uint8_t)((b0 >> 6) & 1u); /* LB -> L1 */
    out->r1       = (uint8_t)((b0 >> 7) & 1u); /* RB -> R1 */

    out->share    = (uint8_t)((b1 >> 2) & 1u); /* View -> Share */
    out->options  = (uint8_t)((b1 >> 3) & 1u); /* Menu -> Options */
    out->ps       = (uint8_t)((b1 >> 4) & 1u); /* Xbox/Guide -> PS */
    out->l3       = (uint8_t)((b1 >> 5) & 1u); /* LS -> L3 */
    out->r3       = (uint8_t)((b1 >> 6) & 1u); /* RS -> R3 */

    return HID_OK;
}

int xbox_bt_apply_guide_report(const uint8_t *in, size_t len, CanonicalPad *pad) {
    if (!in || !pad) return HID_ERR_NULL;
    if (len < 2u) return HID_ERR_LEN;
    if (in[0] != 0x02u) return HID_ERR_REPORT_ID;

    pad->ps = (uint8_t)(in[1] & 1u);
    return HID_OK;
}

int pad_parse_report(const uint8_t *in, size_t len, InputSource src, CanonicalPad *out) {
    switch (src) {
        case INPUT_SRC_DUALSENSE_USB:
            return dualsense_parse_usb(in, len, out);
        case INPUT_SRC_DUALSENSE_BT_EXT:
            return dualsense_parse_bt_ext(in, len, out);
        case INPUT_SRC_DUALSENSE_BT_MIN:
            return dualsense_parse_bt_min(in, len, out);
        case INPUT_SRC_XBOX_BT_HID:
            return xbox_bt_parse(in, len, out);
        default:
            return HID_ERR_SOURCE;
    }
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        crc ^= (uint32_t)data[i];
        for (int bit = 0; bit < 8; bit++) {
            uint32_t mask = (uint32_t)-(int32_t)(crc & 1u);
            crc = (crc >> 1) ^ (0xEDB88320u & mask);
        }
    }
    return crc;
}

uint32_t ds4_bt_crc32(const uint8_t *report, size_t payload_len) {
    if (!report) return 0u;
    uint8_t hdr = DS4_BT_CRC_SEED_BYTE;
    uint32_t crc = 0xFFFFFFFFu;
    crc = crc32_update(crc, &hdr, 1u);
    crc = crc32_update(crc, report, payload_len);
    return crc ^ 0xFFFFFFFFu;
}

static void write_ds4_core_bytes(const CanonicalPad *pad, uint8_t *dst) {
    dst[0] = pad->lx;
    dst[1] = pad->ly;
    dst[2] = pad->rx;
    dst[3] = pad->ry;

    dst[4] = (uint8_t)((clamp_sony_dpad(pad->dpad) & 0x0Fu) |
                       ((pad->square   & 1u) << 4) |
                       ((pad->cross    & 1u) << 5) |
                       ((pad->circle   & 1u) << 6) |
                       ((pad->triangle & 1u) << 7));

    dst[5] = (uint8_t)(((pad->l1      & 1u) << 0) |
                       ((pad->r1      & 1u) << 1) |
                       ((pad->l2_btn  & 1u) << 2) |
                       ((pad->r2_btn  & 1u) << 3) |
                       ((pad->share   & 1u) << 4) |
                       ((pad->options & 1u) << 5) |
                       ((pad->l3      & 1u) << 6) |
                       ((pad->r3      & 1u) << 7));

    dst[6] = (uint8_t)(((pad->ps             & 1u) << 0) |
                       ((pad->touchpad_click & 1u) << 1) |
                       ((pad->seq & 0x3Fu) << 2));

    dst[7] = pad->l2_analog;
    dst[8] = pad->r2_analog;
}

int canonical_to_ds4_usb(const CanonicalPad *pad, uint8_t *out, size_t out_len) {
    if (!pad || !out) return HID_ERR_NULL;
    if (out_len < DS4_USB_REPORT_SIZE) return HID_ERR_LEN;

    memset(out, 0, DS4_USB_REPORT_SIZE);
    out[0] = 0x01u; /* DS4 USB Report ID */
    write_ds4_core_bytes(pad, out + 1);
    return HID_OK;
}

int canonical_to_ds4_bt(const CanonicalPad *pad, uint8_t *out, size_t out_len) {
    if (!pad || !out) return HID_ERR_NULL;
    if (out_len < DS4_BT_REPORT_SIZE) return HID_ERR_LEN;

    memset(out, 0, DS4_BT_REPORT_SIZE);
    out[0] = 0x11u; /* DS4 BT Extended Report ID */
    out[1] = 0xC0u; /* Standard HID poll/CRC flags */
    out[2] = 0x00u;
    write_ds4_core_bytes(pad, out + 3);

    uint32_t crc = ds4_bt_crc32(out, 74u);
    out[74] = (uint8_t)(crc & 0xFFu);
    out[75] = (uint8_t)((crc >> 8) & 0xFFu);
    out[76] = (uint8_t)((crc >> 16) & 0xFFu);
    out[77] = (uint8_t)((crc >> 24) & 0xFFu);
    return HID_OK;
}

int pad_translate_to_ds4_usb(const uint8_t *in, size_t in_len, InputSource src,
                             uint8_t *out, size_t out_len) {
    CanonicalPad pad;
    int rc = pad_parse_report(in, in_len, src, &pad);
    if (rc != HID_OK) return rc;
    return canonical_to_ds4_usb(&pad, out, out_len);
}

int pad_translate_to_ds4_bt(const uint8_t *in, size_t in_len, InputSource src,
                            uint8_t *out, size_t out_len) {
    CanonicalPad pad;
    int rc = pad_parse_report(in, in_len, src, &pad);
    if (rc != HID_OK) return rc;
    return canonical_to_ds4_bt(&pad, out, out_len);
}

const char *input_source_name(InputSource src) {
    switch (src) {
        case INPUT_SRC_DUALSENSE_USB:    return "dualsense-usb";
        case INPUT_SRC_DUALSENSE_BT_EXT: return "dualsense-bt-ext";
        case INPUT_SRC_DUALSENSE_BT_MIN: return "dualsense-bt-min";
        case INPUT_SRC_XBOX_BT_HID:      return "xbox-bt-hid";
        default:                         return "unknown";
    }
}
