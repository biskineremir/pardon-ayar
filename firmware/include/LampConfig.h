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
    // cfg4 kaydının dışında, cfg5 ek kaydında saklanır. Eski sürümler bu
    // alanı görmez. 240, önceki sabit RGB bütçesine (32*96) karşılık gelir.
    uint16_t power = 240;

    static constexpr uint16_t kPowerDefault = 240, kPowerMin = 120, kPowerMax = 960;

    // Yaklaşık LED akımı mA cinsinden. Kanal başına tam değer ~20 mA kabul edilir.
    unsigned budget() const { return unsigned(power) * 64u / 5u; }

    bool valid() const {
        return validLight(light.count, light.layout) && power >= kPowerMin && power <= kPowerMax;
    }

    String settings() const {
        // Gerçek en uzun yanıt 229 bayt, GATT sınırı 240. Tampon, derleyicinin
        // alan genişliği üst sınırı hesabına yer bırakır.
        char buffer[256];
        char wb[BarBalance::hexLength+1];
        char bt[BarBalance::tintLength+1];
        char px[BarBalance::pixelLength+1];
        BarBalance::format(balance.gain,wb);
        BarBalance::format(balance.blueToGreen,bt);
        BarBalance::format(balance.pixel,px);
        snprintf(buffer, sizeof(buffer),
            "sr=%u;sg=%u;sb=%u;sp=%u;kp=%u;ses=%u;onay=%u;gec=%u;led=%u;po=%u;ef=%u;eh=%u;dz=%u;ym=%u;df=%u;ad=%s;fw=%s;wb=%s;bt=%s;px=%s;gb=%u",
            light.color.r,light.color.g,light.color.b,light.brightness,light.callBrightness,
            sound,confirmMs,fastSeconds,light.count,measure,light.effect,light.speed,light.layout,light.reversed,diffusion,name,LAMP_VERSION,wb,bt,px,power);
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
        // LED sayısı ve düzen birbirine bağlı. Tüm alanlar okunduktan sonra
        // birlikte doğrula: halkaya geçerken led=12;dz=4 tek yazmada gelmeli.
        return valid();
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
        else if (key == "led" && v>=8 && v<=64 && v%4==0) light.count=v;
        else if (key == "ef" && v<=6) light.effect=v;
        else if (key == "eh" && v>=1 && v<=10) light.speed=v;
        else if (key == "dz" && v<=kTwinRingLayout) light.layout=v;
        else if (key == "ym" && v<=255) light.reversed=v;
        else if (key == "df" && v<=100) diffusion=v;
        else if (key == "onay" && v>=500 && v<=5000 && v%100==0) confirmMs=v;
        else if (key == "gec" && v>=30 && v<=1800 && v%30==0) fastSeconds=v;
        else if (key == "ses" && v<=1) sound=v;
        else if (key == "po" && v<=1) measure=v;
        else if (key == "gb" && v>=kPowerMin && v<=kPowerMax && v%10==0) power=v;
        else return false;
        return true;
    }
};

// Geri dönüş için cfg ve cfg3 korunur. Ortak ayarlar cfg4'e yazılır.
// Halka düzeni ve güç bütçesi rc5 ve öncesinin tanımadığı cfg5 ek kaydındadır.
// Halka seçiliyken cfg4'e eski sürümlerin kabul ettiği çubuk karşılığı yazılır.
//
// Yazma sırası önce cfg5, sonra cfg4'tür. cfg4 değişmediyse yeniden yazılmaz. cfg5 hem yeni ek ayarları hem de
// diskteki cfg4 ile eşleşen önceki ek ayarları, her biri ilgili cfg4
// baytlarının özetiyle taşır. Açılışta:
//  - cfg4 yeni özetle eşleşirse yeni ek ayarlar,
//  - önceki özetle eşleşirse (cfg4 yazılamadan kesildi) önceki ek ayarlar,
//  - hiçbiriyle eşleşmezse (eski sürüm cfg4'ü değiştirdi) ek kayıt yok sayılır.
// NVS tek anahtarı atomik yazar. Böylece her kesintide son tam ayar kalır.
struct ExtraState {
    uint8_t layout = 0, count = 0;
    uint16_t power = Config::kPowerDefault;
    uint32_t link = 0;
};
struct ConfigExtra {
    uint8_t version = 2, reserved[3] = {};
    ExtraState current, previous;
};
static_assert(sizeof(ExtraState) == 8 && sizeof(ConfigExtra) == 20, "cfg5 layout");

