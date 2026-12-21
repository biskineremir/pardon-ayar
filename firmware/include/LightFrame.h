#pragma once
#include <stdint.h>

namespace lamp {

struct Rgb { uint8_t r, g, b; };

struct LightConfig {
    Rgb color;
    uint8_t brightness, callBrightness, count, effect, speed, layout, reversed;
};

enum class Mode { Normal, Call, Charging, Sleep, LayoutTest, Find };

namespace detail {

inline uint8_t scale(uint8_t value, uint8_t level) {
    return static_cast<uint8_t>((static_cast<unsigned>(value) * level + 127u) / 255u);
}

inline Rgb dim(Rgb color, uint8_t level) {
    return {scale(color.r, level), scale(color.g, level), scale(color.b, level)};
}

// 256 adımda bir kez yumuşakça yükselip alçalır.
inline uint8_t wave(uint32_t phase) {
    const unsigned p = phase & 255u;
    const unsigned x = p < 128 ? p : 255 - p;
    return static_cast<uint8_t>(x < 64 ? x * x / 32 : 255 - (127 - x) * (127 - x) / 32);
}

// İki örnek arasında geçiş yapar. Kare sıklığı ve çağrı sırası sonucu etkilemez.
inline uint8_t noiseSample(uint32_t n) {
    uint32_t x = (n & 0x7fffffu) * 2654435769u;
    x ^= x >> 16;
    return static_cast<uint8_t>((x * 2246822519u) >> 24);
}

inline uint8_t flicker(uint32_t ticks) {
    const uint32_t n = ticks >> 9;
    const uint32_t f = ticks & 511u;
    return static_cast<uint8_t>((noiseSample(n) * (512u - f) + noiseSample(n + 1) * f) >> 9);
}

}  // namespace detail

// Düzen 4 tek çevreli halka, 5 aynı deseni yakan iki eş halkadır.
// Halkalarda çubuk, yön ve yükseklik kavramı yoktur.
constexpr uint8_t kRingLayout = 4, kTwinRingLayout = 5;

inline bool ringLayout(uint8_t layout) { return layout >= kRingLayout; }

// LED sayısı ile düzen birlikte doğrulanır. Çubuklarda 8'in katları,
// halkalarda 8-24 arası 4'ün katları kabul edilir.
inline bool validLight(uint8_t count, uint8_t layout) {
    if (layout <= 3) return count >= 8 && count <= 64 && count % 8 == 0;
    if (layout <= kTwinRingLayout) return count >= 8 && count <= 24 && count % 4 == 0;
    return false;
}

// Bir halkadaki LED sayısı. İki eş halkada her biri toplamın yarısıdır.
inline unsigned ringSize(const LightConfig& cfg) {
    return cfg.layout == kTwinRingLayout ? cfg.count / 2u : cfg.count;
}

inline bool reversedBar(const LightConfig& cfg, unsigned bar) {
    if (ringLayout(cfg.layout)) return false;
    return cfg.layout==2 || (cfg.layout==1 && bar%2) ||
        (cfg.layout==3 && ((cfg.reversed>>bar)&1u));
}

// Yalnız ambiyans için. Önce her fiziksel sıradaki çubukları aynı yöne eşle.
// Karşılıklı ışık farklarını azalt. Uçları aşırı sürmeden ortayı hafifçe kıs.
// Düz bir renkte yatay bir boşluğu yalnız yazılımla doldurmak mümkün değildir.
inline void soften(Rgb* frame, const LightConfig& cfg, uint8_t amount) {
    if (!amount || !cfg.count || cfg.count>64 || cfg.count%8 || ringLayout(cfg.layout)) return;
    const unsigned bars=cfg.count/8;
    const unsigned strength=amount>100 ? 100 : amount;
    const uint8_t taper[8]={0,7,14,18,18,14,7,0};
    for (unsigned y=0;y<8;++y) {
        unsigned sums[3]={};
        uint8_t idx[8];
        for (unsigned b=0;b<bars;++b) {
            idx[b]=8*b+(reversedBar(cfg,b) ? 7-y : y);
            const Rgb& p=frame[idx[b]];
            sums[0]+=p.r; sums[1]+=p.g; sums[2]+=p.b;
        }
        auto mix=[&](unsigned v,unsigned sum) -> uint8_t {
            const unsigned weight=200*bars;
            const unsigned value=(200-strength)*bars*v + strength*sum;
            const unsigned gain=10000-strength*taper[y];
            return (value*gain+weight*5000)/(weight*10000);
        };
        for (unsigned b=0;b<bars;++b) {
            Rgb& p=frame[idx[b]];
            p={mix(p.r,sums[0]),mix(p.g,sums[1]),mix(p.b,sums[2])};
        }
    }
}

namespace detail {
// Halkada 0-255 arası açısal konum. Degrade çevrede kesintisiz olsun diye
// üçgen biçimli bir sıcaklık eğrisi kullanır.
inline uint8_t triangle(unsigned angle) {
    angle &= 255u;
    return static_cast<uint8_t>(angle < 128 ? angle * 2u : (255u - angle) * 2u);
}

inline Rgb ringPixel(const LightConfig& cfg, Mode mode, Rgb base, unsigned i,
                     uint32_t phase, uint32_t ticks) {
    const unsigned size = ringSize(cfg);
    const unsigned k = size ? i % size : 0;
    const unsigned angle = size ? k * 256u / size : 0;
    if (mode == Mode::LayoutTest) {
        // Veri girişindeki ilk LED yeşil, çevrenin son LED'i kırmızı. Yan yana
        // durdukları için dönüş yönü tek bakışta görülür.
        if (k == 0) return {0, 48, 0};
        if (k + 1 == size) return {48, 0, 0};
        return base;
    }
    if (mode != Mode::Normal) return base;
    switch (cfg.effect) {
        case 2:  // Degrade: çevre boyunca sıcak renk geçişi
            return dim({255, static_cast<uint8_t>(68 + triangle(angle) * 161u / 254u), 0},
                       cfg.brightness);
        case 4:  // Dönen dalga: halka çevresinde tek dalga
            return dim(base, 48 + scale(wave(phase - angle), 207));
        case 5: {  // Dolaşan bant: dar bir ışık bandı halkada döner
            const unsigned d = (angle - phase) & 255u;
            const unsigned dist = d < 128 ? d : 256u - d;
            const unsigned level = dist < 48 ? (48u - dist) * 255u / 48u : 0;
            return dim(base, 32 + scale(static_cast<uint8_t>(level), 223));
        }
        case 6: {  // Eş halkalar aynı deseni yaksın diye halka içi sıra kullanılır.
            const uint8_t v = flicker(ticks + k * 7919u);
            return dim(base, 52 + scale(scale(v, v), 203));
        }
        default: return base;
    }
}
}  // namespace detail

// out her zaman 64 RGB piksel içerir. Zaman, bütün çubuklar için bir kez alınır.
inline void render(Rgb* out, const LightConfig& cfg, Mode mode, uint32_t nowMs) {
    const unsigned count = cfg.count > 64 ? 64 : cfg.count;
    const unsigned bars = (count + 7) / 8;
    const unsigned speed = cfg.speed < 1 ? 1 : (cfg.speed > 10 ? 10 : cfg.speed);
    const uint32_t ticks = nowMs * speed;
    const uint32_t phase = ticks >> 6;
    const Rgb off = {0, 0, 0};
    Rgb base = off;
    switch (mode) {
        case Mode::Normal:
            base = detail::dim(cfg.color, cfg.brightness);
            if (cfg.effect == 1)  // Mum
                base = detail::dim(base, 154 + detail::scale(detail::flicker(ticks), 101));
            if (cfg.effect == 3)  // Nefes
                base = detail::dim(base, detail::wave(phase));
            break;
        case Mode::Call:     base = {cfg.callBrightness, 0, 0}; break;
        case Mode::Charging: base = {0, 24, 0}; break;
        case Mode::Find:
            base.b = 16 + detail::scale(detail::wave(nowMs >> 2), 48);
            break;
        case Mode::Sleep:
        case Mode::LayoutTest: break;
    }

    if (ringLayout(cfg.layout)) {
        for (unsigned i = 0; i < count; ++i) out[i] = detail::ringPixel(cfg, mode, base, i, phase, ticks);
        for (unsigned i = count; i < 64; ++i) out[i] = off;
        return;
    }
    for (unsigned i = 0; i < count; ++i) {
        const unsigned bar = i / 8;
        // Özel düzende her bit bir çubuğa ait. En düşük bit veri girişindeki çubuktur.
        const bool reverse = reversedBar(cfg,bar);
        const unsigned y = reverse ? 7 - i % 8 : i % 8;
        Rgb pixel = base;
        if (mode == Mode::LayoutTest) {
            if (y == 0) pixel = {0, 48, 0};
            if (y == 7) pixel = {48, 0, 0};
        } else if (mode == Mode::Normal) {
            switch (cfg.effect) {
                case 2:  // Degrade
                    pixel = detail::dim({255, static_cast<uint8_t>(68 + y * 23), 0}, cfg.brightness);
                    break;
                case 4:  // Dönen dalga
                    pixel = detail::dim(base, 48 + detail::scale(
                        detail::wave(phase - bar * 256 / bars - y * 12), 207));
                    break;
                case 5:  // Yukarı akış
                    pixel = detail::dim(base, 32 + detail::scale(detail::wave(phase - y * 32), 223));
                    break;
                case 6: {  // Pırıltı, seçilen rengin kanallarını korur.
                    const uint8_t v = detail::flicker(ticks + i * 7919u);
                    pixel = detail::dim(base, 52 + detail::scale(detail::scale(v, v), 203));
                    break;
                }
                default: break;  // Düz ve çubuk boyunca sabit efektler
            }
        }
        out[i] = pixel;
    }
    for (unsigned i = count; i < 64; ++i) out[i] = off;
}

}  // namespace lamp
