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
    std::puts("LightFrame OK");
}
