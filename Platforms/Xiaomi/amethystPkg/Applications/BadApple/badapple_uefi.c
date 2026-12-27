/* SPDX-License-Identifier: BSD-2-Clause-Patent */
#include "uefi_min.h"
#include "badapple_codec.h"
#include "font5x7.h"

static EFI_GUID gEfiGopGuid =
    {0x9042a9de, 0x23dc, 0x4a38, {0x96, 0xfb, 0x7a, 0xde, 0xd0, 0x80, 0x51, 0x6a}};
static EFI_GUID gEfiHobListGuid =
    {0x7739f24c, 0x93d7, 0x11d4, {0x9a, 0x3a, 0x00, 0x90, 0x27, 0x3f, 0xc1, 0x4d}};
static EFI_GUID gEmbeddedPayloadHobGuid =
    {0xA8E7F3A4, 0xE28B, 0x4E66, {0xA4, 0x6E, 0x99, 0x72, 0x78, 0x65, 0x72, 0x31}};

#ifdef BADAPPLE_ALLOW_FS_READ
static EFI_GUID gEfiLoadedImageGuid =
    {0x5B1B31A1, 0x9562, 0x11d2, {0x8E, 0x3F, 0x00, 0xA0, 0xC9, 0x69, 0x72, 0x3B}};
static EFI_GUID gEfiSimpleFsGuid =
    {0x0964e5b22, 0x6459, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
static EFI_GUID gEfiFileInfoGuid =
    {0x09576e92, 0x6d3f, 0x11d2, {0x8e, 0x39, 0x00, 0xa0, 0xc9, 0x69, 0x72, 0x3b}};
#endif

typedef struct {
    uint64_t Base;
    uint64_t Size;
} EMBEDDED_PAYLOAD;

static EFI_SYSTEM_TABLE *gST;
static EFI_BOOT_SERVICES *gBS;
static EFI_RUNTIME_SERVICES *gRT;
static EFI_GRAPHICS_OUTPUT_PROTOCOL *gGop;
static uint32_t gWhitePixel = 0x00FFFFFFU;
static uint32_t gBlackPixel = 0x00000000U;

static int guid_eq(const EFI_GUID *a, const EFI_GUID *b) {
    const uint8_t *pa = (const uint8_t *)a;
    const uint8_t *pb = (const uint8_t *)b;
    for (int i = 0; i < 16; i++) {
        if (pa[i] != pb[i]) return 0;
    }
    return 1;
}

static uint64_t read_cntfrq(void) {
    uint64_t v;
    __asm__ volatile ("mrs %0, cntfrq_el0" : "=r"(v));
    return v;
}

static uint64_t read_cntvct(void) {
    uint64_t v;
    __asm__ volatile ("isb\n\tmrs %0, cntvct_el0" : "=r"(v));
    return v;
}

static void con_print_ascii(const char *s) {
    if (!gST || !gST->ConOut || !gST->ConOut->OutputString) return;
    CHAR16 buf[128];
    int n = 0;
    while (*s) {
        if (*s == '\n') {
            buf[n++] = '\r';
        }
        buf[n++] = (CHAR16)(uint8_t)*s++;
        if (n >= 125) {
            buf[n] = 0;
            gST->ConOut->OutputString(gST->ConOut, buf);
            n = 0;
        }
    }
    if (n > 0) {
        buf[n] = 0;
        gST->ConOut->OutputString(gST->ConOut, buf);
    }
}

static int poll_key_pressed(void) {
    if (!gST || !gST->ConIn || !gST->ConIn->ReadKeyStroke) return 0;
    EFI_INPUT_KEY key;
    if (gST->ConIn->ReadKeyStroke(gST->ConIn, &key) == EFI_SUCCESS) {
        return 1;
    }
    return 0;
}

static void wait_seconds_or_key(uint32_t seconds, int allow_key) {
    uint64_t freq = read_cntfrq();
    if (freq == 0) freq = 19200000ULL;
    uint64_t end = read_cntvct() + (uint64_t)seconds * freq;
    while (read_cntvct() < end) {
        if (allow_key && poll_key_pressed()) {
            break;
        }
    }
}

static void do_reboot(void) {
    if (gRT && gRT->ResetSystem) {
        gRT->ResetSystem(EfiResetCold, EFI_SUCCESS, 0, NULL);
    }
    for (;;) {
        __asm__ volatile ("wfi");
    }
}

static void fb_clear(uint32_t color) {
    if (!gGop || !gGop->Mode || !gGop->Mode->Info) return;
    uint32_t w = gGop->Mode->Info->HorizontalResolution;
    uint32_t h = gGop->Mode->Info->VerticalResolution;
    uint32_t stride = gGop->Mode->Info->PixelsPerScanLine;
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)gGop->Mode->FrameBufferBase;
    for (uint32_t y = 0; y < h; y++) {
        volatile uint32_t *row = fb + (uint64_t)y * stride;
        for (uint32_t x = 0; x < w; x++) {
            row[x] = color;
        }
    }
}

