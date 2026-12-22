#include <Arduino.h>
#include <NimBLEDevice.h>
#include <esp_sleep.h>
#include <esp_task_wdt.h>
#include <atomic>
#include "Deadline.h"
#include "LampConfig.h"
#include "LampOta.h"
#include "StatusTimer.h"
#include "StripFrame.h"

#if CONFIG_APP_ROLLBACK_ENABLE
// Arduino'nun setup öncesi koşulsuz onayını ertele.
extern "C" bool verifyRollbackLater() { return true; }
#endif

static bool firstBoot() {
    esp_ota_img_states_t state;
    const auto* p=esp_ota_get_running_partition();
    return p && esp_ota_get_state_partition(p,&state)==ESP_OK && state==ESP_OTA_IMG_PENDING_VERIFY;
}

[[noreturn]] static void bootFailed(const char* stage) {
    Serial.println(stage);
    if (firstBoot() && esp_ota_check_rollback_is_possible())
        esp_ota_mark_app_invalid_rollback_and_reboot();
    for (;;) delay(1000);
}

namespace lamp {
bool stripBegin();
bool stripSend(const Rgb*, uint8_t, unsigned budget = kBudget);
namespace {
constexpr char serviceId[] = "7a6b0001-5c1e-4b8e-9f3a-2d1c0e7f9a10";
constexpr char settingId[] = "7a6b0002-5c1e-4b8e-9f3a-2d1c0e7f9a10";
constexpr char statusId[]  = "7a6b0003-5c1e-4b8e-9f3a-2d1c0e7f9a10";
constexpr char commandId[] = "7a6b0004-5c1e-4b8e-9f3a-2d1c0e7f9a10";
constexpr char updateId[]  = "7a6b0005-5c1e-4b8e-9f3a-2d1c0e7f9a10";
constexpr uint16_t none = BLE_HS_CONN_HANDLE_NONE;

Config cfg;
Storage store;
Hardware hw;
LampOta ota;
NimBLECharacteristic *settings, *status, *commands, *update;
NimBLEAdvertising* advertising;
std::atomic<uint16_t> peer{none};
std::atomic<uint32_t> epoch{1};
std::atomic<bool> authorized{false};
QueueHandle_t inbox;
uint32_t session = 1;
float batteryV = 0;
bool asleep = false, needsAdvertising = true;
uint32_t visibleSince = 0, specialUntil = 0, restartAt = 0;
uint32_t balanceUntil = 0;
uint8_t balanceTest = 0;
Mode special = Mode::Normal;
uint8_t failures = 0;
uint32_t blockedUntil = 0;

// BLE geri çağrıları yalnızca veriyi kopyalar. Flash, I²C ve Wi-Fi tek görevde çalışır.
struct Packet {
    uint32_t session;
    NimBLECharacteristic* target;
    uint16_t length;
    uint8_t bytes[512];
};
class Events final : public NimBLEServerCallbacks, public NimBLECharacteristicCallbacks {
    void onConnect(NimBLEServer* server, NimBLEConnInfo& info) override {
        uint16_t idle = none;
        if (!peer.compare_exchange_strong(idle, info.getConnHandle())) {
            server->disconnect(info.getConnHandle());
            return;
        }
        authorized = false;
    }
    void onDisconnect(NimBLEServer*, NimBLEConnInfo& info, int) override {
        if (peer != info.getConnHandle()) return;
        authorized = false;
        epoch++;
        peer = none;
    }
    void onWrite(NimBLECharacteristic* ch, NimBLEConnInfo& info) override {
        if (peer != info.getConnHandle()) return;
        const auto value = ch->getValue();
        Packet msg{};
        msg.session = epoch.load();
        msg.target = ch;
        msg.length = value.size();
        if (ch == settings || ch == commands) ch->setValue("");
        if (msg.length && msg.length <= sizeof(msg.bytes)) {
            memcpy(msg.bytes,value.data(),msg.length);
            if (xQueueSend(inbox,&msg,pdMS_TO_TICKS(150)) == pdTRUE) return;
        }
        NimBLEDevice::getServer()->disconnect(info.getConnHandle());
    }
    void onRead(NimBLECharacteristic* ch, NimBLEConnInfo& info) override {
        if (ch != settings) return;
        if (peer != info.getConnHandle() || !authorized) ch->setValue("");
        else {
            xSemaphoreTake(lock,portMAX_DELAY);
            ch->setValue(snapshot.c_str());
            xSemaphoreGive(lock);
        }
    }
public:
    SemaphoreHandle_t lock = nullptr;
    String snapshot;
    void refresh() {
        xSemaphoreTake(lock,portMAX_DELAY);
        snapshot = cfg.settings();
        xSemaphoreGive(lock);
    }
} events;

void advertise(uint32_t now) {
    if (peer != none) return;
    const bool visible = asleep || hw.station || now-visibleSince<15UL*60*1000;
    if (!visible) {
        if (advertising->isAdvertising()) advertising->stop();
        return;
    }
    if (needsAdvertising) {
        advertising->stop();
        const String name = String("Pardon ") + cfg.name;
        NimBLEDevice::setDeviceName(name.c_str());
        NimBLEAdvertisementData data, scan;
        data.setFlags(0x06);
        data.addServiceUUID(NimBLEUUID(serviceId));
        scan.setName(name.c_str());
        advertising->enableScanResponse(true);
        if (!advertising->setAdvertisementData(data) || !advertising->setScanResponseData(scan)) return;
        needsAdvertising = false;
    }
    if (!advertising->isAdvertising()) advertising->start();
}

bool startBle() {
    inbox = xQueueCreate(12,sizeof(Packet));
    events.lock = xSemaphoreCreateMutex();
    if (!inbox || !events.lock) return false;
    events.refresh();
    if (!NimBLEDevice::init("Pardon")) return false;
    NimBLEDevice::setMTU(517);
    auto* server = NimBLEDevice::createServer();
    if (!server) return false;
    server->setCallbacks(&events,false);
    server->advertiseOnDisconnect(false);
    auto* service = server->createService(serviceId);
    if (!service) return false;
    settings = service->createCharacteristic(settingId,NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::WRITE,240);
    status = service->createCharacteristic(statusId,NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY,150);
    commands = service->createCharacteristic(commandId,NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::NOTIFY,128);
    update = service->createCharacteristic(updateId,NIMBLE_PROPERTY::WRITE,512);
    if (!settings || !commands || !update || !status) return false;
    settings->setCallbacks(&events);
    commands->setCallbacks(&events);
    update->setCallbacks(&events);
    if (!server->start()) return false;
    advertising = NimBLEDevice::getAdvertising();
    visibleSince = millis();
    return advertising!=nullptr;
}

void state(bool send) {
    const char* mode = asleep ? "KAPALI" : hw.station ? "ISTASYON" : hw.call ? "CAGRI" : "NORMAL";
    char text[150];
    snprintf(text,sizeof(text),"pil=%.2f;mod=%s;ist=%d;z=%.2f;ota=%u/%u;wifi=%d;rst=%d;sensor=%d;fw=" LAMP_VERSION,
        batteryV,mode,hw.station,hw.z,unsigned(ota.received()),unsigned(ota.total()),ota.wifi(),int(esp_reset_reason()),hw.sensor);
    status->setValue(text);
    if (send && authorized && peer != none) status->notify(peer.load());
}

String commit(const Config& candidate) {
    if (!store.save(candidate)) return "HATA:KAYIT";
    needsAdvertising |= strcmp(candidate.name,cfg.name)!=0;
    cfg = candidate;
    hw.axis = cfg.axis;
    batteryV = cfg.measure ? hw.battery() * cfg.batteryFactor : 0;
    events.refresh();
    return "OK:AYAR";
}
void showMode(Mode mode, uint32_t ms) {
    special=mode;
    specialUntil=millis()+ms;
}
String command(const Packet& msg) {
    const uint32_t now=millis();
    if (msg.target == update) {
        if (!authorized) return "HATA:ONCE PIN";
        return ota.write(msg.bytes,msg.length) ? String() : ota.error();
    }
    if (memchr(msg.bytes,0,msg.length)) return "HATA:VERI";
    const String cmd(reinterpret_cast<const char*>(msg.bytes), msg.length);
    if (msg.target == commands && cmd.startsWith("PIN:")) {
        if (pending(blockedUntil,now)) return "HATA:BEKLE";
        authorized = false;
        if (cmd.substring(4)!=cfg.pin) {
            if (++failures>=5) { blockedUntil=now+30000; failures=0; }
            return "HATA:PIN";
        }
        failures=0;
        blockedUntil=0;
        authorized=true;
        return "OK:PIN";
    }
    if (!authorized) return "HATA:ONCE PIN";
    if (msg.target == commands && (cmd=="OTA_IPTAL" || cmd=="OTA_BITIR")) return ota.command(cmd);
    if (ota.busy()) return "HATA:OTA_MESGUL";
    if (msg.target==settings) {
        Config next=cfg;
        if (!next.apply(cmd)) return "HATA:AYAR";
        return commit(next);
    }
    // İstasyonsuz ve ölçüm devresiz kurulum. Yalnızca doğrulanmış oturumdan
    // tek aktarım için gelen açık harici besleme beyanını kullan. Ölçülen
    // düşük pil hiçbir zaman bu yola giremez.
    if (cmd.startsWith("OTA_HARICI:") && msg.target==commands) {
        if (cfg.measure) return "HATA:GUC";
        return ota.command(String("OTA:")+cmd.substring(11));
    }
    if (cmd.startsWith("OTA:") || cmd=="WIFI" || cmd=="WIFI_KAPAT") {
        if (cmd.startsWith("OTA:") && !hw.station && (batteryV<3.60f || !cfg.measure))
            return "HATA:PIL DUSUK";
        return ota.command(cmd);
    }
    if (cmd=="VARSAYILAN") {
        Config next;
        memcpy(next.pin,cfg.pin,sizeof(next.pin));
        memcpy(next.name,cfg.name,sizeof(next.name));
        next.axis=cfg.axis;
        next.batteryFactor=cfg.batteryFactor;
        // LED sayısı, düzen, çubuk yönleri ve güç sınırı donanıma aittir.
        next.light.count=cfg.light.count;
        next.light.layout=cfg.light.layout;
        next.light.reversed=cfg.light.reversed;
        next.power=cfg.power;
        return commit(next);
    }
    if (cmd.startsWith("WB_")) {
        if (asleep || hw.station || hw.call || pending(specialUntil,now)) return "HATA:AYAR";
        if (cmd=="WB_NOTR") balanceTest=kNeutralWhite;
        else if (cmd=="WB_BEYAZ") balanceTest=kBalancedWhite;
        else if (cmd=="WB_HAM") balanceTest=kRawBlue;
        else if (cmd=="WB_MAVI") balanceTest=kBalancedBlue;
        else if (cmd.startsWith("WB_BUL:") && cmd.length()==8 &&
                 cmd[7]>='1' && unsigned(cmd[7]-'0')<=balanceGroups(cfg.light)) balanceTest=cmd[7]-'0';
        else if (cmd.startsWith("WB_LED:")) {
            const uint8_t led=pixelTest(cmd.c_str()+7,cmd.length()-7,cfg.light.count);
            if (!led) return "HATA:AYAR";
            balanceTest=led;
        } else return "HATA:AYAR";
        balanceUntil=now+3000;
        if (balanceTest>kPixelOffset) return "OK:WB_LED";
        return balanceTest<=8 ? String("OK:WB_BUL") : "OK:" + cmd;
    }
    if (cmd=="DIZILIM_TEST" || cmd=="BUL") {
        if (asleep) return "HATA:LAMBA UYKUDA";
        showMode(cmd=="BUL" ? Mode::Find : Mode::LayoutTest,4000);
    } else if (cmd=="KAPAT" || cmd=="AC") {
        asleep=cmd=="KAPAT";
        specialUntil=0;
        visibleSince=now;
    } else if (cmd=="YENIDEN") restartAt=now+750;
    else if (cmd=="KALIBRE") {
        if (!hw.sensor || asleep) return "HATA:SENSOR YOK";
        Config next=cfg;
        if (!hw.calibrate(next.axis)) return "HATA:KIPIRDADI";
        if (commit(next)!="OK:AYAR") { hw.axis=cfg.axis; return "HATA:KAYIT"; }
    } else if (cmd.startsWith("PILKAL:")) {
        const String value=cmd.substring(7);
        char* end=nullptr;
        const float v=strtof(value.c_str(),&end);
        if (!value.length() || *end || !isfinite(v) || v<0) return "HATA:DEGER";
        if (!cfg.measure) return "HATA:PIL OLCULMUYOR";
        const float measured=hw.battery();
        if (v && !measured) return "HATA:PIL OLCULMUYOR";
        Config next=cfg;
        next.batteryFactor=v ? v/measured : 1.0f;
        if (next.batteryFactor<0.85f || next.batteryFactor>1.15f) return "HATA:FARK COK";
        if (commit(next)!="OK:AYAR") return "HATA:KAYIT";
        return "OK:PILKAL";
    } else return "HATA:BILINMEYEN KOMUT";
    return "OK:" + cmd;
}

void handleBle() {
    if (session != epoch) {
        session=epoch.load();
        authorized=false;
        balanceTest=0;
        ota.disconnected();
        visibleSince=millis();
    }
    Packet packet;
    if (xQueueReceive(inbox,&packet,0)!=pdTRUE || peer==none ||
        packet.session!=session || packet.session!=epoch) return;
    const String reply=command(packet);
    const uint16_t recipient=peer.load();
    if (reply.length() && epoch==session && recipient!=none) {
        commands->notify(reinterpret_cast<const uint8_t*>(reply.c_str()),reply.length(),recipient);
        state(false);
    }
}

void lights(uint32_t now) {
    static Rgb previous[64]{};
    static uint32_t sentAt=0, calledAt=0;
    static bool calling=false;
    Rgb frame[64];
    if (hw.call && !calling) calledAt=now;
    calling=hw.call;
    Mode mode=asleep ? Mode::Sleep : hw.station ? Mode::Charging : hw.call ? Mode::Call : Mode::Normal;
    if (!asleep && pending(specialUntil,now)) mode=special;
    if (mode!=Mode::Normal || ota.busy() || !pending(balanceUntil,now) ||
        balanceTest>kPixelOffset+cfg.light.count) balanceTest=0;
    LightConfig light=cfg.light;
    if (mode==Mode::Call && now-calledAt>=cfg.fastSeconds*1000UL && now%500>=250)
        light.callBrightness /= 4;
    if (ota.busy()) {
        mode=Mode::Sleep;
        render(frame,light,mode,now);
        const size_t progress=ota.total() ? ota.received()*light.count/ota.total() : 0;
        for (size_t i=0; i<progress && i<light.count; ++i) frame[i].b=24;
    } else {
        renderScene(frame,light,mode,now,cfg.diffusion,cfg.balance,balanceTest,cfg.budget());
    }
    if (now-sentAt<1000 && !memcmp(previous,frame,sizeof(frame))) return;
    if (stripSend(frame,light.count,cfg.budget())) {
        memcpy(previous,frame,sizeof(frame));
        sentAt=now;
    }
}

void checkBattery(uint32_t now) {
    static uint8_t low=0;
    static uint32_t measured=0;
    if (now-measured<30000) return;
    measured=now;
    batteryV=cfg.measure ? hw.battery()*cfg.batteryFactor : 0;
    if (hw.station || batteryV==0 || batteryV>=3.25f) { low=0; return; }
    if (low<3) ++low;
    if (low<3 || ota.busy()) return;
    Rgb off[64]{};
    stripSend(off,64);
    hw.prepareSleep();
    esp_sleep_enable_timer_wakeup(20000000ULL);
    esp_deep_sleep_start();
}
} // namespace
} // namespace lamp

