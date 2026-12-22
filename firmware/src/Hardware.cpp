#include "Hardware.h"

#include <Arduino.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <math.h>

namespace lamp {
namespace {

constexpr uint8_t kMpu = 0x68;
constexpr uint8_t kStation = 1, kBattery = 3, kBuzzer = 4;
constexpr uint32_t kSampleMs = 50;
constexpr uint8_t kZeroLimit = 5;

bool writeRegister(uint8_t reg, uint8_t value) {
    Wire.beginTransmission(kMpu);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

float readAxis() {
    const int high = Wire.read();
    const int low = Wire.read();
    return static_cast<int16_t>((high << 8) | low) / 16384.0f;
}

bool acceleration(Vector& v) {
    Wire.beginTransmission(kMpu);
    Wire.write(0x3B);
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(kMpu, 6) != 6)
        return false;
    v = {readAxis(), readAxis(), readAxis()};
    return true;
}

float length(Vector v) {
    return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z);
}

}  // namespace

void Hardware::begin() {
    // Arduino'nun ADC_11db adı ESP32-C3'te IDF'nin 12 dB kademesine karşılık gelir.
    analogSetAttenuation(ADC_11db);
    pwmReady_ = ledcAttach(kBuzzer, 1319, 10);
    if (pwmReady_) ledcWrite(kBuzzer, 0);
    sleeping_ = false;
    lastSample_ = millis();
    initSensor(lastSample_);
}

void Hardware::initSensor(uint32_t now) {
    lastInit_ = now;
    zeros_ = 0;
    if (!wireReady_) {
        wireReady_ = Wire.begin(6, 7, 100000);
        if (wireReady_) Wire.setTimeOut(15);
    }
    sensor = wireReady_ && writeRegister(0x6B, 0) && writeRegister(0x6C, 0)
           && writeRegister(0x1A, 3) && writeRegister(0x1C, 0);
}

void Hardware::resetTracking() {
    candidate_ = lastPose_ = 0;
    edges_ = 0;
}

void Hardware::tick(uint32_t now, uint16_t confirmMs, bool sound, bool asleep) {
    if (asleep) {
        if (!sleeping_) prepareSleep();
        return;
    }
    if (sleeping_) {
        sleeping_ = false;
        lastSample_ = now;
        initSensor(now);
    }

    if (!sound) chime_ = Chime::Silent;
    playChime(now);
    const uint32_t elapsed = now - lastSample_;
    if (elapsed < kSampleMs) return;
    if (elapsed > kSampleMs * 3) {
        // Örnek alınmayan uzun bir süreyi kararlı duruş sayma.
        resetTracking();
        stationCandidate_ = station;
    }
    lastSample_ = now;

    const bool docked = analogReadMilliVolts(kStation) > 1500;
    if (docked != stationCandidate_) {
        stationCandidate_ = docked;
        stationSince_ = now;
    } else if (docked != station && now - stationSince_ >= 500) {
        station = docked;
        if (station && sound) startChime(Chime::Dock, now);
    }

    // İstasyonda da yönü izle. Sensör yoksa istasyon ve ses çalışmaya devam eder.
    if (!sensor) {
        if (now - lastInit_ >= 1000) initSensor(now);
        return;
    }
    Vector v;
    bool ok = acceleration(v);
    // Kendi başına sıfırlanan MPU6050 uyku kipinde açılır. I²C'ye yanıt verir ama
    // üç ekseni de tam 0 okur. Çalışan sensörde art arda beş tam sıfır beklenmez.
    if (ok) {
        zeros_ = v.x == 0 && v.y == 0 && v.z == 0 ? zeros_ + 1 : 0;
        ok = zeros_ < kZeroLimit;
    }
    if (!ok) {
        sensor = false;
        lastInit_ = now;
        z = 0;
        resetTracking();
        return;
    }
    z = v.x * axis.x + v.y * axis.y + v.z * axis.z;
    int8_t pose = 0;
    if (fabsf(length(v) - 1.0f) <= 0.25f)
        pose = z > 0.6f ? 1 : (z < -0.6f ? -1 : 0);
    if (pose != candidate_) {
        candidate_ = pose;
        poseSince_ = now;
    }
    if (pose == 0) return;
    const uint32_t held = now - poseSince_;
    if (held >= kSampleMs) trackGesture(now, pose);
    if (held >= confirmMs && (pose < 0) != call) {
        call = pose < 0;
        if (sound && !station) startChime(call ? Chime::Call : Chime::Upright, now);
    }
}

