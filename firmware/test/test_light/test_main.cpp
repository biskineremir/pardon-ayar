#include "LightFrame.h"
#include "StripFrame.h"
#include <cassert>
#include <cstdio>

using namespace lamp;
static const Rgb off = {0, 0, 0};

static bool same(Rgb a, Rgb b) {
    return a.r == b.r && a.g == b.g && a.b == b.b;
}

static void checkFrame(const Rgb* frame, unsigned count, Rgb expected) {
    for (unsigned i = 0; i < 64; ++i)
        assert(same(frame[i], i < count ? expected : off));
}

static void solidAndLimits() {
    LightConfig c = {{0, 255, 0}, 37, 125, 32, 0, 5, 0, 0};
    Rgb frame[65] = {};
    frame[64] = {1, 2, 3};
    const uint8_t counts[] = {255, 64, 32, 16, 8, 1, 0};
    for (uint8_t n : counts) {
        c.count = n;
        render(frame, c, Mode::Normal, UINT32_MAX);
        checkFrame(frame, n, {0, 37, 0});
        assert(same(frame[64], {1, 2, 3}));
    }
    c = {{19, 128, 255}, 255, 125, 32, 255, 0, 0, 0};
    render(frame, c, Mode::Normal, 0);
    checkFrame(frame, 32, c.color);
    c.brightness = 0;
    for (c.effect = 0; c.effect <= 6; ++c.effect) {
        render(frame, c, Mode::Normal, 1700);
        checkFrame(frame, 0, off);
        render(frame, c, Mode::Call, 1700);
        checkFrame(frame, 32, {125, 0, 0});
        render(frame, c, Mode::Charging, 1700);
        checkFrame(frame, 32, {0, 24, 0});
        render(frame, c, Mode::Find, 0);
        checkFrame(frame, 32, {0, 0, 16});
        render(frame, c, Mode::Sleep, 0);
        checkFrame(frame, 0, off);
    }
}

static void orientations() {
    LightConfig c = {{0, 255, 0}, 255, 42, 32, 2, 5, 0, 0};
    Rgb test[64], gradient[64], flow[64], reference[64];
    c.effect = 5;
    render(reference, c, Mode::Normal, 0);
    for (c.layout = 0; c.layout <= 2; ++c.layout) {
        c.effect = 2;
        render(test, c, Mode::LayoutTest, 0);
        render(gradient, c, Mode::Normal, 0);
        c.effect = 5;
        render(flow, c, Mode::Normal, 0);
        for (unsigned i = 0; i < 32; ++i) {
            const bool down = c.layout == 2 || (c.layout == 1 && i % 16 >= 8);
            const unsigned y = down ? 7 - i % 8 : i % 8;
            assert(same(test[i], y == 0 ? Rgb{0, 48, 0} : y == 7 ? Rgb{48, 0, 0} : off));
            assert(gradient[i].g == 68 + y * 23 && gradient[i].r == 255);
            assert(same(flow[i], reference[y]));
        }
    }
}

static void perBarDirections() {
    LightConfig c = {{0, 255, 0}, 25, 42, 32, 0, 5, 3, 0};
    Rgb test[64], flow[64], solid[64];
    for (unsigned mask = 0; mask <= 255; ++mask) {
        c.reversed = uint8_t(mask);
        for (unsigned n = 8; n <= 64; n += 8) {
            c.count = uint8_t(n);
            c.effect = 0;
            render(solid, c, Mode::Normal, 100);
            checkFrame(solid, n, {0, 25, 0});
            render(test, c, Mode::LayoutTest, 0);
            c.effect = 5;
            render(flow, c, Mode::Normal, 0);
            for (unsigned b = 0; b < n / 8; ++b) {
                const bool flipped = (mask & (1u << b)) != 0;
                const int lower = 8*b + (flipped ? 7 : 0);
                const int upper = 8*b + (flipped ? 0 : 7);
                assert(same(test[lower], {0, 48, 0}));
                assert(same(test[upper], {48, 0, 0}));
                for (int y = 0; y < 8; ++y) {
                    const int index = lower + (flipped ? -y : y);
                    const int ref = (mask & 1u) ? 7-y : y;
                    assert(same(flow[index], flow[ref]));
                }
            }
        }
    }
}

static void animation() {
    LightConfig c = {{0, 255, 0}, 255, 42, 16, 0, 1, 0, 0};
    Rgb a[64], b[64];
    for (c.effect = 1; c.effect <= 6; ++c.effect) {
        if (c.effect == 2) continue;
        render(a, c, Mode::Normal, 0);
        const bool randomEffect = c.effect == 1 || c.effect == 6;
        render(b, c, Mode::Normal, randomEffect ? 512 : 8192);
        bool changed = false;
        for (unsigned i = 0; i < 16; ++i) {
            assert(a[i].r == 0 && a[i].b == 0);
            changed |= !same(a[i], b[i]);
            if (c.effect == 1 || c.effect == 3) assert(same(b[0], b[i]));
        }
        assert(changed);
        if (c.effect == 4) assert(a[8].g > a[0].g);
        if (c.effect == 5) assert(a[4].g > a[0].g && b[4].g < b[0].g);
    }
}