/* Draw a pixel in rotated landscape coordinates (lx: left->right along phone long edge, ly: top->bottom along short edge) */
static void fb_put_pixel_rot(uint32_t lx, uint32_t ly, uint32_t color) {
    uint32_t w = gGop->Mode->Info->HorizontalResolution;
    uint32_t h = gGop->Mode->Info->VerticalResolution;
    uint32_t stride = gGop->Mode->Info->PixelsPerScanLine;
    /* Landscape (lx, ly) -> portrait (sx = w - 1 - ly, sy = lx) */
    if (lx >= h || ly >= w) return;
    uint32_t sx = w - 1U - ly;
    uint32_t sy = lx;
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)gGop->Mode->FrameBufferBase;
    fb[(uint64_t)sy * stride + sx] = color;
}

static void draw_text_rot(uint32_t lx, uint32_t ly, const char *s, uint32_t scale, uint32_t color) {
    uint32_t cx = lx;
    while (*s) {
        const uint8_t *g = font5x7_glyph(*s++);
        for (uint32_t col = 0; col < 5; col++) {
            uint8_t bits = g[col];
            for (uint32_t row = 0; row < 7; row++) {
                if (bits & (1U << row)) {
                    for (uint32_t dy = 0; dy < scale; dy++) {
                        for (uint32_t dx = 0; dx < scale; dx++) {
                            fb_put_pixel_rot(cx + col * scale + dx, ly + row * scale + dy, color);
                        }
                    }
                }
            }
        }
        cx += 6U * scale;
    }
}

static uint32_t text_width_px(const char *s, uint32_t scale) {
    uint32_t len = 0;
    while (s[len]) len++;
    if (len == 0) return 0;
    return (len * 6U - 1U) * scale;
}

static void draw_centered_text_rot(uint32_t ly, const char *s, uint32_t scale, uint32_t color) {
    uint32_t lw = gGop->Mode->Info->VerticalResolution;
    uint32_t tw = text_width_px(s, scale);
    uint32_t lx = (tw < lw) ? (lw - tw) / 2U : 0U;
    draw_text_rot(lx, ly, s, scale, color);
}

static void show_error_and_reboot(const char *code, const char *msg) {
    con_print_ascii("\nERROR ");
    con_print_ascii(code);
    con_print_ascii(": ");
    con_print_ascii(msg);
    con_print_ascii("\n");
    if (gGop && gGop->Mode && gGop->Mode->FrameBufferBase != 0 &&
        gGop->Mode->Info->PixelFormat < PixelBltOnly) {
        con_print_ascii("PLAYBACK_START\n"); fb_clear(gBlackPixel);
        uint32_t lh = gGop->Mode->Info->HorizontalResolution;
        uint32_t scale = (lh >= 1000U) ? 10U : 5U;
        draw_centered_text_rot(lh / 3U, code, scale, gWhitePixel);
        draw_centered_text_rot(lh / 3U + 12U * scale, msg, scale / 2U ? scale / 2U : 2U, gWhitePixel);
    }
    wait_seconds_or_key(15, 1);
    do_reboot();
}