class Storage {
    Preferences nvs;
    static constexpr size_t kStored = 104;  // cfg4 yalnız power alanından önceki baytlardır.
    // Diskteki cfg4 ile eşleşen ek ayarlar. Bir sonraki kayıtta "önceki" olur.
    ExtraState saved_;

    static uint32_t digest(const Config& c) {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(&c);
        uint32_t h = 2166136261u;
        for (size_t i=0; i<kStored; ++i) { h ^= p[i]; h *= 16777619u; }
        return h;
    }
    bool stored(const Config& c) {
        uint8_t disk[kStored];
        return nvs.isKey("cfg4") && nvs.getBytesLength("cfg4")==kStored &&
               nvs.getBytes("cfg4",disk,kStored)==kStored && !memcmp(disk,&c,kStored);
    }
    // Kayıt tamamlanınca önceki ek ayara gerek kalmaz. Silinmezse rc5'te yapılan
    // bir değişiklik cfg4'ü eski içeriğine eşitlediğinde o ayar geri gelirdi.
    // Ek ayarlar aynıysa yazma. Başarısız olursa sonraki açılış yeniden dener.
    void settle(ConfigExtra& e) {
        const bool same = e.previous.layout==saved_.layout && e.previous.count==saved_.count &&
                          e.previous.power==saved_.power;
        if (same && !memcmp(&e.current,&saved_,sizeof(saved_))) return;
        e.current = e.previous = saved_;
        nvs.putBytes("cfg5",&e,sizeof(e));
    }
    static bool use(Config& c, const ExtraState& e) {
        Config next = c;
        next.light.layout = e.layout;
        next.light.count = e.count;
        next.power = e.power;
        if (!next.valid()) return false;  // Geçersiz ek kayıt ortak ayarları bozmaz.
        c = next;
        return true;
    }
public:
    bool load(Config& c) {
        if (!nvs.begin("pardon_v5",false)) return false;
        constexpr size_t v2 = offsetof(Config,balance);
        constexpr size_t v3 = v2 + offsetof(BarBalance,pixel);
        static_assert(offsetof(Config,batteryFactor)==52 && v2==68 && v3==100 &&
                      offsetof(Config,power)==kStored, "NVS layout");
        const char* key = "cfg4";
        size_t size = kStored;
        if (!nvs.isKey(key)) {
            if (nvs.isKey("cfg3")) { key="cfg3"; size=v3; }
            else if (nvs.isKey("cfg")) { key="cfg"; size=v2; }
            else return save(c);
        }
        // Eksik ya da bozuk yeni kayıtta eski PIN'e sessizce dönme.
        if (nvs.getBytesLength(key)!=size || nvs.getBytes(key,&c,size)!=size) return false;
        const uint32_t loaded = size==kStored ? digest(c) : 0;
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
        c.power = Config::kPowerDefault;
        if (!(c.schema==4 && c.balance.valid() && c.diffusion<=100 && c.pin[8]==0 && c.name[20]==0 &&
              c.light.layout<=3 && c.valid())) return false;
        saved_ = ExtraState{};
        saved_.layout = c.light.layout;
        saved_.count = c.light.count;
        saved_.link = loaded;
        ConfigExtra extra;
        if (size==kStored && nvs.isKey("cfg5") && nvs.getBytesLength("cfg5")==sizeof(extra) &&
            nvs.getBytes("cfg5",&extra,sizeof(extra))==sizeof(extra) && extra.version==2) {
            const ExtraState* match = extra.current.link==loaded ? &extra.current :
                                      extra.previous.link==loaded ? &extra.previous : nullptr;
            if (match && use(c,*match)) saved_ = *match;
            settle(extra);
        }
        return true;
    }
    bool save(const Config& c) {
        Config common = c;
        if (ringLayout(c.light.layout)) {
            common.light.layout = 0;
            common.light.count = uint8_t((c.light.count + 7u) / 8u * 8u);
        }
        ConfigExtra extra;
        extra.current.layout = c.light.layout;
        extra.current.count = c.light.count;
        extra.current.power = c.power;
        extra.current.link = digest(common);
        extra.previous = saved_;
        if (nvs.putBytes("cfg5",&extra,sizeof(extra)) != sizeof(extra)) return false;
        // Yalnız ek ayar değiştiyse cfg4 aynıdır ve iki özet de eşleşir. Kayıt
        // cfg5 ile tamamlandı. Gereksiz ikinci yazma başarısız olursa yeni ayar
        // hata bildirildiği halde açılışta geçerli olurdu.
        if (!stored(common) && nvs.putBytes("cfg4",&common,kStored) != kStored) return false;
        saved_ = extra.current;
        settle(extra);
        return true;
    }
};
} // namespace lamp
