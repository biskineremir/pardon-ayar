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

// Kayıt iki anahtara yazılır. Hangisi yazılamazsa ya da arada güç kesilirse
// açılışta son tam ayar geri gelir.
static void interrupted() {
    reset();
    Config c;
    assert(Storage().load(c));
    Storage store;
    Config live;
    assert(store.load(live));
    Config ring = live;
    assert(ring.apply("led=12;dz=4;gb=120;sp=50"));
    assert(store.save(ring));

    // İkinci yazma (cfg4) başarısız: iki yazma arasında yeniden başlatma ile aynı durum.
    Config brighter = ring;
    assert(brighter.apply("sp=200"));
    FakeNvs::failNext() = "cfg4";
    assert(!store.save(brighter));
    Config after;
    assert(Storage().load(after));
    assert(after.light.count == 12 && after.light.layout == 4 && after.power == 120 &&
           after.light.brightness == 50);

    // Aynı oturumda sonraki kayıt doğru "önceki" bilgisini taşır.
    assert(brighter.apply("gb=300"));
    FakeNvs::failNext() = "cfg4";
    assert(!store.save(brighter));
    assert(Storage().load(after) && after.power == 120 && after.light.layout == 4);
    assert(store.save(brighter));
    assert(Storage().load(after) && after.power == 300 && after.light.brightness == 200 &&
           after.light.count == 12);

    // İlk yazma (cfg5) başarısız: hiçbir şey değişmez.
    Config dimmer = brighter;
    assert(dimmer.apply("sp=10;led=16"));
    FakeNvs::failNext() = "cfg5";
    assert(!store.save(dimmer));
    assert(Storage().load(after) && after.light.brightness == 200 && after.light.count == 12);

    // Yarım kalan kayıttan sonra açılan yeni oturum da doğru devam eder.
    FakeNvs::failNext() = "cfg4";
    assert(!store.save(dimmer));
    Storage reopened;
    Config again;
    assert(reopened.load(again) && again.light.count == 12 && again.power == 300);
    assert(again.apply("led=24"));
    assert(reopened.save(again));
    assert(Storage().load(after) && after.light.count == 24 && after.light.layout == 4);

    // Halkadan çubuğa geçiş yarıda kalırsa halka korunur.
    Config bars = again;
    assert(bars.apply("led=32;dz=3"));
    FakeNvs::failNext() = "cfg4";
    assert(!reopened.save(bars));
    assert(Storage().load(after) && after.light.layout == 4 && after.light.count == 24);

    // rc5'in bilerek yaptığı değişiklik (cfg4 başka bir içerikle) yine korunur.
    assert(reopened.save(again));
    FakeNvs::data()["cfg4"][offsetof(Config, light) + offsetof(LightConfig, brightness)] = 77;
    assert(Storage().load(after) && after.light.layout == 0 && after.light.count == 24 &&
           after.light.brightness == 77 && after.power == 240);
}

static size_t writes(const char* key) { return FakeNvs::writes()[key]; }

// Yalnız ek ayar değişince cfg4 baytları aynı kalır. Kayıt tek yazmayla
// tamamlanır ve bildirilen sonuç açılışta görülen ayarla aynıdır.
static void extraOnly() {
    reset();
    Storage store;
    Config c, after;
    assert(store.load(c));
    assert(FakeNvs::data().count("cfg4") && FakeNvs::data().count("cfg5"));  // İlk kayıt ikisini de yazar.
    assert(c.apply("led=16;dz=0"));
    assert(store.save(c));

    // Güç sınırı, çubuk 16 → halka 16 ve halka 16 → 12 aynı cfg4'ü üretir.
    for (const char* change : {"gb=120", "gb=300", "dz=4", "led=12", "dz=5"}) {
        Config next = c;
        assert(next.apply(change));

        FakeNvs::failNext() = "cfg5";      // Yazılamazsa eski ayar kalır.
        assert(!store.save(next));
        assert(Storage().load(after) && after.settings() == c.settings());

        const size_t before = writes("cfg4");
        FakeNvs::failNext() = "cfg4";      // cfg4'e hiç dokunulmaz.
        const bool ok = store.save(next);
        FakeNvs::failNext().clear();
        assert(Storage().load(after));
        assert(after.settings() == (ok ? next : c).settings());
        assert(ok && writes("cfg4") == before);
        c = next;
    }

    // Sonraki ortak ayar değişikliği yarıda kalırsa son ek ayar korunur.
    Config bright = c;
    assert(bright.apply("sp=222;gb=500"));
    FakeNvs::failNext() = "cfg4";
    assert(!store.save(bright));
    assert(Storage().load(after) && after.settings() == c.settings());
}

