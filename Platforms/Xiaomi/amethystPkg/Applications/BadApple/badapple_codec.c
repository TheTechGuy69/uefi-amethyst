/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "badapple_codec.h"

static uint16_t read_u16_le(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_u32_le(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

uint32_t bap_crc32(const uint8_t *buf, size_t len) {
    uint32_t crc = 0xFFFFFFFFU;
    for (size_t i = 0; i < len; i++) {
        crc ^= buf[i];
        for (int b = 0; b < 8; b++) {
            uint32_t mask = (uint32_t)(-(int32_t)(crc & 1U));
            crc = (crc >> 1) ^ (0xEDB88320U & mask);
        }
    }
    return ~crc;
}

int bap_init(bap_decoder_t *dec, const uint8_t *data, size_t data_size) {
    if (!dec || !data || data_size < 32U) {
        return BAP_ERR_BADDATA;
    }

    dec->hdr.magic        = read_u32_le(data + 0);
    dec->hdr.width        = read_u16_le(data + 4);
    dec->hdr.height       = read_u16_le(data + 6);
    dec->hdr.fps_num      = read_u32_le(data + 8);
    dec->hdr.fps_den      = read_u32_le(data + 12);
    dec->hdr.frame_count  = read_u32_le(data + 16);
    dec->hdr.flags        = read_u32_le(data + 20);
    dec->hdr.data_crc32   = read_u32_le(data + 24);
    dec->hdr.header_crc32 = read_u32_le(data + 28);

    if (dec->hdr.magic != BAP_MAGIC) {
        return BAP_ERR_BADDATA;
    }
    if (bap_crc32(data, 28U) != dec->hdr.header_crc32) {
        return BAP_ERR_BADDATA;
    }
    if (dec->hdr.width == 0 || dec->hdr.height == 0 ||
        (dec->hdr.width % 8U) != 0 ||
        dec->hdr.fps_num == 0 || dec->hdr.fps_den == 0 ||
        dec->hdr.frame_count == 0) {
        return BAP_ERR_BADDATA;
    }

    uint64_t fb = ((uint64_t)dec->hdr.width / 8U) * (uint64_t)dec->hdr.height;
    if (fb == 0 || fb > 0x1000000U) {
        return BAP_ERR_BADDATA;
    }
    dec->frame_bytes = (uint32_t)fb;

    if (bap_crc32(data + 32U, data_size - 32U) != dec->hdr.data_crc32) {
        return BAP_ERR_BADDATA;
    }

    dec->data          = data;
    dec->data_size     = data_size;
    dec->cursor        = 32U;
    dec->current_frame = 0;
    return BAP_OK;
}

int bap_next_frame(bap_decoder_t *dec, uint8_t *frame_buf) {
    if (!dec || !frame_buf || dec->current_frame >= dec->hdr.frame_count) {
        return BAP_ERR_DECODE;
    }
    if (dec->cursor > dec->data_size || (dec->data_size - dec->cursor) < 8U) {
        return BAP_ERR_BADDATA;
    }

    const uint8_t *rec = dec->data + dec->cursor;
    uint8_t  ftype        = rec[0];
    uint16_t payload_size = read_u16_le(rec + 2);
    uint32_t frame_crc32  = read_u32_le(rec + 4);
    dec->cursor += 8U;

    if (ftype > 1U) {
        return BAP_ERR_BADDATA;
    }
    if (payload_size > (dec->data_size - dec->cursor)) {
        return BAP_ERR_BADDATA;
    }

    const uint8_t *p   = dec->data + dec->cursor;
    const uint8_t *end = p + payload_size;
    dec->cursor += payload_size;

    uint32_t out_pos = 0;
    uint32_t out_len = dec->frame_bytes;

    while (p < end) {
        uint8_t ctrl = *p++;
        if (ctrl < 0x80U) {
            uint32_t run = (uint32_t)ctrl + 1U;
            if (p >= end || run > (out_len - out_pos)) {
                return BAP_ERR_BADDATA;
            }
            uint8_t val = *p++;
            if (ftype == 0U) {
                for (uint32_t i = 0; i < run; i++) {
                    frame_buf[out_pos + i] = val;
                }
            } else if (val != 0U) {
                for (uint32_t i = 0; i < run; i++) {
                    frame_buf[out_pos + i] ^= val;
                }
            }
            out_pos += run;
        } else {
            uint32_t lit = (uint32_t)(ctrl & 0x7FU) + 1U;
            if ((size_t)(end - p) < lit || lit > (out_len - out_pos)) {
                return BAP_ERR_BADDATA;
            }
            if (ftype == 0U) {
                for (uint32_t i = 0; i < lit; i++) {
                    frame_buf[out_pos + i] = p[i];
                }
            } else {
                for (uint32_t i = 0; i < lit; i++) {
                    frame_buf[out_pos + i] ^= p[i];
                }
            }
            p += lit;
            out_pos += lit;
        }
    }

    if (out_pos != out_len) {
        return BAP_ERR_BADDATA;
    }
    if (bap_crc32(frame_buf, out_len) != frame_crc32) {
        return BAP_ERR_BADDATA;
    }

    dec->current_frame++;
    return BAP_OK;
}
