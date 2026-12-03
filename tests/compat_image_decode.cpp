// Tests for monolith/src/Common/linux/image_decode.{h,cpp}.
// Build: clang++ -std=c++20 -Imonolith/src/Common/linux tests/compat_image_decode.cpp
//        monolith/src/Common/linux/image_decode.cpp -ljpeg -lz
// Usage: compat_image_decode [image files...]   (the files are only read; prints "w h fnv1a path" each, for a
//        comparison with another decoder, and fails on files it cannot decode)
#include "image_decode.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <jpeglib.h>
#include <zlib.h>

using namespace xr_image;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

static void be32(std::vector<uint8_t> &v, uint32_t x)
{
    for (int s = 24; s >= 0; s -= 8) v.push_back(uint8_t(x >> s));
}
static void chunk(std::vector<uint8_t> &png, const char *tag, const std::vector<uint8_t> &data)
{
    be32(png, uint32_t(data.size()));
    std::vector<uint8_t> body(tag, tag + 4);
    body.insert(body.end(), data.begin(), data.end());
    png.insert(png.end(), body.begin(), body.end());
    be32(png, uint32_t(crc32(0, body.data(), uInt(body.size()))));
}
// A PNG from raw (unfiltered) rows, each row filtered with filter (y % 5): all five filter types.
static std::vector<uint8_t> make_png(uint32_t w, uint32_t h, uint8_t depth, uint8_t type, const std::vector<uint8_t> &rows,
                                     size_t stride, size_t bpp, const std::vector<uint8_t> &plte = {}, const std::vector<uint8_t> &trns = {})
{
    std::vector<uint8_t> filtered, prior(stride, 0);
    for (uint32_t y = 0; y < h; ++y)
    {
        const uint8_t f = uint8_t(y % 5);
        const uint8_t *cur = rows.data() + y * stride;
        filtered.push_back(f);
        for (size_t i = 0; i < stride; ++i)
        {
            const int a = i >= bpp ? cur[i - bpp] : 0, b = prior[i], c = i >= bpp ? prior[i - bpp] : 0;
            int pred = 0;
            if (f == 1) pred = a;
            if (f == 2) pred = b;
            if (f == 3) pred = (a + b) / 2;
            if (f == 4) { const int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c); pred = pa <= pb && pa <= pc ? a : pb <= pc ? b : c; }
            filtered.push_back(uint8_t(cur[i] - pred));
        }
        prior.assign(cur, cur + stride);
    }
    uLongf len = compressBound(uLong(filtered.size()));
    std::vector<uint8_t> z(len);
    compress(z.data(), &len, filtered.data(), uLong(filtered.size()));
    z.resize(len);
    std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'}, ihdr;
    be32(ihdr, w); be32(ihdr, h);
    ihdr.insert(ihdr.end(), {depth, type, 0, 0, 0});
    chunk(png, "IHDR", ihdr);
    if (!plte.empty()) chunk(png, "PLTE", plte);
    if (!trns.empty()) chunk(png, "tRNS", trns);
    chunk(png, "IDAT", z);
    chunk(png, "IEND", {});
    return png;
}

static bool decode(const std::vector<uint8_t> &file, uint32_t &w, uint32_t &h, std::vector<uint8_t> &rgba)
{
    std::string err;
    const bool ok = decode_rgba8(file.data(), file.size(), w, h, rgba, err);
    if (!ok) printf("  decode error: %s\n", err.c_str());
    return ok;
}

