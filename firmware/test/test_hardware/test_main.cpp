// Çevirme, çağrı ve sensör toparlanması. Gerçek Hardware.cpp taklit MPU6050 ile çalışır.
#include "Deadline.h"
#include "Hardware.h"
#include "StatusTimer.h"
#include "Wire.h"
#include <Arduino.h>
#include <cassert>
#include <cstdio>
#include <initializer_list>

using namespace lamp;
FakeWire Wire;

static void run(Hardware& hw, uint32_t ms) {
    for (uint32_t t = 0; t < ms; t += 10) {
        FakeBoard::now() += 10;
        hw.tick(FakeBoard::now(), 1500, false, false);
    }
}
static void upright(bool up) { Wire.axis[2] = up ? 16384 : -16384; }

static void start(Hardware& hw) {
    Wire = FakeWire();
    hw.begin();
    run(hw, 2000);
    assert(hw.sensor && !hw.call && hw.z > 0.9f);
}

static void flip() {
    Hardware hw;
    start(hw);
    upright(false);
    run(hw, 1300);
    assert(!hw.call);                 // Onay süresi dolmadan çağrı yok.
    run(hw, 400);
    assert(hw.call);
    upright(true);
    run(hw, 1700);
    assert(!hw.call);

    for (unsigned i = 0; i < 3; ++i) {
        upright(false); run(hw, 300);
        upright(true);  run(hw, 300);
    }
    assert(hw.takeGesture() && !hw.takeGesture() && !hw.call);
}

static void sensorReset() {
    // Dik dururken sıfırlanma: kısa süre sensör yok bildirilir, sonra çağrı çalışır.
    Hardware hw;
    start(hw);
    const unsigned wakes = Wire.wakes;
    Wire.resetSensor();
    run(hw, 500);
    assert(!hw.sensor && !hw.call && hw.z == 0);
    run(hw, 1000);
    assert(hw.sensor && Wire.wakes == wakes + 1);
    upright(false);
    run(hw, 1700);
    assert(hw.call);

    // Çağrı sırasında sıfırlanma: çağrı kaybolmaz, düzeltilince kapanır.
    Wire.resetSensor();
    run(hw, 1500);
    assert(hw.sensor && hw.call);
    upright(true);
    run(hw, 1700);
    assert(!hw.call);

    // Dörde kadar sıfır örnek sensörü düşürmez.
    Wire.power = 0x40;
    run(hw, 200);
    assert(hw.sensor);
    Wire.power = 0;
    run(hw, 200);
    assert(hw.sensor && Wire.wakes == wakes + 2);

    // Sürekli sıfır okuyan sensör saniyede en çok bir kez yeniden başlatılır.
    const unsigned before = Wire.wakes;
    Wire.axis[2] = 0;
    run(hw, 10000);
    assert(!hw.call && Wire.wakes - before <= 10);
    upright(true);
    run(hw, 2000);
    assert(hw.sensor && hw.z > 0.9f);
}

static void sensorLost() {
    Hardware hw;
    start(hw);
    Wire.present = false;
    run(hw, 3000);
    assert(!hw.sensor && !hw.call);
    Wire = FakeWire();
    run(hw, 1500);
    assert(hw.sensor);
    upright(false);
    run(hw, 1700);
    assert(hw.call);
}

// Kısa sensör arızası bildirim aralığının neresine denk gelirse gelsin görülür.
static void sensorReport() {
    for (uint32_t offset = 0; offset < StatusTimer::kPeriodMs; offset += 10) {
        Hardware hw;
        StatusTimer report;
        start(hw);
        unsigned sent = 0, lost = 0, back = 0;
        auto watch = [&](uint32_t ms) {
            for (uint32_t t = 0; t < ms; t += 10) {
                run(hw, 10);
                if (!report.due(FakeBoard::now(), hw.sensor)) continue;
                ++sent;
                if (!hw.sensor) ++lost;
                else if (lost) ++back;
            }
        };
        watch(3000 + offset);
        Wire.resetSensor();
        watch(1400);                  // Yeni dönem gelmeden toparlanmış olur.
        assert(hw.sensor && lost >= 1 && back >= 1);
        sent = 0;
        watch(15000);
        assert(sent >= 9 && sent <= 11);  // Olağan durumda sıklık değişmez.
    }
}

static void deadlines() {
    const uint32_t day = 24UL * 60 * 60 * 1000;
    // Sayaç sarmasına yakın başlangıç da aynı sonucu verir.
    for (uint32_t base : {uint32_t(1000), uint32_t(0) - 2000}) {
        uint32_t until = base + 4000;
        assert(pending(until, base) && pending(until, base + 3999));
        assert(!pending(until, base + 4000) && until == 0);
        for (uint32_t d = 1; d < 49; ++d) assert(!pending(until, base + d * day));
    }
    uint32_t off = 0;
    assert(!pending(off, 0) && !pending(off, 0x80000001u));
}

int main() {
    flip();
    sensorReset();
    sensorLost();
    sensorReport();
    deadlines();
    std::puts("Hardware OK");
}
