// SPDX-License-Identifier: GPL-3.0-or-later
#include "png.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// PNG stores numbers with the largest part first.
static void put_u32(uint8_t *out, uint32_t value)
{
    out[0] = (uint8_t)(value >> 24);
    out[1] = (uint8_t)(value >> 16);
    out[2] = (uint8_t)(value >> 8);
    out[3] = (uint8_t)value;
}

// The checksum formula is fixed by the PNG standard.
static uint32_t crc32(const uint8_t *data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < size; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320u : crc >> 1;
        }
    }
    return ~crc;
}

// Fills in the length, name and checksum around data already placed at chunk + 8.
static bool write_chunk(FILE *file, const char *name, uint8_t *chunk, size_t size)
{
    put_u32(chunk, (uint32_t)size);
    memcpy(chunk + 4, name, 4);
    put_u32(chunk + 8 + size, crc32(chunk + 4, size + 4));
    return fwrite(chunk, 1, size + 12, file) == size + 12;
}

static bool write_pixels(FILE *file, const Image *image)
{
    const size_t row_size = 1 + (size_t)image->width * sizeof(Color);
    const size_t size = 2 + (size_t)image->height * (5 + row_size) + 4;
    uint8_t *chunk = calloc(size + 12, 1);
    if (chunk == NULL) {
        return false;
    }

    uint8_t *out = chunk + 8;
    *out++ = 0x78;
    *out++ = 0x01;
    uint32_t sum_a = 1, sum_b = 0;
    for (int y = 0; y < image->height; y++) {
        // Each row is one uncompressed block: last-block flag, size, inverted size.
        *out++ = y == image->height - 1;
        *out++ = (uint8_t)row_size;
        *out++ = (uint8_t)(row_size >> 8);
        *out++ = (uint8_t)~row_size;
        *out++ = (uint8_t)(~row_size >> 8);

        // The row's first byte stays 0, which means its pixels are stored as they are.
        memcpy(out + 1, image->pixels + (size_t)y * image->width, row_size - 1);
        for (size_t i = 0; i < row_size; i++) {
            sum_a = (sum_a + out[i]) % 65521;
            sum_b = (sum_b + sum_a) % 65521;
        }
        out += row_size;
    }
    put_u32(out, sum_b << 16 | sum_a);

    const bool written = write_chunk(file, "IDAT", chunk, size);
    free(chunk);
    return written;
}

bool png_save(const Image *image, const char *path)
{
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }

    // 8 bits per channel, colour type 6 (red, green, blue, alpha).
    uint8_t header[13 + 12] = {[16] = 8, [17] = 6};
    put_u32(header + 8, (uint32_t)image->width);
    put_u32(header + 12, (uint32_t)image->height);
    uint8_t end[12];

    bool ok = fwrite("\x89PNG\r\n\x1a\n", 1, 8, file) == 8;
    ok = ok && write_chunk(file, "IHDR", header, 13);
    ok = ok && write_pixels(file, image);
    ok = ok && write_chunk(file, "IEND", end, 0);
    return fclose(file) == 0 && ok;
}