static void png_tests()
{
    const uint32_t w = 7, h = 6;
    // RGBA8
    std::vector<uint8_t> rows(w * h * 4);
    for (size_t i = 0; i < rows.size(); ++i) rows[i] = uint8_t(i * 37 + 11);
    auto png = make_png(w, h, 8, 6, rows, w * 4, 4);
    CHECK(detect(png.data(), png.size()) == FileKind::Png);
    uint32_t dw, dh; std::vector<uint8_t> out;
    CHECK(decode(png, dw, dh, out) && dw == w && dh == h && out == rows);
    // RGB8 -> opaque
    std::vector<uint8_t> rgb(w * h * 3);
    for (size_t i = 0; i < rgb.size(); ++i) rgb[i] = uint8_t(i * 13);
    png = make_png(w, h, 8, 2, rgb, w * 3, 3);
    CHECK(decode(png, dw, dh, out));
    bool same = true;
    for (size_t p = 0; p < w * h; ++p)
        same &= out[p * 4] == rgb[p * 3] && out[p * 4 + 1] == rgb[p * 3 + 1] && out[p * 4 + 2] == rgb[p * 3 + 2] && out[p * 4 + 3] == 255;
    CHECK(same);
    // grey + alpha, 16-bit RGBA (high bytes), 4-bit palette with tRNS, 1-bit grey
    std::vector<uint8_t> ga(w * h * 2);
    for (size_t i = 0; i < ga.size(); ++i) ga[i] = uint8_t(i * 7);
    png = make_png(w, h, 8, 4, ga, w * 2, 2);
    CHECK(decode(png, dw, dh, out) && out[4] == ga[2] && out[5] == ga[2] && out[7] == ga[3]);
    std::vector<uint8_t> r16(w * h * 8);
    for (size_t i = 0; i < r16.size(); ++i) r16[i] = uint8_t(i * 5 + 1);
    png = make_png(w, h, 16, 6, r16, w * 8, 8);
    CHECK(decode(png, dw, dh, out) && out[0] == r16[0] && out[1] == r16[2] && out[3] == r16[6]);
    const size_t stride4 = (w * 4 + 7) / 8;
    std::vector<uint8_t> idx(stride4 * h, 0x21); // indices 2 and 1
    std::vector<uint8_t> plte = {0, 0, 0, 10, 20, 30, 40, 50, 60}, trns = {255, 128};
    png = make_png(w, h, 4, 3, idx, stride4, 1, plte, trns);
    CHECK(decode(png, dw, dh, out) && out[0] == 40 && out[3] == 255 && out[4] == 10 && out[7] == 128);
    std::vector<uint8_t> bits((w + 7) / 8 * h, 0x80); // first pixel of each row white
    png = make_png(w, h, 1, 0, bits, (w + 7) / 8, 1);
    CHECK(decode(png, dw, dh, out) && out[0] == 255 && out[4] == 0);
    // a truncated file fails
    auto cut = make_png(w, h, 8, 6, rows, w * 4, 4);
    cut.resize(cut.size() - 20);
    CHECK(!decode(cut, dw, dh, out));
}

static void bmp_tests()
{
    const uint32_t w = 3, h = 2;
    auto header = [&](uint16_t bpp, int32_t height, size_t pixel_bytes, uint32_t extra)
    {
        std::vector<uint8_t> b(54 + extra, 0);
        b[0] = 'B'; b[1] = 'M';
        const uint32_t off = 54 + extra, total = uint32_t(off + pixel_bytes);
        memcpy(&b[2], &total, 4); memcpy(&b[10], &off, 4);
        const uint32_t hs = 40; memcpy(&b[14], &hs, 4);
        const int32_t sw = int32_t(w); memcpy(&b[18], &sw, 4); memcpy(&b[22], &height, 4);
        const uint16_t planes = 1; memcpy(&b[26], &planes, 2); memcpy(&b[28], &bpp, 2);
        return b;
    };
    // 24-bit bottom-up: rows padded to 12 bytes
    auto bmp = header(24, int32_t(h), 24, 0);
    const uint8_t bottom[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 0, 0, 0}, top[12] = {11, 12, 13, 14, 15, 16, 17, 18, 19, 0, 0, 0};
    bmp.insert(bmp.end(), bottom, bottom + 12);
    bmp.insert(bmp.end(), top, top + 12);
    CHECK(detect(bmp.data(), bmp.size()) == FileKind::Bmp);
    uint32_t dw, dh; std::vector<uint8_t> out;
    CHECK(decode(bmp, dw, dh, out) && dw == w && dh == h);
    CHECK(out[0] == 13 && out[1] == 12 && out[2] == 11 && out[3] == 255); // top row first, BGR -> RGB
    CHECK(out[w * 4] == 3 && out[w * 4 + 2] == 1);
    // 32-bit top-down BI_RGB: alpha forced opaque as WIC does
    bmp = header(32, -int32_t(h), w * h * 4, 0);
    for (uint32_t i = 0; i < w * h; ++i) bmp.insert(bmp.end(), {uint8_t(i), uint8_t(i + 1), uint8_t(i + 2), 7});
    CHECK(decode(bmp, dw, dh, out) && out[0] == 2 && out[2] == 0 && out[3] == 255);
    // 8-bit palettized
    bmp = header(8, int32_t(h), 8, 1024);
    for (int i = 0; i < 256; ++i) { bmp[54 + i * 4] = uint8_t(i); bmp[54 + i * 4 + 1] = 0; bmp[54 + i * 4 + 2] = uint8_t(255 - i); }
    const uint8_t rows8[8] = {5, 6, 7, 0, 9, 10, 11, 0};
    bmp.insert(bmp.end(), rows8, rows8 + 8);
    CHECK(decode(bmp, dw, dh, out) && out[0] == 255 - 9 && out[2] == 9);
}

