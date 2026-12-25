#include "pngenc.h"
#include "pngenc_port.h"
#include <stdbool.h>
#include <string.h>

#define ZLIB_BLOCK_MAX (65535U)

static const uint8_t png_signature[8] = {0x89U, 0x50U, 0x4EU, 0x47U, 0x0DU, 0x0AU, 0x1AU, 0x0AU};
static const uint8_t zlib_header[2] = {0x78U, 0x01U};
static const char ztxt_separator = '\0';
static const uint8_t ztxt_method = 0U;
static const uint8_t idat_filter = 0U;

static uint32_t adler32_update(uint32_t adler, const uint8_t *data, size_t len)
{
    uint32_t a;
    uint32_t b;
 
    a = adler & 0xFFFFU;
    b = adler >> 16;
 
    while (len-- > 0U) {
        a += *data++;
        if (a >= 65521U) {
            a -= 65521U;
        }
        b += a;
        if (b >= 65521U) {
            b -= 65521U;
        }
    }
 
    return (b << 16) | a;
}

static void put_be32(uint8_t *dst, const uint8_t *src)
{
    dst[0] = src[3];
    dst[1] = src[2];
    dst[2] = src[1];
    dst[3] = src[0];
}

static pngenc_status_t io_write(const pngenc_t *pngenc, const uint8_t *data, size_t len)
{
    return pngenc->io->write(pngenc->io->write_ctx, data, len);
}

static pngenc_status_t write_signature(const pngenc_t *pngenc)
{
    pngenc_status_t ret;

    ret = io_write(pngenc, png_signature, sizeof(png_signature));
    if (ret != PNGENC_OK) {
        return ret;
    }

    return PNGENC_OK;
}

static pngenc_status_t write_chunk(const pngenc_t *pngenc, const char *type, const uint8_t *data, size_t len)
{
    pngenc_status_t ret;
    uint8_t chunk_len[4];
    uint8_t chunk_crc[4];
    uint32_t crc;

    put_be32(chunk_len, (const uint8_t *)&len);
    ret = io_write(pngenc, chunk_len, sizeof(chunk_len));
    if (ret != PNGENC_OK) {
        return ret;
    }

    ret = io_write(pngenc, (const uint8_t *)type, 4U);
    if (ret != PNGENC_OK) {
        return ret;
    }
    crc = pngenc_port_crc32_update(0xFFFFFFFFU, type, 4U);

    if (len > 0U) {
        ret = io_write(pngenc, data, len);
        if (ret != PNGENC_OK) {
            return ret;
        }
        crc = pngenc_port_crc32_update(crc, data, len);
    }

    crc ^= 0xFFFFFFFFU;

    put_be32(chunk_crc, (const uint8_t *)&crc);
    ret = io_write(pngenc, chunk_crc, sizeof(chunk_crc));
    if (ret != PNGENC_OK) {
        return ret;
    }

    return PNGENC_OK;
}

static pngenc_status_t write_ihdr(const pngenc_t *pngenc, uint32_t width, uint32_t height)
{
    pngenc_status_t ret;
    struct {
        uint8_t width[4];
        uint8_t height[4];
        uint8_t bit_depth;
        uint8_t colour_type;
        uint8_t compression_method;
        uint8_t filter_method;
        uint8_t interlace_method;
    } ihdr;

    put_be32(ihdr.width, (const uint8_t *)&width);
    put_be32(ihdr.height, (const uint8_t *)&height);
    ihdr.bit_depth = 8U;
    ihdr.colour_type = 2U;
    ihdr.compression_method = 0U;
    ihdr.filter_method = 0U;
    ihdr.interlace_method = 0U;
    ret = write_chunk(pngenc, "IHDR", (const uint8_t *)&ihdr, sizeof(ihdr));
    if (ret != PNGENC_OK) {
        return ret;
    }

    return PNGENC_OK;
}

