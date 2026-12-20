/* JPEG pictures decoded as the original game decoded them: its Image.dll
 * loads them with SDL_image 1.2, which uses the IJG's libjpeg 6b (the
 * jpeg.dll next to it) asking for RGB and nothing else (islow IDCT, fancy
 * upsampling). Measured against the original: every background pixel the
 * same, where stb_image's decoder is one step off in some.
 *
 * In C: libjpeg reports errors by longjmp()ing out of it. */
#include <setjmp.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

#include "jpeglib.h"

struct error_mgr {
    struct jpeg_error_mgr pub;
    jmp_buf jump;
};

static void on_error(j_common_ptr cinfo) { longjmp(((struct error_mgr*)cinfo->err)->jump, 1); }
static void quiet(j_common_ptr cinfo) { (void)cinfo; }

/* The bytes in memory as the source (6b has no jpeg_mem_src()). */
static void init_source(j_decompress_ptr cinfo) { (void)cinfo; }
static void term_source(j_decompress_ptr cinfo) { (void)cinfo; }

static boolean fill_input_buffer(j_decompress_ptr cinfo) {
    /* Past the end: an end-of-image marker, as jdatasrc.c does for a short file. */
    static const JOCTET eoi[2] = {0xFF, JPEG_EOI};
    cinfo->src->next_input_byte = eoi;
    cinfo->src->bytes_in_buffer = 2;
    return TRUE;
}

static void skip_input_data(j_decompress_ptr cinfo, long count) {
    struct jpeg_source_mgr* src = cinfo->src;
    if (count <= 0) return;
    if ((size_t)count > src->bytes_in_buffer) {
        fill_input_buffer(cinfo);
        return;
    }
    src->next_input_byte += count;
    src->bytes_in_buffer -= (size_t)count;
}

/* RGBA, 4 bytes a pixel (alpha 255), malloc()ed; NULL if it is not a JPEG
 * libjpeg 6b turns into RGB (a broken one, or grey or CMYK ones). */
unsigned char* fx_jpeg_decode(const unsigned char* data, size_t size, int* width, int* height) {
    struct jpeg_decompress_struct cinfo;
    struct error_mgr err;
    struct jpeg_source_mgr src;
    unsigned char* volatile out = NULL;

    cinfo.err = jpeg_std_error(&err.pub);
    err.pub.error_exit = on_error;
    err.pub.output_message = quiet;
    if (setjmp(err.jump)) {
        jpeg_destroy_decompress(&cinfo);
        free(out);
        return NULL;
    }
    jpeg_create_decompress(&cinfo);
    src.next_input_byte = data;
    src.bytes_in_buffer = size;
    src.init_source = init_source;
    src.fill_input_buffer = fill_input_buffer;
    src.skip_input_data = skip_input_data;
    src.resync_to_restart = jpeg_resync_to_restart;
    src.term_source = term_source;
    cinfo.src = &src;

    jpeg_read_header(&cinfo, TRUE);
    cinfo.out_color_space = JCS_RGB;  /* as IMG_jpg.c of SDL_image 1.2 */
    cinfo.quantize_colors = FALSE;
    jpeg_start_decompress(&cinfo);
    {
        const size_t w = cinfo.output_width, h = cinfo.output_height;
        out = (unsigned char*)malloc(w * h * 4);
        if (!out) longjmp(err.jump, 1);
        while (cinfo.output_scanline < cinfo.output_height) {
            unsigned char* row = out + (size_t)cinfo.output_scanline * w * 4;
            JSAMPROW rows[1];
            size_t x;
            rows[0] = row;
            jpeg_read_scanlines(&cinfo, rows, 1);
            /* RGB to RGBA in place, from the right so nothing is read after it is written. */
            for (x = w; x-- > 0;) {
                row[x * 4 + 3] = 255;
                row[x * 4 + 2] = row[x * 3 + 2];
                row[x * 4 + 1] = row[x * 3 + 1];
                row[x * 4 + 0] = row[x * 3 + 0];
            }
        }
        *width = (int)w;
        *height = (int)h;
    }
    jpeg_finish_decompress(&cinfo);
    jpeg_destroy_decompress(&cinfo);
    return out;
}
