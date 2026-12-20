#pragma once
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

constexpr unsigned kBudget = 32u * 96u;

// Tepe ışığı için izin verilen aralığı kaydırıcının tamamına yay.
// Degrade için sekiz basamağın ortalama kanal toplamının iki katı 807.
inline uint8_t sceneLevel(const LightConfig& c) {
    const unsigned peak = c.count * (c.effect==2 ? 807u : 2u*(c.color.r+c.color.g+c.color.b));
    if (peak <= 2*kBudget) return c.brightness;
    return detail::scale(c.brightness, uint8_t(kBudget*510u/peak));
}

// Bir karenin tüm noktaları için aynı ölçeği uygula. Başlangıçta toplam yükü sınırla.
// Bu yazılımsal sınır besleme devresinin akım korumasının yerini tutmaz.
inline size_t encode(const Rgb* pixels, size_t count, uint8_t (&data)[kFrameSize]) {
    if (!count || count > 64) return 0;
    constexpr unsigned budget = kBudget;
    unsigned sum = 0;
    for (size_t i=0; i<count; ++i) sum += pixels[i].r + pixels[i].g + pixels[i].b;
    const unsigned divisor = sum > budget ? sum : budget;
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