static pngenc_status_t write_ztxt(const pngenc_t *pngenc, const char *keyword, const uint8_t *data, size_t data_len)
{
    pngenc_status_t ret;
    size_t keyword_len;
    size_t block_count;
    size_t zlib_len;
    size_t len;
    const char *type;
    uint32_t crc;
    size_t src_pos = 0U;
    size_t block_len;
    uint32_t adler;
    uint8_t chunk_len[4];
    uint8_t block_header[5];
    uint8_t zlib_adler[4];
    uint8_t chunk_crc[4];
 
    keyword_len = strlen(keyword);
    block_count = (data_len + ZLIB_BLOCK_MAX - 1U) / ZLIB_BLOCK_MAX;
    if (block_count == 0U) {
        block_count = 1U;
    }
    zlib_len = 2U + (5U * block_count) + data_len + 4U;
    len = keyword_len + 1U + 1U + zlib_len;
    type = "zTXt";
 
    put_be32(chunk_len, (const uint8_t *)&len);
    ret = io_write(pngenc, chunk_len, sizeof(chunk_len));
    if (ret != PNGENC_OK) {
        return ret;
    }

    ret = io_write(pngenc, (const uint8_t *)type, 4U);
    if (ret != PNGENC_OK) {
        return ret;
    }
    crc = pngenc_port_crc32_update(0xFFFFFFFFU, (const uint8_t *)type, 4U);

    ret = io_write(pngenc, (const uint8_t *)keyword, keyword_len);
    if (ret != PNGENC_OK) {
        return ret;
    }
    crc = pngenc_port_crc32_update(crc, (const uint8_t *)keyword, keyword_len);

    ret = io_write(pngenc, (const uint8_t *)&ztxt_separator, sizeof(ztxt_separator));
    if (ret != PNGENC_OK) {
        return ret;
    }
    crc = pngenc_port_crc32_update(crc, (const uint8_t *)&ztxt_separator, sizeof(ztxt_separator));

    ret = io_write(pngenc, &ztxt_method, sizeof(ztxt_method));
    if (ret != PNGENC_OK) {
        return ret;
    }
    crc = pngenc_port_crc32_update(crc, &ztxt_method, sizeof(ztxt_method));

    ret = io_write(pngenc, zlib_header, sizeof(zlib_header));
    if (ret != PNGENC_OK) {
        return ret;
    }
    crc = pngenc_port_crc32_update(crc, zlib_header, sizeof(zlib_header));

    do {
        block_len = data_len - src_pos;
        if (block_len > ZLIB_BLOCK_MAX) {
            block_len = ZLIB_BLOCK_MAX;
        }

        block_header[0] = ((src_pos + block_len) == data_len) ? 0x01U : 0x00U;
        block_header[1] = (uint8_t)block_len;
        block_header[2] = (uint8_t)(block_len >> 8);
        block_header[3] = (uint8_t)(~block_len);
        block_header[4] = (uint8_t)((~block_len) >> 8);
        ret = io_write(pngenc, block_header, sizeof(block_header));
        if (ret != PNGENC_OK) {
            return ret;
        }
        crc = pngenc_port_crc32_update(crc, block_header, sizeof(block_header));

        if (block_len > 0U) {
            ret = io_write(pngenc, &data[src_pos], block_len);
            if (ret != PNGENC_OK) {
                return ret;
            }
            crc = pngenc_port_crc32_update(crc, &data[src_pos], block_len);
        }

        src_pos += block_len;
    } while (src_pos < data_len);

    adler = adler32_update(1U, data, data_len);
    put_be32(zlib_adler, (const uint8_t *)&adler);
    ret = io_write(pngenc, zlib_adler, sizeof(zlib_adler));
    if (ret != PNGENC_OK) {
        return ret;
    }
    crc = pngenc_port_crc32_update(crc, zlib_adler, sizeof(zlib_adler));

    crc ^= 0xFFFFFFFFU;
    put_be32(chunk_crc, (const uint8_t *)&crc);
    ret = io_write(pngenc, chunk_crc, sizeof(chunk_crc));
    if (ret != PNGENC_OK) {
        return ret;
    }

    return PNGENC_OK;
}

