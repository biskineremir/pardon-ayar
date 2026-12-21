#pragma once
#include "BarBalance.h"
#include "LightFrame.h"
#include <stddef.h>
#include <string.h>

namespace lamp {
// SPI2 yalnızca WS2812 hattı içindir. 2,4 MHz'de 100 ve 110 birer WS2812 bitidir.
constexpr size_t kResetBytes = 100;  // 330 µs'den fazla düşük seviye
constexpr size_t kFrameSize = 2 * kResetBytes + 64 * 9;

inline void channel(uint8_t value, uint8_t* out) {
    uint32_t bits = 0;
    for (uint8_t mask = 128; mask; mask >>= 1)
        bits = (bits << 3) | ((value & mask) ? 6u : 4u);
    out[0] = bits >> 16;
    out[1] = bits >> 8;
    out[2] = bits;
}

// Varsayılan toplam RGB bütçesi. Ayardaki gb=240 bu değere karşılık gelir.
constexpr unsigned kBudget = 32u * 96u;

// Renk dengesi grubu: çubukta 8 LED, tek halkada tümü, eş halkalarda her halka.
inline unsigned balanceGroup(const LightConfig& c, unsigned i) {
    if (c.layout == kRingLayout) return 0;
    if (c.layout == kTwinRingLayout) { const unsigned s = ringSize(c); return s ? i / s : 0; }
    return i / 8;
}

inline unsigned balanceGroups(const LightConfig& c) {
    if (c.layout == kRingLayout) return c.count ? 1 : 0;
    if (c.layout == kTwinRingLayout) return c.count ? 2 : 0;
    return c.count / 8;
}

// Tepe ışığı için izin verilen aralığı kaydırıcının tamamına yay.
// Degrade için sekiz basamağın ortalama kanal toplamının iki katı 807.
// Halkadaki üçgen degradenin ortalaması da aynı değere çok yakındır.
inline uint8_t sceneLevel(const LightConfig& c, unsigned budget = kBudget) {
    const unsigned peak = c.count * (c.effect==2 ? 807u : 2u*(c.color.r+c.color.g+c.color.b));
    if (peak <= 2*budget) return c.brightness;
    return detail::scale(c.brightness, uint8_t(budget*510u/peak));
}

inline unsigned frameDivisor(const Rgb* pixels, size_t count, unsigned budget = kBudget) {
    unsigned sum = 0;
    for (size_t i=0; i<count; ++i) sum += pixels[i].r + pixels[i].g + pixels[i].b;
    return sum > budget ? sum : budget;
}

// Sıralama önemlidir. Önce yumuşatma, sonra güç sınırı, mavi ton
// düzeltmesi ve en son kanal kazançları. Bir çubuk kısıldığında
// diğerlerine ayrılan güç artmaz.
inline void renderScene(Rgb* frame, LightConfig light, Mode mode, uint32_t now,
                        uint8_t diffusion, const BarBalance& wb, uint8_t test,
                        unsigned budget = kBudget) {
    if (mode == Mode::Normal) light.brightness = sceneLevel(light, budget);
    render(frame, light, mode, now);
    if (mode != Mode::Normal) return;
    const unsigned n = light.count > 64 ? 64 : light.count;
    if (!test) {
        soften(frame, light, diffusion);
    } else if (test > kPixelOffset) {
        memset(frame,0,64*sizeof(Rgb));
        const unsigned address=test-kPixelOffset;
        if (address<=n) frame[address-1]={0,48,0};
        return;
    } else if (test <= 8) {
        for (unsigned i=0; i<n; ++i)
            frame[i] = balanceGroup(light,i)+1 == test ? Rgb{0,0,32} : Rgb{0,0,0};
        return;
    } else {
        const Rgb color = test == kRawBlue || test == kBalancedBlue ? Rgb{0,0,32} : Rgb{24,24,24};
        for (unsigned i=0; i<n; ++i) frame[i] = color;
        if (test == kNeutralWhite || test == kRawBlue) return;
    }
    const unsigned divisor = frameDivisor(frame, n, budget);
    auto corrected = [](unsigned value, unsigned gain) -> uint8_t {
        return (value*gain+50)/100;
    };
    for (unsigned i=0; i<n; ++i) {
        const unsigned group = balanceGroup(light, i);
        const uint8_t* gain = wb.gain + group*3;
        Rgb& p = frame[i];
        const unsigned r=p.r*budget/divisor, g=p.g*budget/divisor, b=p.b*budget/divisor;
        // Yalnız yeşile sığan miktarı maviden düş. Toplam değişmesin.
        unsigned transfer=(b*wb.blueToGreen[group]+50)/100;
        if (transfer > 255-g) transfer = 255-g;
        p = {corrected(r,gain[0]), corrected(g+transfer,gain[1]), corrected(b-transfer,gain[2])};
    }
    // Fiziksel zincir adresi yön ayarından bağımsızdır. Kısa dizide
    // kapsam dışında kalan adresin düzeltmesi saklanır ama uygulanmaz.
    const uint8_t* px=wb.pixel;
    if (px[0] && px[0]<=n) {
        Rgb& p=frame[px[0]-1];
        p={corrected(p.r,px[1]),corrected(p.g,px[2]),corrected(p.b,px[3])};
    }
}

// Bir karenin tüm noktaları için aynı ölçeği uygula. Başlangıçta toplam yükü sınırla.
// Bu yazılımsal sınır besleme devresinin akım korumasının yerini tutmaz.
inline size_t encode(const Rgb* pixels, size_t count, uint8_t (&data)[kFrameSize],
                     unsigned budget = kBudget) {
    if (!count || count > 64) return 0;
    const unsigned divisor = frameDivisor(pixels, count, budget);
    memset(data, 0, kResetBytes);
    size_t offset = kResetBytes;
    for (size_t i=0; i<count; ++i) {
        const Rgb& p = pixels[i];
        channel(p.g * budget / divisor, data + offset);
        channel(p.r * budget / divisor, data + offset + 3);
        channel(p.b * budget / divisor, data + offset + 6);
        offset += 9;
    }
    memset(data + offset, 0, kResetBytes);
    return offset + kResetBytes;
}
} // namespace lamp
