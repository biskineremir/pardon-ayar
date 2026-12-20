#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace lamp {

// Kablo sırasına göre 8 çubuğun R, G, B yüzdeleri. LED sayısı azalınca
// geçici olarak kullanılmayan çubukların ayarı da saklanır.
struct BarBalance {
    uint8_t gain[24];
    uint8_t blueToGreen[8]{};
    // 1 tabanlı fiziksel LED adresi ve R, G, B yüzdeleri. 0 adresi kapalı.
    uint8_t pixel[4]{0,100,100,100};
    static constexpr size_t hexLength = 48;
    static constexpr size_t tintLength = 16;
    static constexpr size_t pixelLength = 8;

    BarBalance() { memset(gain, 100, sizeof(gain)); }

    bool valid() const {
        for (uint8_t v : gain) if (v > 100) return false;
        for (uint8_t v : blueToGreen) if (v > 20) return false;
        return pixel[0]<=64 && pixel[1]<=100 && pixel[2]<=100 && pixel[3]<=100;
    }

    template <size_t N>
    static void format(const uint8_t (&values)[N], char (&out)[2*N+1]) {
        constexpr char digits[] = "0123456789abcdef";
        unsigned i = 0;
        for (uint8_t v : values) {
            out[i++] = digits[v >> 4];
            out[i++] = digits[v & 15];
        }
        out[i] = 0;
    }

    template <size_t N>
    static bool parse(const char* hex, size_t length, uint8_t (&values)[N], unsigned maxValue) {
        if (length != 2*N) return false;
        uint8_t next[N];
        auto digit = [](char c) -> unsigned {
            if (c >= '0' && c <= '9') return c-'0';
            if (c >= 'a' && c <= 'f') return c-'a'+10;
            return 256;
        };
        for (uint8_t& v : next) {
            const unsigned n = digit(hex[0])*16 + digit(hex[1]);
            if (n > maxValue) return false;
            v = n;
            hex += 2;
        }
        memcpy(values,next,N);
        return true;
    }

    bool parseGains(const char* hex, size_t length) {
        return parse(hex,length,gain,100);
    }
    bool parseTint(const char* hex, size_t length) {
        return parse(hex,length,blueToGreen,20);
    }
    bool parsePixel(const char* hex, size_t length) {
        uint8_t next[4];
        if (!parse(hex,length,next,100) || next[0]>64) return false;
        memcpy(pixel,next,sizeof(pixel));
        return true;
    }
};

// 1–8 yalnız ilgili çubuğu mavi yakar. Karşılaştırmalar NVS'ye yazılmaz.
constexpr uint8_t kNeutralWhite = 9, kBalancedWhite = 10;
constexpr uint8_t kRawBlue = 11, kBalancedBlue = 12;
constexpr uint8_t kPixelOffset = 64;

// WB_LED komutundaki adres ondalıktır. Yalnız etkin aralık test edilebilir.
inline uint8_t pixelTest(const char* number, size_t length, uint8_t count) {
    if (!length || length>2 || number[0]<'1' || number[0]>'9') return 0;
    unsigned address=number[0]-'0';
    if (length==2) {
        if (number[1]<'0' || number[1]>'9') return 0;
        address=address*10+number[1]-'0';
    }
    return address<=count && address<=64 ? kPixelOffset+address : 0;
}
} // namespace lamp