// Eski kayıttan geçişte cfg4 henüz yoktur. İlk kayıt onu mutlaka oluşturur.
static void migration() {
    for (const char* key : {"cfg", "cfg3"}) {
        reset();
        Config old;
        const size_t size = !strcmp(key,"cfg") ? 68 : 100;
        old.schema = size == 68 ? 2 : 3;
        const unsigned char* p = reinterpret_cast<unsigned char*>(&old);
        FakeNvs::data()[key] = std::vector<unsigned char>(p, p + size);
        Storage store;
        Config c, after;
        assert(store.load(c) && !FakeNvs::data().count("cfg4"));
        Config next = c;
        assert(next.apply("gb=300"));
        FakeNvs::failNext() = "cfg4";
        assert(!store.save(next));
        assert(Storage().load(after) && after.settings() == c.settings());
        assert(store.save(next) && FakeNvs::data()["cfg4"].size() == 104);
        assert(Storage().load(after) && after.power == 300);
        assert(FakeNvs::data()[key].size() == size);  // Geri dönüş kaydı durur.
    }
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
    FakeNvs::data()["cfg5"][4] = 9;       // Geçersiz düzen (current.layout)
    FakeNvs::data()["cfg5"][12] = 9;      // Geçersiz düzen (previous.layout)
    Config broken;
    assert(Storage().load(broken) && broken.light.layout == 0 && broken.light.count == 16);

    // Çubuk düzeninde güç sınırı da saklanır.
    Config bars = c;
    assert(bars.apply("gb=300"));
    assert(store.save(bars));
    Config barsBack;
    assert(Storage().load(barsBack) && barsBack.power == 300 && barsBack.light.count == 32);

    interrupted();

    // cfg3'ten geçişte cfg5 kullanılmaz.
    reset();
    Config v3 = c;
    v3.schema = 3;
    FakeNvs::data()["cfg3"] = std::vector<unsigned char>(
        reinterpret_cast<unsigned char*>(&v3), reinterpret_cast<unsigned char*>(&v3) + 100);
    ConfigExtra stray;
    stray.current.layout = 4; stray.current.count = 12;
    FakeNvs::data()["cfg5"] = std::vector<unsigned char>(
        reinterpret_cast<unsigned char*>(&stray), reinterpret_cast<unsigned char*>(&stray) + sizeof(stray));
    Config migrated;
    assert(Storage().load(migrated) && migrated.light.layout == 3 && migrated.light.count == 32);
}

// rc5'in yaptığı kayıt: cfg4'ü ortak alanlarla yazar, cfg5'i bilmez.
static void oldEdit(const char* change) {
    Config c;
    memcpy(static_cast<void*>(&c), FakeNvs::data()["cfg4"].data(), 104);
    assert(c.apply(change));
    const unsigned char* p = reinterpret_cast<unsigned char*>(&c);
    FakeNvs::data()["cfg4"] = std::vector<unsigned char>(p, p + 104);
}

// rc5'te yapılan değişiklik, cfg4'ü bir önceki halka ayarının karşılığına
// rastgele eşitlese bile eski düzeni ve güç sınırını geri getirmez.
static void downgrade() {
    reset();
    Storage store;
    Config c, after;
    assert(store.load(c));
    assert(c.apply("led=12;dz=4;gb=120;sp=50") && store.save(c));
    const Config ring = c;
    assert(c.apply("led=16;dz=0;gb=240;sp=100") && store.save(c));
    oldEdit("sp=50");
    assert(Storage().load(after));
    assert(after.light.layout == 0 && after.light.count == 16 && after.power == 240 &&
           after.light.brightness == 50);

    // Yarım kalan kayıttan sonra rc6 bir kez açıldıysa, yazılamamış ayar da geri gelmez.
    Storage again;
    assert(again.load(c) && c.apply("sp=100") && again.save(c));
    FakeNvs::failNext() = "cfg4";
    assert(!again.save(ring));
    assert(Storage().load(after) && after.light.layout == 0 && after.light.brightness == 100);
    oldEdit("sp=50");
    assert(Storage().load(after) && after.light.layout == 0 && after.power == 240);

    // Temizlik yazması başarısız olursa kayıt yine tamamdır, sonraki açılış temizler.
    Storage third;
    assert(third.load(c));
    FakeNvs::failNext() = "cfg5";
    FakeNvs::skip() = 1;
    assert(third.save(ring) && FakeNvs::failNext().empty());
    assert(Storage().load(after) && after.settings() == ring.settings());

    // Ek ayar değişmeyen olağan kayıtta fazladan yazma yoktur.
    Config dim = ring;
    assert(dim.apply("sp=60"));
    const size_t before = writes("cfg5");
    assert(third.save(dim) && writes("cfg5") == before + 1);
}

// Kayıt, yarım kalan kayıt, yeniden açılış ve rc5 değişikliğini karışık sırada dene.
// rc5 değişikliğinden sonra ek ayar ya varsayılana döner ya da son kayıttaki
// haliyle kalır. Daha eski bir ek ayar hiçbir sırada geri gelmez.
static void sequences() {
    reset();
    uint32_t seed = 1;
    auto pick = [&](unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; };
    const char* changes[] = {"sp=50", "sp=100", "gb=120", "gb=240", "led=12;dz=4", "led=16;dz=4",
                             "led=16;dz=0", "led=24;dz=5", "led=32;dz=3"};
    const char* oldChanges[] = {"sp=50", "sp=100", "led=16;dz=0", "led=24", "led=32;dz=3"};
    Storage store;
    Config live, after;
    assert(store.load(live));
    for (unsigned i = 0; i < 20000; ++i) {
        if (pick(5)) {
            Config next = live;
            if (!next.apply(changes[pick(9)])) continue;
            const unsigned fail = pick(3);
            FakeNvs::failNext() = fail == 1 ? "cfg4" : fail == 2 ? "cfg5" : "";
            const bool ok = store.save(next);
            FakeNvs::failNext().clear();
            if (ok) live = next;
        } else {
            const std::vector<unsigned char> disk = FakeNvs::data()["cfg4"];
            oldEdit(oldChanges[pick(5)]);
            if (disk != FakeNvs::data()["cfg4"]) {
                Config common;
                memcpy(static_cast<void*>(&common), FakeNvs::data()["cfg4"].data(), 104);
                store = Storage();
                assert(store.load(after));
                Config kept = common;
                kept.light.layout = live.light.layout;
                kept.light.count = live.light.count;
                kept.power = live.power;
                assert(after.settings() == common.settings() || after.settings() == kept.settings());
                live = after;
            }
        }
        store = Storage();
        assert(store.load(after) && after.settings() == live.settings());
    }
}

int main() {
    fields();
    storage();
    extraOnly();
    migration();
    downgrade();
    sequences();
    std::puts("Config OK");
}