static pngenc_status_t write_idat_begin(pngenc_t *pngenc, size_t len)
{
    pngenc_status_t ret;
    const char *type;
    uint8_t chunk_len[4];

    type = "IDAT";

    put_be32(chunk_len, (const uint8_t *)&len);
    ret = io_write(pngenc, chunk_len, sizeof(chunk_len));
    if (ret != PNGENC_OK) {
        return ret;
    }

    ret = io_write(pngenc, (const uint8_t *)type, 4U);
    if (ret != PNGENC_OK) {
        return ret;
    }
    pngenc->idat.crc = pngenc_port_crc32_update(0xFFFFFFFFU, type, 4U);

    ret = io_write(pngenc, zlib_header, sizeof(zlib_header));
    if (ret != PNGENC_OK) {
        return ret;
    }
    pngenc->idat.crc = pngenc_port_crc32_update(pngenc->idat.crc, zlib_header, sizeof(zlib_header));

    pngenc->idat.adler = 1U;
    pngenc->idat.block_data_used = 0U;

    return PNGENC_OK;
}

static pngenc_status_t idat_block_flush(pngenc_t *pngenc, bool final)
{
    pngenc_status_t ret;

    pngenc->idat.block.header = (final == false) ? 0x00U : 0x01U;
    pngenc->idat.block.len_lo = (uint8_t)(pngenc->idat.block_data_used & 0xFFU);
    pngenc->idat.block.len_hi = (uint8_t)((pngenc->idat.block_data_used >> 8) & 0xFFU);
    pngenc->idat.block.nlen_lo = (uint8_t)(~pngenc->idat.block_data_used & 0xFFU);
    pngenc->idat.block.nlen_hi = (uint8_t)((~pngenc->idat.block_data_used >> 8) & 0xFFU);

    ret = io_write(pngenc, (const uint8_t *)&pngenc->idat.block, 5U + pngenc->idat.block_data_used);
    if (ret != PNGENC_OK) {
        return ret;
    }
    pngenc->idat.crc = pngenc_port_crc32_update(pngenc->idat.crc, (const uint8_t *)&pngenc->idat.block, 5U + pngenc->idat.block_data_used);

    pngenc->idat.adler = adler32_update(pngenc->idat.adler, pngenc->idat.block.data, pngenc->idat.block_data_used);
    pngenc->idat.block_data_used = 0U;

    return PNGENC_OK;
}

static pngenc_status_t idat_block_put_data(pngenc_t *pngenc, const uint8_t *data, size_t len)
{
    pngenc_status_t ret;
    size_t space;
    size_t chunk;

    while (len > 0U) {
        space = PNGENC_IDAT_BLOCK_SIZE - 5U - pngenc->idat.block_data_used;
        if (space == 0U) {
            ret = idat_block_flush(pngenc, false);
            if (ret != PNGENC_OK) {
                return ret;
            }

            space = PNGENC_IDAT_BLOCK_SIZE - 5U;
        }

        chunk = (len < space) ? len : space;
        (void)memcpy(&pngenc->idat.block.data[pngenc->idat.block_data_used], data, chunk);
        pngenc->idat.block_data_used += chunk;

        data += chunk;
        len -= chunk;
    }

    return PNGENC_OK;
}

static pngenc_status_t write_idat_scanlines_rgb565(pngenc_t *pngenc, const uint8_t *data, uint32_t width, uint32_t height)
{
    pngenc_status_t ret;
    uint32_t y;
    uint32_t x;
    uint8_t pixel[3];
    uint16_t value;
    uint32_t r;
    uint32_t g;
    uint32_t b;
 
    for (y = 0U; y < height; y++) {
        ret = idat_block_put_data(pngenc, &idat_filter, 1U);
        if (ret != PNGENC_OK) {
            return ret;
        }
 
        for (x = 0U; x < width; x++) {
            value = (uint16_t)((uint16_t)data[0] | ((uint16_t)data[1] << 8));
            r = ((uint32_t)value >> 11) & 0x1FU;
            g = ((uint32_t)value >> 5) & 0x3FU;
            b = (uint32_t)value & 0x1FU;
 
            pixel[0] = (uint8_t)((r << 3) | (r >> 2));
            pixel[1] = (uint8_t)((g << 2) | (g >> 4));
            pixel[2] = (uint8_t)((b << 3) | (b >> 2));
 
            ret = idat_block_put_data(pngenc, pixel, 3U);
            if (ret != PNGENC_OK) {
                return ret;
            }
 
            data += 2U;
        }
    }
 
    return PNGENC_OK;
}