static void jpeg_tests()
{
    const uint32_t w = 16, h = 8;
    std::vector<uint8_t> rgb(w * h * 3, 0);
    for (uint32_t i = 0; i < w * h; ++i) { rgb[i * 3] = 200; rgb[i * 3 + 1] = 100; rgb[i * 3 + 2] = 50; }
    jpeg_compress_struct c{};
    jpeg_error_mgr e{};
    c.err = jpeg_std_error(&e);
    jpeg_create_compress(&c);
    unsigned char *mem = nullptr;
    unsigned long size = 0;
    jpeg_mem_dest(&c, &mem, &size);
    c.image_width = w; c.image_height = h; c.input_components = 3; c.in_color_space = JCS_RGB;
    jpeg_set_defaults(&c);
    jpeg_set_quality(&c, 95, TRUE);
    jpeg_start_compress(&c, TRUE);
    while (c.next_scanline < h) { JSAMPROW r = rgb.data() + c.next_scanline * w * 3; jpeg_write_scanlines(&c, &r, 1); }
    jpeg_finish_compress(&c);
    std::vector<uint8_t> file(mem, mem + size);
    free(mem);
    jpeg_destroy_compress(&c);
    CHECK(detect(file.data(), file.size()) == FileKind::Jpeg);
    uint32_t dw, dh; std::vector<uint8_t> out;
    CHECK(decode(file, dw, dh, out) && dw == w && dh == h);
    CHECK(abs(out[0] - 200) <= 3 && abs(out[1] - 100) <= 3 && abs(out[2] - 50) <= 3 && out[3] == 255);
    // a truncated JPEG either decodes with libjpeg's grey tail or fails cleanly; it must not crash
    file.resize(file.size() / 2);
    std::string err;
    decode_rgba8(file.data(), file.size(), dw, dh, out, err);
}

static void detect_tests()
{
    const char dds[] = "DDS ....";
    CHECK(detect(dds, sizeof(dds)) == FileKind::Unknown);
    const uint8_t junk[64] = {1, 2, 3};
    CHECK(detect(junk, sizeof(junk)) == FileKind::Unknown);
    uint32_t w, h; std::vector<uint8_t> out; std::string err;
    CHECK(!decode_rgba8(junk, sizeof(junk), w, h, out, err));
}

int main(int argc, char **argv)
{
    png_tests();
    bmp_tests();
    jpeg_tests();
    detect_tests();
    for (int i = 1; i < argc; ++i)
    {
        std::ifstream f(argv[i], std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(f)), {});
        uint32_t w = 0, h = 0; std::vector<uint8_t> out; std::string err;
        if (!decode_rgba8(data.data(), data.size(), w, h, out, err)) { printf("FAIL %s: %s\n", argv[i], err.c_str()); ++failures; continue; }
        uint64_t hash = 1469598103934665603ull;
        for (uint8_t b : out) hash = (hash ^ b) * 1099511628211ull;
        printf("%u %u %016llx %s\n", w, h, (unsigned long long)hash, argv[i]);
    }
    printf(failures ? "%d failure(s)\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
