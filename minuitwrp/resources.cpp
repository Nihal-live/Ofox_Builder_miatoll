/*
 * Copyright (C) 2007 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <setjmp.h>
#include <unistd.h>

#include <fcntl.h>
#include <stdio.h>

#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/types.h>

#include <linux/fb.h>
#include <linux/kd.h>

#include <png.h>

#include <pixelflinger/pixelflinger.h>
#ifdef TW_INCLUDE_JPEG
extern "C" {
#include "jpeglib.h"
}
#endif
#include "minuitwrp/minui.h"

#define SURFACE_DATA_ALIGNMENT 8

static GGLSurface* malloc_surface(size_t data_size) {
    size_t size = sizeof(GGLSurface) + data_size + SURFACE_DATA_ALIGNMENT;
    unsigned char* temp = reinterpret_cast<unsigned char*>(malloc(size));
    if (temp == NULL) return NULL;
    GGLSurface* surface = reinterpret_cast<GGLSurface*>(temp);
    surface->data = temp + sizeof(GGLSurface) +
        (SURFACE_DATA_ALIGNMENT - (sizeof(GGLSurface) % SURFACE_DATA_ALIGNMENT));
    return surface;
}

static int open_png(const char* name, png_structp* png_ptr, png_infop* info_ptr,
                    png_uint_32* width, png_uint_32* height, png_byte* channels, FILE** fpp) {
    char resPath[256];
    unsigned char header[8];
    int result = 0;
    int color_type, bit_depth;
    size_t bytesRead;

    snprintf(resPath, sizeof(resPath)-1, TWRES "images/%s.png", name);
    resPath[sizeof(resPath)-1] = '\0';
    FILE* fp = fopen(resPath, "rb");
    if (fp == NULL) {
        fp = fopen(name, "rb");
        if (fp == NULL) {
            result = -1;
            goto exit;
        }
    }

    bytesRead = fread(header, 1, sizeof(header), fp);
    if (bytesRead != sizeof(header)) {
        result = -2;
        goto exit;
    }

    if (png_sig_cmp(header, 0, sizeof(header))) {
        result = -3;
        goto exit;
    }

    *png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
    if (!*png_ptr) {
        result = -4;
        goto exit;
    }

    *info_ptr = png_create_info_struct(*png_ptr);
    if (!*info_ptr) {
        result = -5;
        goto exit;
    }

    if (setjmp(png_jmpbuf(*png_ptr))) {
        result = -6;
        goto exit;
    }

    png_init_io(*png_ptr, fp);
    png_set_sig_bytes(*png_ptr, sizeof(header));
    png_read_info(*png_ptr, *info_ptr);

    png_get_IHDR(*png_ptr, *info_ptr, width, height, &bit_depth,
            &color_type, NULL, NULL, NULL);

    // Normalise every PNG flavour to 8-bit gray, RGB or RGBA. Previously
    // 16-bit, interlaced, grayscale/alpha and tRNS images were passed straight
    // to the row reader and produced garbage or overran the row buffer.
    if (bit_depth == 16)
        png_set_strip_16(*png_ptr);
    if (color_type == PNG_COLOR_TYPE_PALETTE)
        png_set_palette_to_rgb(*png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY && bit_depth < 8)
        png_set_expand_gray_1_2_4_to_8(*png_ptr);
    if (png_get_valid(*png_ptr, *info_ptr, PNG_INFO_tRNS))
        png_set_tRNS_to_alpha(*png_ptr);
    if (color_type == PNG_COLOR_TYPE_GRAY || color_type == PNG_COLOR_TYPE_GRAY_ALPHA)
        png_set_gray_to_rgb(*png_ptr);

#ifdef PNG_READ_INTERLACING_SUPPORTED
    (void)png_set_interlace_handling(*png_ptr);
#endif
    png_read_update_info(*png_ptr, *info_ptr);
    *channels = png_get_channels(*png_ptr, *info_ptr);
    if (*channels != 1 && *channels != 3 && *channels != 4) {
        result = -7;
        goto exit;
    }

    *fpp = fp;
    return result;

  exit:
    if (result < 0) {
        png_destroy_read_struct(png_ptr, info_ptr, NULL);
    }
    if (fp != NULL) {
        fclose(fp);
    }

    return result;
}

// "display" surfaces are transformed into the framebuffer's required
// pixel format (currently only RGBX is supported) at load time, so
// gr_blit() can be nothing more than a memcpy() for each row.  The
// next two functions are the only ones that know anything about the
// framebuffer pixel format; they need to be modified if the
// framebuffer format changes (but nothing else should).

// Allocate and return a GRSurface* sufficient for storing an image of
// the indicated size in the framebuffer pixel format.
static GGLSurface* init_display_surface(png_uint_32 width, png_uint_32 height) {
    GGLSurface* surface = malloc_surface(width * height * 4);
    if (surface == NULL) return NULL;

    surface->version = sizeof(GGLSurface);
    surface->width = width;
    surface->height = height;
    surface->stride = width;

    return surface;
}

// Copy 'input_row' to 'output_row', transforming it to the
// framebuffer pixel format.  The input format depends on the value of
// 'channels':
//
//   1 - input is 8-bit grayscale
//   3 - input is 24-bit RGB
//   4 - input is 32-bit RGBA/RGBX
//
// 'width' is the number of pixels in the row.
static void transform_rgb_to_draw(unsigned char* input_row,
                                  unsigned char* output_row,
                                  int channels, int width) {
    int x;
    unsigned char* ip = input_row;
    unsigned char* op = output_row;

    switch (channels) {
        case 1:
            // expand gray level to RGBX
            for (x = 0; x < width; ++x) {
                *op++ = *ip;
                *op++ = *ip;
                *op++ = *ip;
                *op++ = 0xff;
                ip++;
            }
            break;

        case 3:
            // expand RGBA to RGBX
            for (x = 0; x < width; ++x) {
                *op++ = *ip++;
                *op++ = *ip++;
                *op++ = *ip++;
                *op++ = 0xff;
            }
            break;

        case 4:
            // copy RGBA to RGBX
            memcpy(output_row, input_row, width*4);
            break;
    }
}

int res_create_surface_png(const char* name, gr_surface* pSurface) {
    GGLSurface* surface = NULL;
    int result = 0;
    png_structp png_ptr = NULL;
    png_infop info_ptr = NULL;
    png_uint_32 width = 0, height = 0;
    png_byte channels = 0;
    FILE* fp = NULL;
    unsigned char* row_buf = NULL;
    png_bytep* rows = NULL;
    png_size_t rowbytes;
    unsigned int y;

    *pSurface = NULL;

    result = open_png(name, &png_ptr, &info_ptr, &width, &height, &channels, &fp);
    if (result < 0) return result;

    // libpng reports errors via longjmp; the jump target must live until all
    // decoding is finished, not just inside open_png().
    if (setjmp(png_jmpbuf(png_ptr))) {
        result = -6;
        goto exit;
    }

    if (width == 0 || height == 0 || width > 16384 || height > 16384) {
        result = -10;
        goto exit;
    }

    surface = init_display_surface(width, height);
    if (surface == NULL) {
        result = -8;
        goto exit;
    }

    rowbytes = png_get_rowbytes(png_ptr, info_ptr);
    if (rowbytes < (png_size_t)width * channels) {
        result = -11;
        goto exit;
    }

    row_buf = reinterpret_cast<unsigned char*>(malloc(rowbytes * height));
    rows = reinterpret_cast<png_bytep*>(malloc(sizeof(png_bytep) * height));
    if (row_buf == NULL || rows == NULL) {
        result = -9;
        goto exit;
    }
    for (y = 0; y < height; ++y)
        rows[y] = row_buf + (png_size_t)y * rowbytes;

    png_read_image(png_ptr, rows);

    for (y = 0; y < height; ++y) {
        transform_rgb_to_draw(rows[y], surface->data + (size_t)y * width * 4, channels, width);
    }

    if (channels == 4)
        surface->format = GGL_PIXEL_FORMAT_RGBA_8888;
    else
        surface->format = GGL_PIXEL_FORMAT_RGBX_8888;

    *pSurface = (gr_surface) surface;
    surface = NULL;

  exit:
    free(rows);
    free(row_buf);
    if (fp != NULL)
        fclose(fp);
    png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    if (surface != NULL) free(surface);
    return result;
}

#ifdef TW_INCLUDE_JPEG
struct twrp_jpeg_error_mgr {
    struct jpeg_error_mgr pub;
    jmp_buf setjmp_buffer;
};

static void twrp_jpeg_error_exit(j_common_ptr cinfo) {
    struct twrp_jpeg_error_mgr* err = reinterpret_cast<struct twrp_jpeg_error_mgr*>(cinfo->err);
    longjmp(err->setjmp_buffer, 1);
}

int res_create_surface_jpg(const char* name, gr_surface* pSurface) {
    GGLSurface* surface = NULL;
    unsigned char* row_buf = NULL;
    int result = 0, y;
    struct jpeg_decompress_struct cinfo;
    struct twrp_jpeg_error_mgr jerr;
    unsigned char* pData;
    size_t width = 0, height = 0, stride = 0, pixelSize = 0;
    bool created = false;

    *pSurface = NULL;

    FILE* fp = fopen(name, "rb");
    if (fp == NULL) {
        char resPath[256];

        snprintf(resPath, sizeof(resPath)-1, TWRES "images/%s", name);
        resPath[sizeof(resPath)-1] = '\0';
        fp = fopen(resPath, "rb");
        if (fp == NULL)
            return -1;
    }

    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = twrp_jpeg_error_exit;
    if (setjmp(jerr.setjmp_buffer)) {
        result = -1;
        goto exit;
    }

    jpeg_create_decompress(&cinfo);
    created = true;
    jpeg_stdio_src(&cinfo, fp);

    if (jpeg_read_header(&cinfo, TRUE) != JPEG_HEADER_OK) {
        result = -2;
        goto exit;
    }

    // Always decode to 3-channel RGB even for grayscale/CMYK JPEGs.
    cinfo.out_color_space = JCS_RGB;
    jpeg_start_decompress(&cinfo);

    width = cinfo.output_width;
    height = cinfo.output_height;
    if (width == 0 || height == 0 || width > 16384 || height > 16384 ||
        cinfo.output_components != 3) {
        result = -3;
        goto exit;
    }

    if (width > (SIZE_MAX / 4) / height) {
        result = -4;
        goto exit;
    }

    stride = 4 * width;
    pixelSize = stride * height;

    surface = reinterpret_cast<GGLSurface*>(malloc(sizeof(GGLSurface) + pixelSize + SURFACE_DATA_ALIGNMENT));
    if (surface == NULL) {
        result = -8;
        goto exit;
    }
    pData = reinterpret_cast<unsigned char*>(surface + 1);
    memset(surface, 0, sizeof(GGLSurface));
    surface->version = sizeof(GGLSurface);
    surface->width = width;
    surface->height = height;
    surface->stride = width; /* pixels, not bytes */
    surface->data = pData;
    surface->format = GGL_PIXEL_FORMAT_RGBX_8888;

    row_buf = reinterpret_cast<unsigned char*>(malloc(width * 3));
    if (row_buf == NULL) {
        result = -9;
        goto exit;
    }

    while (cinfo.output_scanline < cinfo.output_height) {
        y = (int)cinfo.output_scanline;
        unsigned char* pRow = pData + y * stride;
        JSAMPROW row = row_buf;
        jpeg_read_scanlines(&cinfo, &row, 1);
        for (size_t x = 0; x < width; ++x) {
            unsigned char r = row_buf[x * 3];
            unsigned char g = row_buf[x * 3 + 1];
            unsigned char b = row_buf[x * 3 + 2];
#if defined(RECOVERY_ARGB) || defined(RECOVERY_BGRA) || defined(RECOVERY_ABGR)
            pRow[x * 4    ] = b;
            pRow[x * 4 + 1] = g;
            pRow[x * 4 + 2] = r;
#else
            pRow[x * 4    ] = r;
            pRow[x * 4 + 1] = g;
            pRow[x * 4 + 2] = b;
#endif
            pRow[x * 4 + 3] = 0xff;
        }
    }

    jpeg_finish_decompress(&cinfo);
    *pSurface = (gr_surface) surface;
    surface = NULL;