static void u32_to_str(uint32_t v, char *buf) {
    char tmp[16];
    int n = 0;
    if (v == 0) {
        buf[0] = '0'; buf[1] = 0; return;
    }
    while (v > 0) {
        tmp[n++] = (char)('0' + (v % 10U));
        v /= 10U;
    }
    for (int i = 0; i < n; i++) buf[i] = tmp[n - 1 - i];
    buf[n] = 0;
}

static void append_str(char *dst, const char *src) {
    while (*dst) dst++;
    while (*src) *dst++ = *src++;
    *dst = 0;
}

static void append_tenths(char *dst, uint64_t val_x10) {
    char num[16];
    u32_to_str((uint32_t)(val_x10 / 10ULL), num);
    append_str(dst, num);
    append_str(dst, ".");
    num[0] = (char)('0' + (val_x10 % 10ULL));
    num[1] = 0;
    append_str(dst, num);
}

static int find_embedded_payload(const uint8_t **out_data, size_t *out_size) {
    for (UINTN i = 0; i < gST->NumberOfTableEntries; i++) {
        if (guid_eq(&gST->ConfigurationTable[i].VendorGuid, &gEfiHobListGuid)) {
            const uint8_t *hob = (const uint8_t *)gST->ConfigurationTable[i].VendorTable;
            while (hob) {
                const EFI_HOB_GENERIC_HEADER *hdr = (const EFI_HOB_GENERIC_HEADER *)hob;
                if (hdr->HobType == EFI_HOB_TYPE_END_OF_HOB_LIST) break;
                if (hdr->HobType == EFI_HOB_TYPE_GUID_EXTENSION) {
                    const EFI_HOB_GUID_TYPE *gh = (const EFI_HOB_GUID_TYPE *)hob;
                    if (guid_eq(&gh->Name, &gEmbeddedPayloadHobGuid)) {
                        const EMBEDDED_PAYLOAD *ep = (const EMBEDDED_PAYLOAD *)(gh + 1);
                        if (ep->Base != 0 && ep->Size != 0) {
                            *out_data = (const uint8_t *)(uintptr_t)ep->Base;
                            *out_size = (size_t)ep->Size;
                            return 1;
                        }
                    }
                }
                if (hdr->HobLength == 0) break;
                hob += hdr->HobLength;
            }
        }
    }
    return 0;
}

#ifdef BADAPPLE_ALLOW_FS_READ
static int load_payload_from_fs(EFI_HANDLE ImageHandle, const uint8_t **out_data, size_t *out_size) {
    EFI_LOADED_IMAGE_PROTOCOL *li = NULL;
    if (EFI_ERROR(gBS->HandleProtocol(ImageHandle, &gEfiLoadedImageGuid, (void **)&li)) || !li) {
        return 0;
    }
    EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *sfs = NULL;
    if (EFI_ERROR(gBS->HandleProtocol(li->DeviceHandle, &gEfiSimpleFsGuid, (void **)&sfs)) || !sfs) {
        return 0;
    }
    EFI_FILE_PROTOCOL *root = NULL;
    if (EFI_ERROR(sfs->OpenVolume(sfs, &root)) || !root) {
        return 0;
    }
    EFI_FILE_PROTOCOL *file = NULL;
    CHAR16 fname[] = {'b','a','d','a','p','p','l','e','.','b','i','n',0};
    if (EFI_ERROR(root->Open(root, &file, fname, 1ULL /* READ ONLY */, 0)) || !file) {
        root->Close(root);
        return 0;
    }
    uint8_t info_buf[256];
    UINTN info_sz = sizeof(info_buf);
    if (EFI_ERROR(file->GetInfo(file, &gEfiFileInfoGuid, &info_sz, info_buf))) {
        file->Close(file);
        root->Close(root);
        return 0;
    }
    /* EFI_FILE_INFO.FileSize is at offset 8 (uint64_t) */
    uint64_t fsize = *(uint64_t *)(info_buf + 8);
    if (fsize == 0 || fsize > 64ULL * 1024ULL * 1024ULL) {
        file->Close(file);
        root->Close(root);
        return 0;
    }
    void *buf = NULL;
    if (EFI_ERROR(gBS->AllocatePool(EfiBootServicesData, (UINTN)fsize, &buf)) || !buf) {
        file->Close(file);
        root->Close(root);
        show_error_and_reboot("BA-03", "OUT OF MEMORY");
        return 0;
    }
    UINTN read_sz = (UINTN)fsize;
    EFI_STATUS st = file->Read(file, &read_sz, buf);
    file->Close(file);
    root->Close(root);
    if (EFI_ERROR(st) || read_sz != (UINTN)fsize) {
        gBS->FreePool(buf);
        return 0;
    }
    *out_data = (const uint8_t *)buf;
    *out_size = (size_t)fsize;
    return 1;
}
#endif

