// Runtime image of an STexture for the software renderer: palettised MIP
// levels plus a 32-bit palette whose alpha is 0 for the transparent index.
#pragma once
#include <stdint.h>
#include <string.h>
#include <vector>

struct TexData {
    static const int kMaxMips = 10;
    int mips = 0;
    int w[kMaxMips] = {0};
    int h[kMaxMips] = {0};
    std::vector<uint8_t> idx[kMaxMips];
    std::vector<uint32_t> px[kMaxMips];  // ARGB texels used by the renderer
    uint32_t pal[256];
    int trans = -1;
    std::vector<uint8_t> solid;      // per texel of MIP 0: 1 = opaque
    std::vector<uint32_t> direct;    // 32-bit image for render-target textures (scope view)
    bool useDirect = false;
    uint32_t average = 0xFF808080u;  // mean opaque colour, for distant fill

    void dropTop()
    {
        if (mips <= 1) return;
        for (int m = 0; m + 1 < mips; m++) {
            w[m] = w[m + 1];
            h[m] = h[m + 1];
            idx[m].swap(idx[m + 1]);
            px[m].swap(px[m + 1]);
        }
        mips--;
        idx[mips].clear();
        px[mips].clear();
    }

    // Expands the palettised levels to ARGB.
    void buildARGB()
    {
        for (int m = 0; m < mips; m++) {
            if (idx[m].empty()) continue;
            px[m].resize(idx[m].size());
            for (size_t i = 0; i < idx[m].size(); i++) px[m][i] = pal[idx[m][i]];
        }
    }

    // Box-filters level 0 down to `count` levels (colour is averaged over
    // the opaque texels only, so transparent edges do not darken).
    void generateMips(int count)
    {
        if (count > kMaxMips) count = kMaxMips;
        for (int m = 1; m < count; m++) {
            int pw = w[m - 1], ph = h[m - 1];
            int cw = pw / 2, ch = ph / 2;
            if (cw < 1 || ch < 1) break;
            w[m] = cw;
            h[m] = ch;
            px[m].assign((size_t)cw * ch, 0);
            idx[m].clear();
            const uint32_t* s = px[m - 1].data();
            for (int y = 0; y < ch; y++)
                for (int x = 0; x < cw; x++) {
                    uint32_t q[4] = {s[(2 * y) * pw + 2 * x], s[(2 * y) * pw + 2 * x + 1], s[(2 * y + 1) * pw + 2 * x],
                                     s[(2 * y + 1) * pw + 2 * x + 1]};
                    unsigned a = 0, r = 0, g = 0, b = 0, n = 0;
                    for (uint32_t c : q) {
                        a += c >> 24;
                        if (c >> 24) { r += (c >> 16) & 255; g += (c >> 8) & 255; b += c & 255; n++; }
                    }
                    uint32_t o = (a / 4) >= 128 ? 0xFF000000u : 0;
                    if (n) o |= (r / n) << 16 | (g / n) << 8 | (b / n);
                    px[m][(size_t)y * cw + x] = o;
                }
            mips = m + 1;
        }
    }

    void buildAverages()
    {
        if (!mips) return;
        uint64_t r = 0, g = 0, b = 0, n = 0;
        int m = mips - 1;
        for (uint32_t c : px[m]) {
            if (!(c >> 24)) continue;
            r += (c >> 16) & 255; g += (c >> 8) & 255; b += c & 255; n++;
        }
        if (n) average = 0xFF000000u | (uint32_t)(r / n) << 16 | (uint32_t)(g / n) << 8 | (uint32_t)(b / n);
    }
};

// Works on any class with an m_phImage member (STexture).
template <class T> inline TexData* TexDataOf(T* t) { return t ? (TexData*)(void*)t->m_phImage : nullptr; }

// Decodes a .skn skin (after the "SKNM" tag: version 1, short width,
// height, MIP count, a 768-byte RGB palette, then MIP levels top level first).
inline TexData* SknDecode(const std::vector<uint8_t>& d, int transIndex)
{
    if (d.size() < 4 + 4 + 6 + 768) return nullptr;
    int32_t ver;
    int16_t w, h, mips;
    memcpy(&ver, &d[4], 4);
    memcpy(&w, &d[8], 2);
    memcpy(&h, &d[10], 2);
    memcpy(&mips, &d[12], 2);
    if (ver != 1 || w > 512 || h > 512 || w < 4 || h < 4) return nullptr;
    const uint8_t* pal = &d[14];
    size_t off = 14 + 768;
    TexData* t = new TexData;
    t->trans = transIndex;
    for (int i = 0; i < 256; i++)
        t->pal[i] = (i == transIndex ? 0u : 0xFF000000u) | (pal[i * 3] << 16) | (pal[i * 3 + 1] << 8) | pal[i * 3 + 2];
    int cw = w, ch = h;
    for (int m = 0; m < TexData::kMaxMips; m++) {
        if (cw < 4 || ch < 4 || off + (size_t)cw * ch > d.size()) break;
        t->w[m] = cw;
        t->h[m] = ch;
        t->idx[m].assign(d.begin() + off, d.begin() + off + (size_t)cw * ch);
        off += (size_t)cw * ch;
        t->mips++;
        cw /= 2;
        ch /= 2;
    }
    if (!t->mips) { delete t; return nullptr; }
    return t;
}
