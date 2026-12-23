#pragma once
#include "Hardware.h"
#include "LightFrame.h"
#include "BarBalance.h"
#include "Version.h"
#include "LocalPin.h"
#include <Arduino.h>
#include <Preferences.h>

namespace lamp {
struct Config {
    uint32_t schema = 4;
    // Dört çubuklu prototipte veri girişi 1 ve 4'te üstte, 2 ve 3'te altta.
    LightConfig light{{255,98,17},60,96,32,0,5,3,0x09};
    uint16_t confirmMs = 1500, fastSeconds = 180;
    uint8_t sound = 0, measure = 0;
    char name[21] = "Masa 1";
    char pin[9] = LAMP_INITIAL_PIN;
    uint8_t diffusion = 0; // Eski kayıtta hizalama için ayrılmış iki baytın ilki.
    float batteryFactor = 1.0f;
    Vector axis{0,0,1};
    BarBalance balance;

    String settings() const {
        char buffer[241]; // En uzun yanıt 222 bayt. GATT sınırı 240 bayt.
        char wb[BarBalance::hexLength+1];
        char bt[BarBalance::tintLength+1];
        char px[BarBalance::pixelLength+1];
        BarBalance::format(balance.gain,wb);
        BarBalance::format(balance.blueToGreen,bt);
        BarBalance::format(balance.pixel,px);
        snprintf(buffer, sizeof(buffer),
            "sr=%u;sg=%u;sb=%u;sp=%u;kp=%u;ses=%u;onay=%u;gec=%u;led=%u;po=%u;ef=%u;eh=%u;dz=%u;ym=%u;df=%u;ad=%s;fw=%s;wb=%s;bt=%s;px=%s",
            light.color.r,light.color.g,light.color.b,light.brightness,light.callBrightness,
            sound,confirmMs,fastSeconds,light.count,measure,light.effect,light.speed,light.layout,light.reversed,diffusion,name,LAMP_VERSION,wb,bt,px);
        return String(buffer);
    }

    bool apply(const String& text) {
        if (!text.length() || text.endsWith(";")) return false;
        for (unsigned start=0; start<text.length();) {
            const int end = text.indexOf(';', start);
            const String part = text.substring(start, end < 0 ? text.length() : unsigned(end));
            const int split = part.indexOf('=');
            if (split < 1 || !field(part.substring(0,split),part.substring(split+1))) return false;
            if (end < 0) break;
            start = end+1;
        }
        return true;
    }

    bool field(const String& key, const String& val) {
        if (!val.length()) return false;
        if (key == "wb") return balance.parseGains(val.c_str(),val.length());
        if (key == "bt") return balance.parseTint(val.c_str(),val.length());
        if (key == "px") return balance.parsePixel(val.c_str(),val.length());
        if (key == "ad") {
            if (val.length() > 20 || val.indexOf('=') >= 0) return false;
            for (unsigned i=0; i<val.length(); ++i) if (uint8_t(val[i]) < 32) return false;
            val.toCharArray(name,sizeof(name));
            return true;
        }
        if (val.length()>8) return false;
        for (unsigned i=0; i<val.length(); ++i) if (!isDigit(val[i])) return false;
        const long v = val.toInt();
        if (key == "pin" && val.length()>=4) val.toCharArray(pin,sizeof(pin));
        else if (key == "sr" && v<=255) light.color.r=v;
        else if (key == "sg" && v<=255) light.color.g=v;
        else if (key == "sb" && v<=255) light.color.b=v;
        else if (key == "sp" && v<=255) light.brightness=v;
        else if (key == "kp" && v>=10 && v<=255) light.callBrightness=v;
        else if (key == "led" && v>=8 && v<=64 && v%8==0) light.count=v;
        else if (key == "ef" && v<=6) light.effect=v;
        else if (key == "eh" && v>=1 && v<=10) light.speed=v;
        else if (key == "dz" && v<=3) light.layout=v;
        else if (key == "ym" && v<=255) light.reversed=v;
        else if (key == "df" && v<=100) diffusion=v;
        else if (key == "onay" && v>=500 && v<=5000 && v%100==0) confirmMs=v;
        else if (key == "gec" && v>=30 && v<=1800 && v%30==0) fastSeconds=v;
        else if (key == "ses" && v<=1) sound=v;
        else if (key == "po" && v<=1) measure=v;
        else return false;
        return true;
    }
};

// Geri dönüş için cfg ve cfg3 korunur. Tüm yeni ayarlar cfg4'e yazılır.
class Storage {
    Preferences nvs;
public:
    bool load(Config& c) {
        if (!nvs.begin("pardon_v5",false)) return false;
        constexpr size_t v2 = offsetof(Config,balance);
        constexpr size_t v3 = v2 + offsetof(BarBalance,pixel);
        static_assert(offsetof(Config,batteryFactor)==52 && v2==68 && v3==100 &&
                      sizeof(Config)==104, "NVS layout");
        const char* key = "cfg4";
        size_t size = sizeof(c);
        if (!nvs.isKey(key)) {
            if (nvs.isKey("cfg3")) { key="cfg3"; size=v3; }
            else if (nvs.isKey("cfg")) { key="cfg"; size=v2; }
            else return save(c);
        }
        // Eksik ya da bozuk yeni kayıtta eski PIN'e sessizce dönme.
        if (nvs.getBytesLength(key)!=size || nvs.getBytes(key,&c,size)!=size) return false;
        if (size==v2) {
            if (c.schema!=1 && c.schema!=2) return false;
            if (c.schema==1) c.diffusion=0;
            c.balance=BarBalance{};
            c.schema=4;
        } else if (size==v3) {
            if (c.schema!=3) return false;
            const BarBalance neutral;
            memcpy(c.balance.pixel,neutral.pixel,sizeof(neutral.pixel));
            c.schema=4;
        }
        return c.schema==4 && c.balance.valid() && c.diffusion<=100 && c.pin[8]==0 && c.name[20]==0 && c.light.count &&
               c.light.count<=64 && c.light.count%8==0 && c.light.layout<=3;
    }
    bool save(const Config& c) { return nvs.putBytes("cfg4",&c,sizeof(c)) == sizeof(c); }
};
} // namespace lamp