EFI_STATUS EfiMain(EFI_HANDLE ImageHandle, EFI_SYSTEM_TABLE *SystemTable) {
    gST = SystemTable;
    gBS = SystemTable->BootServices;
    gRT = SystemTable->RuntimeServices;

    if (gBS && gBS->SetWatchdogTimer) {
        gBS->SetWatchdogTimer(0, 0, 0, NULL);
    }
    if (gST && gST->ConIn && gST->ConIn->Reset) {
        gST->ConIn->Reset(gST->ConIn, 0);
    }

    if (!gBS || EFI_ERROR(gBS->LocateProtocol(&gEfiGopGuid, NULL, (void **)&gGop)) ||
        !gGop || !gGop->Mode || !gGop->Mode->Info || gGop->Mode->FrameBufferBase == 0) {
        show_error_and_reboot("BA-01", "NO GOP");
    }

    EFI_GRAPHICS_OUTPUT_MODE_INFORMATION *info = gGop->Mode->Info;
    if (info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor ||
        info->PixelFormat == PixelBlueGreenRedReserved8BitPerColor) {
        gWhitePixel = 0x00FFFFFFU;
        gBlackPixel = 0x00000000U;
    } else if (info->PixelFormat == PixelBitMask) {
        gWhitePixel = info->PixelInformation.RedMask |
                      info->PixelInformation.GreenMask |
                      info->PixelInformation.BlueMask;
        gBlackPixel = 0x00000000U;
        if (gWhitePixel == 0) {
            show_error_and_reboot("BA-04", "UNKNOWN PIXEL FORMAT");
        }
    } else {
        show_error_and_reboot("BA-04", "UNKNOWN PIXEL FORMAT");
    }

    const uint8_t *payload = NULL;
    size_t payload_size = 0;
    if (!find_embedded_payload(&payload, &payload_size)) {
#ifdef BADAPPLE_ALLOW_FS_READ
        if (!load_payload_from_fs(ImageHandle, &payload, &payload_size)) {
            show_error_and_reboot("BA-02", "BAD DATA OR MISSING");
        }
#else
        (void)ImageHandle;
        show_error_and_reboot("BA-02", "NO EMBEDDED DATA");
#endif
    }

    bap_decoder_t dec;
    if (bap_init(&dec, payload, payload_size) != BAP_OK) {
        show_error_and_reboot("BA-02", "BAD DATA OR CHECKSUM");
    }

    uint32_t W = info->HorizontalResolution;
    uint32_t H = info->VerticalResolution;
    uint32_t stride = info->PixelsPerScanLine;

    /* Fit rotated 4:3 (video height along W, video width along H) */
    uint32_t disp_w = (H * 3U) / 4U;
    if (disp_w > W) disp_w = W;
    uint32_t disp_h = (disp_w * 4U) / 3U;
    if (disp_h > H) disp_h = H;
    uint32_t off_x = (W - disp_w) / 2U;
    uint32_t off_y = (H - disp_h) / 2U;

    uint8_t *cur_frame = NULL;
    uint8_t *prev_frame = NULL;
    uint32_t *backbuf = NULL;
    uint16_t *x_map = NULL;
    uint16_t *y_map = NULL;

    if (EFI_ERROR(gBS->AllocatePool(EfiBootServicesData, dec.frame_bytes, (void **)&cur_frame)) ||
        EFI_ERROR(gBS->AllocatePool(EfiBootServicesData, dec.frame_bytes, (void **)&prev_frame)) ||
        EFI_ERROR(gBS->AllocatePool(EfiBootServicesData, (UINTN)disp_w * disp_h * 4U, (void **)&backbuf)) ||
        EFI_ERROR(gBS->AllocatePool(EfiBootServicesData, (UINTN)disp_w * 2U, (void **)&x_map)) ||
        EFI_ERROR(gBS->AllocatePool(EfiBootServicesData, (UINTN)disp_h * 2U, (void **)&y_map))) {
        show_error_and_reboot("BA-03", "OUT OF MEMORY");
    }

    for (uint32_t i = 0; i < dec.frame_bytes; i++) {
        cur_frame[i] = 0;
        prev_frame[i] = 0;
    }
    for (uint32_t dx = 0; dx < disp_w; dx++) {
        uint32_t vy = (uint32_t)dec.hdr.height - 1U - (dx * (uint32_t)dec.hdr.height) / disp_w;
        x_map[dx] = (uint16_t)vy;
    }
    for (uint32_t dy = 0; dy < disp_h; dy++) {
        uint32_t vx = (dy * (uint32_t)dec.hdr.width) / disp_h;
        y_map[dy] = (uint16_t)vx;
    }

    /* Countdown: BAD APPLE + 3, 2, 1 */
    uint64_t freq = read_cntfrq();
    if (freq == 0) freq = 19200000ULL;

    uint32_t c_scale = (W >= 1000U) ? 10U : 5U;
    const char *cd_nums[3] = {"3", "2", "1"};
    for (int c = 0; c < 3; c++) {
        con_print_ascii("PLAYBACK_START\n"); fb_clear(gBlackPixel);
        draw_centered_text_rot(W / 3U, "BAD APPLE", c_scale, gWhitePixel);
        draw_centered_text_rot(W / 3U + 10U * c_scale, cd_nums[c], c_scale * 2U, gWhitePixel);
        uint64_t step_end = read_cntvct() + freq;
        while (read_cntvct() < step_end) {
            if (poll_key_pressed()) do_reboot();
        }
    }

    con_print_ascii("PLAYBACK_START\n"); fb_clear(gBlackPixel);

    uint32_t row_bytes = dec.hdr.width / 8U;
    uint32_t shown_frames = 0;
    uint32_t late_frames = 0;
    uint64_t max_frame_ticks = 0;
    volatile uint32_t *fb = (volatile uint32_t *)(uintptr_t)gGop->Mode->FrameBufferBase;

    uint64_t t_start = read_cntvct();

    for (uint32_t fi = 0; fi < dec.hdr.frame_count; fi++) {
        if (poll_key_pressed()) {
            do_reboot();
        }

        uint64_t t_frame_begin = read_cntvct();
        int rc = bap_next_frame(&dec, cur_frame);
        if (rc == BAP_ERR_BADDATA) {
            show_error_and_reboot("BA-02", "BAD FRAME DATA");
        } else if (rc != BAP_OK) {
            show_error_and_reboot("BA-05", "DECODE ERROR");
        }

        uint64_t t_target = t_start + ((uint64_t)fi * dec.hdr.fps_den * freq) / dec.hdr.fps_num;
        uint64_t t_next   = t_start + ((uint64_t)(fi + 1U) * dec.hdr.fps_den * freq) / dec.hdr.fps_num;

        uint64_t now = read_cntvct();
        if (fi > 0 && now >= t_next && (fi + 1U) < dec.hdr.frame_count) {
            late_frames++;
            continue;
        }

        while (read_cntvct() < t_target) {
            if (poll_key_pressed()) {
                do_reboot();
            }
        }

        /* Update RAM backbuffer and track changed rows */
        uint32_t min_dy = disp_h;
        uint32_t max_dy = 0;

        for (uint32_t dy = 0; dy < disp_h; dy++) {
            uint32_t vx = y_map[dy];
            uint32_t byte_col = vx >> 3;
            uint8_t  bit_mask = (uint8_t)(0x80U >> (vx & 7U));
            int row_dirty = (fi == 0);

            if (!row_dirty) {
                /* Quick check along video column? Even faster: check mapped pixels or scan */
                for (uint32_t dx = 0; dx < disp_w; dx++) {
                    uint32_t vy = x_map[dx];
                    uint32_t off = vy * row_bytes + byte_col;
                    if ((cur_frame[off] ^ prev_frame[off]) & bit_mask) {
                        row_dirty = 1;
                        break;
                    }
                }
            }

            if (row_dirty) {
                uint32_t *bb_row = backbuf + (uint64_t)dy * disp_w;
                for (uint32_t dx = 0; dx < disp_w; dx++) {
                    uint32_t vy = x_map[dx];
                    uint32_t off = vy * row_bytes + byte_col;
                    bb_row[dx] = (cur_frame[off] & bit_mask) ? gWhitePixel : gBlackPixel;
                }
                if (dy < min_dy) min_dy = dy;
                if (dy > max_dy) max_dy = dy;
            }
        }

        /* Copy only changed rows to GOP framebuffer */
        if (min_dy <= max_dy) {
            for (uint32_t dy = min_dy; dy <= max_dy; dy++) {
                const uint32_t *src = backbuf + (uint64_t)dy * disp_w;
                volatile uint32_t *dst = fb + (uint64_t)(off_y + dy) * stride + off_x;
                for (uint32_t dx = 0; dx < disp_w; dx++) {
                    dst[dx] = src[dx];
                }
            }
        }

        for (uint32_t i = 0; i < dec.frame_bytes; i++) {
            prev_frame[i] = cur_frame[i];
        }
        shown_frames++;

        uint64_t fticks = read_cntvct() - t_frame_begin;
        if (fticks > max_frame_ticks) max_frame_ticks = fticks;
    }

    uint64_t t_end = read_cntvct();
    uint64_t total_ms = ((t_end - t_start) * 1000ULL) / freq;
    uint64_t avg_fps_x10 = (total_ms > 0) ? (((uint64_t)shown_frames * 10000ULL) / total_ms) : 0;
    uint64_t max_ms_x10 = (max_frame_ticks * 10000ULL) / freq;

    char line1[64] = "FRAMES: ";
    char tmp[16];
    u32_to_str(shown_frames, tmp); append_str(line1, tmp);
    append_str(line1, "/");
    u32_to_str(dec.hdr.frame_count, tmp); append_str(line1, tmp);

    char line2[64] = "LATE: ";
    u32_to_str(late_frames, tmp); append_str(line2, tmp);

    char line3[64] = "AVG FPS: ";
    append_tenths(line3, avg_fps_x10);

    char line4[64] = "MAX FRAME: ";
    append_tenths(line4, max_ms_x10);
    append_str(line4, " MS");

    char line5[64] = "DURATION: ";
    append_tenths(line5, total_ms / 100ULL);
    append_str(line5, " S");

    con_print_ascii("PLAYBACK_END\n");
    con_print_ascii(line1); con_print_ascii("\n");
    con_print_ascii(line2); con_print_ascii("\n");
    con_print_ascii(line3); con_print_ascii("\n");
    con_print_ascii(line4); con_print_ascii("\n");
    con_print_ascii(line5); con_print_ascii("\n");

    con_print_ascii("PLAYBACK_START\n"); fb_clear(gBlackPixel);
    uint32_t es = (W >= 1000U) ? 6U : 3U;
    uint32_t y0 = W / 5U;
    draw_centered_text_rot(y0 + 0U * es * 12U, line1, es, gWhitePixel);
    draw_centered_text_rot(y0 + 1U * es * 12U, line2, es, gWhitePixel);
    draw_centered_text_rot(y0 + 2U * es * 12U, line3, es, gWhitePixel);
    draw_centered_text_rot(y0 + 3U * es * 12U, line4, es, gWhitePixel);
    draw_centered_text_rot(y0 + 4U * es * 12U, "REBOOT IN 20S OR KEY", es, gWhitePixel);

    wait_seconds_or_key(20, 1);
    do_reboot();
    return EFI_SUCCESS;
}