void Hardware::trackGesture(uint32_t now, int8_t pose) {
    // Çağrı onayını beklemeden, iki ardışık örnekle doğrulanmış yönleri say.
    if (edges_ && now - gestureStart_ > 6000) edges_ = 0;
    if (pose == lastPose_) return;
    if (edges_ == 0 && lastPose_ == 1 && pose == -1) {
        gestureStart_ = now;
        edges_ = 1;
    } else if (edges_) {
        ++edges_;
        if (edges_ == 6) {
            gesture_ = true;
            edges_ = 0;
        }
    }
    lastPose_ = pose;
}

bool Hardware::takeGesture() {
    const bool ready = gesture_;
    gesture_ = false;
    return ready;
}

bool Hardware::calibrate(Vector& result) {
    if (sleeping_ || !sensor) return false;
    startChime(Chime::Silent, millis());
    resetTracking();
    Vector sum{}, first{};
    unsigned count = 0;
    float lo = 10, hi = 0, maxMotion = 0;
    for (unsigned i = 0; i < 25; ++i) {
        delay(20);
        Vector v;
        if (!acceleration(v)) continue;
        if (count == 0) first = v;
        ++count;
        const float norm = length(v);
        lo = fminf(lo, norm);
        hi = fmaxf(hi, norm);
        // Sabit büyüklükteki ivmede de yön değişimi hareket sayılır.
        maxMotion = fmaxf(maxMotion, length({v.x - first.x, v.y - first.y, v.z - first.z}));
        sum.x += v.x;
        sum.y += v.y;
        sum.z += v.z;
    }
    if (count < 20 || hi - lo > 0.08f || maxMotion > 0.08f) return false;
    const float norm = length(sum);
    const float meanNorm = norm / count;
    if (meanNorm < 0.85f || meanNorm > 1.15f) return false;
    result = {sum.x / norm, sum.y / norm, sum.z / norm};
    axis = result;
    return true;
}

void Hardware::startChime(Chime chime, uint32_t now) {
    chime_ = chime;
    chimeStart_ = now;
    playChime(now);
}

void Hardware::playChime(uint32_t now) {
    const uint32_t t = now - chimeStart_;
    uint16_t hz = 0;
    switch (chime_) {
        case Chime::Call:
            if (t < 90) hz = 1319;
            else if (t >= 270) chime_ = Chime::Silent;
            else if (t >= 130) hz = 1760;
            break;
        case Chime::Upright:
            if (t < 70) hz = 1760;
            else if (t >= 190) chime_ = Chime::Silent;
            else if (t >= 100) hz = 1319;
            break;
        case Chime::Dock:
            if (t < 60) hz = 1047;
            else chime_ = Chime::Silent;
            break;
        case Chime::Silent: break;
    }
    if (!pwmReady_ || frequency_ == hz) return;
    ledcWrite(kBuzzer, 0);
    frequency_ = 0;
    if (hz && ledcChangeFrequency(kBuzzer, hz, 10) && ledcWrite(kBuzzer, 512))
        frequency_ = hz;
}

float Hardware::battery() {
    // ADC girişini önce bağla. pinMode() ile ADC bağlantısını sökmeden direnci değiştir.
    analogReadMilliVolts(kBattery);
    if (gpio_pulldown_en(GPIO_NUM_3) != ESP_OK) return 0;
    delayMicroseconds(200);
    uint32_t loaded = 0;
    for (unsigned i = 0; i < 4; ++i) loaded += analogReadMilliVolts(kBattery);
    if (gpio_pulldown_dis(GPIO_NUM_3) != ESP_OK || loaded < 1004) return 0;
    delayMicroseconds(200);
    uint32_t sum = 0;
    for (unsigned i = 0; i < 8; ++i) sum += analogReadMilliVolts(kBattery);
    // 8 ölçüm ve 2:1 bölücü. Sınırları yuvarlamadan, mV toplamıyla denetle.
    if (sum < 2500u * 4u || sum > 4600u * 4u) return 0;
    return static_cast<float>(sum) / 4000.0f;
}

void Hardware::prepareSleep() {
    startChime(Chime::Silent, millis());
    if (wireReady_ && !sleeping_) writeRegister(0x6B, 0x40);
    sleeping_ = true;
    sensor = call = station = stationCandidate_ = gesture_ = false;
    z = 0;
    resetTracking();
}

}  // namespace lamp