static pngenc_status_t write_idat_end(pngenc_t *pngenc)
{
    pngenc_status_t ret;
    uint8_t idat_adler[4];
    uint8_t idat_crc[4];

    ret = idat_block_flush(pngenc, true);
    if (ret != PNGENC_OK) {
        return ret;
    }

    put_be32(idat_adler, (const uint8_t *)&pngenc->idat.adler);
    ret = io_write(pngenc, idat_adler, sizeof(idat_adler));
    if (ret != PNGENC_OK) {
        return ret;
    }
    pngenc->idat.crc = pngenc_port_crc32_update(pngenc->idat.crc, idat_adler, sizeof(idat_adler));

    pngenc->idat.crc ^= 0xFFFFFFFFU;
    put_be32(idat_crc, (const uint8_t *)&pngenc->idat.crc);
    ret = io_write(pngenc, idat_crc, sizeof(idat_crc));
    if (ret != PNGENC_OK) {
        return ret;
    }

    return PNGENC_OK;
}

static pngenc_status_t write_iend(pngenc_t *pngenc)
{
    pngenc_status_t ret;

    ret = write_chunk(pngenc, "IEND", NULL, 0U);
    if (ret != PNGENC_OK) {
        return ret;
    }

    return PNGENC_OK;
}

pngenc_status_t pngenc_init(pngenc_t *pngenc, const pngenc_io_t *io)
{
    if ((pngenc == NULL) ||
        (io == NULL) ||
        (io->write == NULL)) {
        return PNGENC_ERROR;
    }

    pngenc->io = io;

    return PNGENC_OK;
}

pngenc_status_t pngenc_encode(pngenc_t *pngenc, const pngenc_image_t *image, const pngenc_text_t *text)
{
    pngenc_status_t ret;
    size_t raw_len;
    size_t block_count;
    size_t idat_len;
    
    if ((pngenc == NULL) ||
        (image == NULL) ||
        (image->width == 0U) ||
        (image->height == 0U) ||
        ((text != NULL) &&
         ((text->keyword == NULL) ||
          ((text->data == NULL) &&
           (text->data_len != 0U))))) {
        return PNGENC_ERROR;
    }

    ret = write_signature(pngenc);
    if (ret != PNGENC_OK) {
        return ret;
    }

    ret = write_ihdr(pngenc, image->width, image->height);
    if (ret != PNGENC_OK) {
        return ret;
    }

    if (text != NULL) {
        ret = write_ztxt(pngenc, text->keyword, text->data, text->data_len);
        if (ret != PNGENC_OK) {
            return ret;
        }
    }

    raw_len = (size_t)image->height * (1U + (3U * (size_t)image->width));
    block_count = (raw_len + (PNGENC_IDAT_BLOCK_SIZE - 5U) - 1U) / (PNGENC_IDAT_BLOCK_SIZE - 5U);
    idat_len = 2U + raw_len + (5U * block_count) + 4U;

    ret = write_idat_begin(pngenc, idat_len);
    if (ret != PNGENC_OK) {
        return ret;
    }

    switch (image->pixel_format) {
        case PNGENC_PIXEL_FORMAT_RGB565:
            ret = write_idat_scanlines_rgb565(pngenc, image->data, image->width, image->height);
            break;

        default:
            ret = PNGENC_ERROR;
            break;
    }
    if (ret != PNGENC_OK) {
        return ret;
    }
 
    ret = write_idat_end(pngenc);
    if (ret != PNGENC_OK) {
        return ret;
    }

    ret = write_iend(pngenc);
    if (ret != PNGENC_OK) {
        return ret;
    }

    return PNGENC_OK;
}
