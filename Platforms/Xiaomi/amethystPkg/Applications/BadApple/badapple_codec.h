/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#ifndef BADAPPLE_CODEC_H
#define BADAPPLE_CODEC_H

#include <stdint.h>
#include <stddef.h>

#define BAP_MAGIC 0x31504142U /* "BAP1" */

#define BAP_OK          0
#define BAP_ERR_BADDATA 2 /* Maps to BA-02 */
#define BAP_ERR_DECODE  5 /* Maps to BA-05 */

typedef struct {
    uint32_t magic;
    uint16_t width;
    uint16_t height;
    uint32_t fps_num;
    uint32_t fps_den;
    uint32_t frame_count;
    uint32_t flags;
    uint32_t data_crc32;
    uint32_t header_crc32;
} bap_header_t;

typedef struct {
    const uint8_t *data;
    size_t         data_size;
    size_t         cursor;
    bap_header_t   hdr;
    uint32_t       frame_bytes;
    uint32_t       current_frame;
} bap_decoder_t;

uint32_t bap_crc32(const uint8_t *buf, size_t len);
int bap_init(bap_decoder_t *dec, const uint8_t *data, size_t data_size);
int bap_next_frame(bap_decoder_t *dec, uint8_t *frame_buf);

#endif /* BADAPPLE_CODEC_H */
