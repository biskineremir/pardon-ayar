// Ayar metni ve NVS kaydı: halka düzeni, güç sınırı ve eski sürüme dönüş.
#include "LampConfig.h"
#include <cassert>
#include <cstdio>
#include <cstring>

using namespace lamp;

static void reset() { FakeNvs::data().clear(); }

// rc5 ve öncesinin cfg4 için yaptığı denetim.
static bool oldFirmwareAccepts() {
    const auto& v = FakeNvs::data()["cfg4"];
    if (v.size() != 104) return false;
    Config c;
    memcpy(static_cast<void*>(&c), v.data(), 104);
    return c.schema == 4 && c.light.count && c.light.count <= 64 && c.light.count % 8 == 0 &&
           c.light.layout <= 3;
}

static void fields() {
    Config c;
    assert(c.valid() && c.light.count == 32 && c.light.layout == 3 && c.power == 240);
    assert(c.budget() == 32u * 96u);

    Config n = c;
    assert(!n.apply("led=12"));           // Çubukta 12 yok.
    n = c;
    assert(!n.apply("dz=4"));             // 32 LED halka olamaz.
    n = c;
    assert(n.apply("led=12;dz=4") && n.light.count == 12 && n.light.layout == 4);
    assert(n.apply("dz=4;led=24"));       // Sıra önemli değil.
    assert(!n.apply("led=28"));           // Halkada en çok 24.
    assert(!n.apply("led=10"));           // 4'ün katı değil.
    assert(n.apply("led=20;dz=5") && n.light.layout == 5);
    assert(n.apply("led=16;dz=3"));       // Çubuğa geri dönüş.
    assert(!n.apply("dz=6"));
    n = c;
    assert(n.apply("gb=500") && n.power == 500 && n.budget() == 6400);
    assert(!n.apply("gb=965") && !n.apply("gb=110") && !n.apply("gb=1000"));

    Config big = c;
    assert(big.apply("ad=12345678901234567890;wb=" "646464646464646464646464646464646464646464646464"
                     ";bt=1414141414141414;px=40646464;gb=960;gec=1800;onay=5000"));
    const String text = big.settings();
    assert(text.length() <= 240);
    assert(strstr(text.c_str(), ";gb=960"));
}

static void storage() {
    reset();
    Storage store;
    Config c;
    assert(store.load(c));                // Boş NVS, varsayılan kaydedilir.
    assert(oldFirmwareAccepts());

    Config ring = c;
    assert(ring.apply("led=12;dz=4;gb=400;sp=90"));
    assert(store.save(ring));
    assert(oldFirmwareAccepts());         // rc5'e dönülürse açılış durmaz.
    {
        Config old;
        memcpy(static_cast<void*>(&old), FakeNvs::data()["cfg4"].data(), 104);
        assert(old.light.count == 16 && old.light.layout == 0 && old.light.brightness == 90);
    }
    Config back;
    assert(Storage().load(back));
    assert(back.light.count == 12 && back.light.layout == 4 && back.power == 400 &&
           back.light.brightness == 90);

    // Eski sürüm cfg4'ü değiştirirse halka eki yok sayılır, ortak ayar kalır.
    FakeNvs::data()["cfg4"][offsetof(Config, light) + offsetof(LightConfig, brightness)] = 30;
    Config edited;
    assert(Storage().load(edited));
    assert(edited.light.count == 16 && edited.light.layout == 0 && edited.power == 240 &&
           edited.light.brightness == 30);

    // Bozuk ek kayıt ortak ayarı bozmaz.
    assert(store.save(ring));
    FakeNvs::data()["cfg5"][1] = 9;       // Geçersiz düzen
    Config broken;
    assert(Storage().load(broken) && broken.light.layout == 0 && broken.light.count == 16);

    // Çubuk düzeninde güç sınırı da saklanır.
    Config bars = c;
    assert(bars.apply("gb=300"));
    assert(store.save(bars));
    Config barsBack;
    assert(Storage().load(barsBack) && barsBack.power == 300 && barsBack.light.count == 32);

    // cfg3'ten geçişte cfg5 kullanılmaz.
    reset();
    Config v3 = c;
    v3.schema = 3;
    FakeNvs::data()["cfg3"] = std::vector<unsigned char>(
        reinterpret_cast<unsigned char*>(&v3), reinterpret_cast<unsigned char*>(&v3) + 100);
    ConfigExtra stray;
    stray.layout = 4; stray.count = 12;
    FakeNvs::data()["cfg5"] = std::vector<unsigned char>(
        reinterpret_cast<unsigned char*>(&stray), reinterpret_cast<unsigned char*>(&stray) + sizeof(stray));
    Config migrated;
    assert(Storage().load(migrated) && migrated.light.layout == 3 && migrated.light.count == 32);
}

int main() {
    fields();
    storage();
    std::puts("Config OK");
}