exit:
    free(row_buf);
    if (created)
        jpeg_destroy_decompress(&cinfo);
    if (surface != NULL)
        free(surface);
    if (fp != NULL)
        fclose(fp);
    return result;
}
#endif

int res_create_surface(const char* name, gr_surface* pSurface) {
    int ret;
    if (!name)      return -1;

#ifdef TW_INCLUDE_JPEG
    if (strlen(name) > 4 && strcmp(name + strlen(name) - 4, ".jpg") == 0)
        return res_create_surface_jpg(name,pSurface);
#endif

    ret = res_create_surface_png(name, pSurface);
#ifdef TW_INCLUDE_JPEG
    if (ret < 0)
        ret = res_create_surface_jpg(name,pSurface);
#endif

    return ret;
}

void res_free_surface(gr_surface surface) {
    GGLSurface* pSurface = (GGLSurface*) surface;
    if (pSurface) {
        free(pSurface);
    }
}

// Scale image function
int res_scale_surface(gr_surface source, gr_surface* destination, float scale_w, float scale_h) {
    GGLContext *gl = NULL;
    GGLSurface* sc_mem_surface = NULL;
    *destination = NULL;
    GGLSurface *surface = (GGLSurface*)source;
    int w = gr_get_width(source), h = gr_get_height(source);
    int sx = 0, sy = 0, dx = 0, dy = 0;
    float dw = (float)w * scale_w;
    float dh = (float)h * scale_h;

    // Create a new surface that is the appropriate size
    sc_mem_surface = init_display_surface((int)dw, (int)dh);
    if (!sc_mem_surface) {
        printf("gr_scale_surface failed to init_display_surface\n");
        return -1;
    }
    sc_mem_surface->format = surface->format;

    // Initialize the context
    gglInit(&gl);
    gl->colorBuffer(gl, sc_mem_surface);
    gl->activeTexture(gl, 0);

    // Enable or disable blending based on source surface format
    if (surface->format == GGL_PIXEL_FORMAT_RGBX_8888) {
        gl->disable(gl, GGL_BLEND);
    } else {
        gl->enable(gl, GGL_BLEND);
        gl->blendFunc(gl, GGL_ONE, GGL_ZERO);
    }

    // Bind our source surface to the context
    gl->bindTexture(gl, surface);

    // Deal with the scaling
    gl->texParameteri(gl, GGL_TEXTURE_2D, GGL_TEXTURE_MIN_FILTER, GGL_LINEAR);
    gl->texParameteri(gl, GGL_TEXTURE_2D, GGL_TEXTURE_MAG_FILTER, GGL_LINEAR);
    gl->texParameteri(gl, GGL_TEXTURE_2D, GGL_TEXTURE_WRAP_S, GGL_CLAMP);
    gl->texParameteri(gl, GGL_TEXTURE_2D, GGL_TEXTURE_WRAP_T, GGL_CLAMP);
    gl->texEnvi(gl, GGL_TEXTURE_ENV, GGL_TEXTURE_ENV_MODE, GGL_REPLACE);
    gl->texGeni(gl, GGL_S, GGL_TEXTURE_GEN_MODE, GGL_AUTOMATIC);
    gl->texGeni(gl, GGL_T, GGL_TEXTURE_GEN_MODE, GGL_AUTOMATIC);
    gl->enable(gl, GGL_TEXTURE_2D);

    int32_t grad[8];
    memset(grad, 0, sizeof(grad));
    // s, dsdx, dsdy, scale, t, dtdx, dtdy, tscale   <- this is wrong!
    // This api uses block floating-point for S and T texture coordinates.
    // All values are given in 16.16, scaled by 'scale'. In other words,
    // set scale to 0, for 16.16 values.

    // s, dsdx, dsdy, t, dtdx, dtdy, sscale, tscale
    float dsdx = (float)w / dw;
    float dtdy = (float)h / dh;
    grad[0] = ((float)sx - (dsdx * dx)) * 65536;
    grad[1] = dsdx * 65536;
    grad[3] = ((float)sy - (dtdy * dy)) * 65536;
    grad[5] = dtdy * 65536;
//    printf("blit: w=%d h=%d dx=%d dy=%d dw=%f dh=%f dsdx=%f dtdy=%f s0=%x dsdx=%x t0=%x dtdy=%x\n",
//                    w,   h,    dx,   dy,   dw,   dh,   dsdx,   dtdy, grad[0], grad[1], grad[3], grad[5]);
    gl->texCoordGradScale8xv(gl, 0 /*tmu*/, grad);

    // draw / scale the source surface to our target context
    gl->recti(gl, dx, dy, dx + dw, dy + dh);
    gglUninit(gl);
    gl = NULL;
    // put the scaled surface in our destination
    *destination = (gr_surface*) sc_mem_surface;
    // free memory used in the source
    res_free_surface(source);
    source = NULL;
    return 0;
}

int res_get_pixel_format(void) {
#if defined(RECOVERY_ABGR)
    return GGL_PIXEL_FORMAT_RGBA_8888;
#elif defined(RECOVERY_BGRA)
    return GGL_PIXEL_FORMAT_RGBA_8888;
#elif defined(RECOVERY_RGBA)
    return GGL_PIXEL_FORMAT_BGRA_8888;
#elif defined(RECOVERY_RGBX)
    return GGL_PIXEL_FORMAT_RGBA_8888;
#endif
    return GGL_PIXEL_FORMAT_BGRA_8888;
}
