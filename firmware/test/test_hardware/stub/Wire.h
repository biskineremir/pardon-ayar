// MPU6050'nin yazılımın kullandığı kadarı. Sıfırlanınca uyku kipinde açılır.
#pragma once
#include <stdint.h>

struct FakeWire {
    bool present = true;
    uint8_t power = 0x40;            // 0x6B yazmacı
    int16_t axis[3] = {0, 0, 16384};
    unsigned wakes = 0;

    void resetSensor() { power = 0x40; }
    bool begin(int, int, int) { return true; }
    void setTimeOut(int) {}
    void beginTransmission(int) { length_ = 0; }
    void write(uint8_t v) { if (length_ < 2) bytes_[length_++] = v; }
    int endTransmission(bool = true) {
        if (!present) return 2;
        if (length_ == 2 && bytes_[0] == 0x6B) { power = bytes_[1]; wakes += !power; }
        return 0;
    }
    int requestFrom(int, int n) { read_ = 0; return present ? n : 0; }
    int read() {
        const int16_t v = power & 0x40 ? 0 : axis[read_ / 2];
        const int out = read_ % 2 ? v & 255 : (v >> 8) & 255;
        ++read_;
        return out;
    }
private:
    uint8_t bytes_[2] = {};
    unsigned length_ = 0, read_ = 0;
};
extern FakeWire Wire;