static void softLight() {
    LightConfig c = {{0, 200, 0}, 255, 96, 32, 0, 5, 3, 9};
    Rgb pixels[64], original[64];
    for (unsigned i = 0; i < 64; ++i)
        original[i] = pixels[i] = {uint8_t(i), uint8_t(255-i), uint8_t(i*3)};
    soften(pixels, c, 0);
    for (unsigned i = 0; i < 64; ++i) assert(same(original[i], pixels[i]));

    render(pixels, c, Mode::Normal, 0);
    soften(pixels, c, 100);
    for (unsigned i = 0; i < c.count; ++i) {
        assert(!pixels[i].r && !pixels[i].b);
        if (i % 8 == 0 || i % 8 == 7) assert(same(pixels[i], c.color));
        if (i % 8 == 3 || i % 8 == 4) assert(pixels[i].g && pixels[i].g < c.color.g);
    }
    for (unsigned i = c.count; i < 64; ++i) assert(same(pixels[i], off));

    // İlk çubuktaki mavi şerit komşuların aynı fiziksel yüksekliğine yayılsın.
    // Her kablo yönünde fiziksel sonuç, düz dizilimdeki örnekle eşleşmeli.
    Rgb reference[64] = {};
    for (unsigned mask = 0; mask < 16; ++mask) {
        c.reversed = uint8_t(mask);
        const auto index = [mask](unsigned bar, unsigned y) {
            return bar*8 + ((mask & (1u << bar)) ? 7-y : y);
        };
        for (Rgb& p : pixels) p = off;
        for (unsigned y = 0; y < 3; ++y) pixels[index(0, y)] = {0, 0, 240};
        soften(pixels, c, 100);
        const unsigned peak = pixels[index(0, 1)].b;
        assert(peak > 0 && peak < 240);
        assert(pixels[index(1, 1)].b || pixels[index(3, 1)].b);
        for (unsigned bar = 0; bar < 4; ++bar) {
            for (unsigned y = 0; y < 8; ++y) {
                const Rgb p = pixels[index(bar, y)];
                assert(!p.r && !p.g);
                if (!mask) reference[bar*8 + y] = p;
                else assert(same(p, reference[bar*8 + y]));
            }
        }
    }
}

static uint8_t decode(const uint8_t* bytes) {
    const uint32_t bits = (unsigned(bytes[0])<<16) | (unsigned(bytes[1])<<8) | bytes[2];
    uint8_t value = 0;
    for (int i=21; i>=0; i-=3) {
        unsigned symbol=(bits>>i)&7;
        assert(symbol == 4 || symbol == 6);
        value = uint8_t((value<<1) | (symbol==6));
    }
    return value;
}

static void sceneBrightness() {
    LightConfig c = {{0, 255, 0}, 255, 96, 32, 0, 5, 3, 9};
    assert(sceneLevel(c) == 96);
    c.count = 8;
    for (unsigned v = 0; v <= 255; ++v) {
        c.brightness = uint8_t(v);
        assert(sceneLevel(c) == v);
    }

    // Degrade kendi renklerini kullanır. Siyah seçili olsa da limit çalışmalı.
    c.count = 32;
    c.color = off;
    c.effect = 2;
    const uint8_t levels[] = {0, 64, 128, 255};
    unsigned previous = 0, previousSum = 0;
    for (uint8_t v : levels) {
        c.brightness = v;
        LightConfig actual = c;
        actual.brightness = sceneLevel(c);
        if (!v) assert(actual.brightness == 0);
        else assert(actual.brightness > previous && actual.brightness < v);
        previous = actual.brightness;

        Rgb pixels[64];
        uint8_t bytes[kFrameSize];
        render(pixels, actual, Mode::Normal, 0);
        assert(encode(pixels, c.count, bytes) > 0);
        unsigned sum = 0;
        for (unsigned i = 0; i < c.count; ++i) {
            const uint8_t* p = bytes + kResetBytes + 9*i;
            sum += decode(p) + decode(p+3) + decode(p+6);
        }
        assert(sum <= 32u * 96u);
        assert(v ? sum > previousSum : sum == 0);
        previousSum = sum;
    }
}

static void stripBytes() {
    uint8_t bytes[kFrameSize];
    LightConfig c = {{0,255,0},37,96,32,0,5,0,0};
    Rgb pixels[64];
    render(pixels,c,Mode::Normal,200);
    const size_t n=encode(pixels,32,bytes);
    assert(n == 2*kResetBytes + 32*24*3/8);
    for (unsigned i=0; i<kResetBytes; ++i) assert(!bytes[i] && !bytes[n-i-1]);
    for (unsigned i=0; i<32; ++i) {
        const uint8_t* p = bytes+kResetBytes+i*9;
        assert(decode(p)==37 && decode(p+3)==0 && decode(p+6)==0);
    }
    pixels[15]={21,32,43};
    pixels[16]={44,12,9};
    encode(pixels,32,bytes);
    for (unsigned i=15; i<=16; ++i) {
        const uint8_t* p = bytes+kResetBytes+i*9;
        assert(decode(p)==pixels[i].g && decode(p+3)==pixels[i].r && decode(p+6)==pixels[i].b);
    }
    assert(encode(pixels,65,bytes)==0);
    assert(encode(pixels,0,bytes)==0);
}

int main() {
    stripBytes();
    solidAndLimits();
    orientations();
    perBarDirections();
    animation();
    softLight();
    sceneBrightness();
    std::puts("LightFrame OK");
}