using namespace lamp;
void setup() {
    Serial.begin(115200);
    // Derleme tablosu ve kartta kurulu tablo farklı olabilir. Sadece adres ve uzunluğu yaz.
    for (const auto* part : {esp_ota_get_running_partition(), esp_ota_get_next_update_partition(nullptr)}) {
        if (part) Serial.printf("APP %s offset=0x%lx size=%lu\n", part->label,
            static_cast<unsigned long>(part->address), static_cast<unsigned long>(part->size));
    }
    if (!stripBegin()) bootFailed("SPI init");
    Rgb off[64]{};
    if (!stripSend(off,64)) bootFailed("SPI output");
    if (!store.load(cfg)) bootFailed("NVS");
    hw.axis=cfg.axis;
    hw.begin();
    batteryV=cfg.measure ? hw.battery()*cfg.batteryFactor : 0;
    if (esp_sleep_get_wakeup_cause()==ESP_SLEEP_WAKEUP_TIMER && batteryV>0 && batteryV<3.45f &&
        analogReadMilliVolts(1)<=1500) {
        hw.prepareSleep();
        esp_sleep_enable_timer_wakeup(20000000ULL);
        esp_deep_sleep_start();
    }
    if (!startBle()) bootFailed("BLE init");
    state(false);
    const uint32_t since=millis();
    do {
        advertise(millis());
        if (peer!=none || advertising->isAdvertising()) break;
        delay(50);
    } while (millis()-since<3000);
    if (peer==none && !advertising->isAdvertising()) bootFailed("BLE radio");
    // C3 paketinde TWDT zaten başlatılıyor, boşta çalışan görev izlenmiyor.
    // Tek turda HTTP başlıkları (10 sn), 32 KiB veri ve flash doğrulaması olabilir.
    esp_task_wdt_config_t watchdog{};
    watchdog.timeout_ms=30000;
    watchdog.trigger_panic=true;
    if (esp_task_wdt_reconfigure(&watchdog)!=ESP_OK || esp_task_wdt_add(nullptr)!=ESP_OK)
        bootFailed("Task WDT");
    if (firstBoot() && esp_ota_mark_app_valid_cancel_rollback()!=ESP_OK) bootFailed("OTA confirm");
    Serial.println("Pardon " LAMP_VERSION " hazir");
}

void loop() {
    static uint32_t rendered=0, advertised=0;
    static StatusTimer report;
    handleBle();
    ota.tick(hw.station || (cfg.measure && batteryV>=3.60f));
    uint32_t now=millis();
    // Süre yalnız sorulduğunda sıfırlanır. PIN ve özel mod uzun süre sorulmayabilir.
    pending(blockedUntil,now);
    pending(specialUntil,now);
    if (ota.reboot() || (restartAt && !pending(restartAt,now))) ESP.restart();
    hw.tick(now,cfg.confirmMs,cfg.sound && !ota.busy(),asleep);
    if (hw.takeGesture()) { visibleSince=now; showMode(Mode::Find,1500); }
    checkBattery(now);
    if (now-rendered>=20) { rendered=now; lights(now); }
    if (report.due(now,hw.sensor)) state(true);
    if (now-advertised>=300) { advertised=now; advertise(now); }
    delay(1);
    // OTA ve KAPAT modunda da yalnızca tamamlanan tur bekçiyi besler.
    esp_task_wdt_reset();
}
