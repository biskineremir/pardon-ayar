#pragma once
#include <stdint.h>

namespace lamp {
// Durum bildirimi 1,5 saniyede bir gider. Sensör bir saniyede toparlanabildiği
// için sensör durumu değişince süre beklenmez. Kısa arıza da panele ulaşır.
class StatusTimer {
    uint32_t sent_ = 0;
    bool sensor_ = false;
public:
    static constexpr uint32_t kPeriodMs = 1500;
    bool due(uint32_t now, bool sensor) {
        if (sensor == sensor_ && now - sent_ < kPeriodMs) return false;
        sensor_ = sensor;
        sent_ = now;
        return true;
    }
};
}  // namespace lamp
