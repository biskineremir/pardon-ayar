// Hardware.cpp'yi masaüstünde derlemek için zaman, ADC ve ses taklitleri.
#pragma once
#include <math.h>
#include <stdint.h>

struct FakeBoard {
    static uint32_t& now() { static uint32_t t = 0; return t; }
    static int& stationMv() { static int v = 0; return v; }
};
constexpr int ADC_11db = 3;
inline uint32_t millis() { return FakeBoard::now(); }
inline void delay(uint32_t ms) { FakeBoard::now() += ms; }
inline void delayMicroseconds(unsigned) {}
inline int analogReadMilliVolts(int pin) { return pin == 1 ? FakeBoard::stationMv() : 0; }
inline void analogSetAttenuation(int) {}
inline bool ledcAttach(int, int, int) { return true; }
inline bool ledcWrite(int, int) { return true; }
inline int ledcChangeFrequency(int, int hz, int) { return hz; }
