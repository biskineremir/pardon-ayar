#pragma once
#include <stdint.h>

namespace lamp {

struct Vector { float x, y, z; };

class Hardware {
public:
    void begin();
    void tick(uint32_t now, uint16_t confirmMs, bool sound, bool asleep);
    bool calibrate(Vector& result);
    Vector axis{0, 0, 1};
    bool station = false, call = false, sensor = false;
    float z = 0;
    bool takeGesture();
    float battery();
    void prepareSleep();

private:
    enum class Chime : uint8_t { Silent, Call, Upright, Dock };
    void initSensor(uint32_t now);
    void resetTracking();
    void trackGesture(uint32_t now, int8_t pose);
    void startChime(Chime chime, uint32_t now);
    void playChime(uint32_t now);

    bool wireReady_ = false, sleeping_ = false;
    uint32_t lastSample_ = 0, lastInit_ = 0;
    bool stationCandidate_ = false;
    uint32_t stationSince_ = 0, poseSince_ = 0;
    int8_t candidate_ = 0, lastPose_ = 0;
    uint8_t zeros_ = 0;
    bool gesture_ = false;
    uint8_t edges_ = 0;
    uint32_t gestureStart_ = 0;
    bool pwmReady_ = false;
    Chime chime_ = Chime::Silent;
    uint32_t chimeStart_ = 0;
    uint16_t frequency_ = 0;
};

}  // namespace lamp
