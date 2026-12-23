#include "LampOta.h"
#include "LocalDns.h"
#include "Version.h"
#include <WiFi.h>
#include <WebServer.h>
#include <esp_app_desc.h>
#include <esp_app_format.h>
#include <esp_random.h>
#include <esp_wifi.h>
#include <lwip/sockets.h>
#include <new>

namespace lamp {
namespace {
constexpr uint32_t kIdleMs = 45000;
constexpr uint32_t kWifiMs = 300000;
constexpr int kChunk = 32768;
constexpr char kProject[] = "pardon_lamba";
constexpr char kHost[] = "192.168.4.1";
constexpr char kTimeout[] = "HATA:ZAMAN_ASIMI";

bool number(const String& s, size_t& n) {
  if (!s.length() || s.length() > 10) return false;
  n = 0;
  for (size_t i = 0; i < s.length(); ++i) {
    const unsigned digit = static_cast<unsigned>(s[i] - '0');
    if (digit > 9 || n > (SIZE_MAX - digit) / 10) return false;
    n = n * 10 + digit;
  }
  return true;
}

String randomText(size_t length) {
  constexpr char symbols[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  static_assert(sizeof(symbols) == 33, "32 symbols");
  String s;
  if (!s.reserve(length)) return {};
  for (size_t i = 0; i < length; ++i) s += symbols[esp_random() & 31];
  return s;
}

bool localHost(WebServer& server) {
  return server.hostHeader() == kHost || server.hostHeader() == "192.168.4.1:80";
}

// Bu kartın DHCP sunucusu varsayılan olarak AP adresini DNS olarak dağıtır.
// Yalnızca o adrese bağlan. Wi-Fi kapanırken soket de aynı görevde kapanır.
int openDns() {
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = htons(53);
  local.sin_addr.s_addr = htonl(0xc0a80401);  // 192.168.4.1
  const int fd = lwip_socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (fd >= 0 && lwip_bind(fd, reinterpret_cast<sockaddr*>(&local), sizeof(local)) < 0) {
    lwip_close(fd);
    return -1;
  }
  return fd;
}

// Her turda en fazla bir paket. DNS trafiği BLE ve OTA'yı bekletmemeli.
void pollDns(int fd) {
  DnsPacket packet;
  sockaddr_in peer{};
  socklen_t size = sizeof(peer);
  auto* addr = reinterpret_cast<sockaddr*>(&peer);
  const auto n = lwip_recvfrom(fd, packet, sizeof(packet), MSG_DONTWAIT, addr, &size);
  if (n <= 0) return;
  const size_t length = dnsReply(packet, n);
  if (length) lwip_sendto(fd, packet, length, MSG_DONTWAIT, addr, size);
}

const char kPage[] PROGMEM = R"html(<!doctype html>
<html lang="tr"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Şefim! Lambası · Güncelleme</title>
<style>
body{margin:auto;max-width:28rem;padding:2rem 1.25rem;background:#083b34;color:#fff6df;font:17px/1.5 system-ui}
h1{font:2.4rem Georgia,serif;margin-bottom:0}input,button,progress{width:100%;font:inherit;margin:1rem 0}
button{background:#f8d791;color:#073630;border:0;font-weight:650;padding:.8rem;border-radius:.7rem}
button:disabled{opacity:.6}progress{accent-color:#f8d791}output{display:block}
</style>
<h1>Şefim! Lambası</h1>
<p>ESP32-C3 · )html" LAMP_VERSION R"html(</p>
<p id="power">@POWER@</p>
<p>Güncelleme için uygulama dosyasını (.bin) seç. İlk yükleme dosyası burada kullanılamaz.</p>
<p>Aktarım bitene kadar bu sayfayı açık tut ve lambanın bağlantısını kesme.</p>
<input id="file" type="file" aria-label="Güncelleme dosyası">
<button id="go" disabled>Yükle</button>
<progress id="bar" value="0" max="100" aria-label="Aktarım"></progress>
<output id="msg" aria-live="polite">Dosya bekleniyor.</output>
<script>
const file=document.getElementById('file'),go=document.getElementById('go'),
bar=document.getElementById('bar'),msg=document.getElementById('msg');
file.onchange=()=>{go.disabled=!file.files.length;msg.textContent=go.disabled?'Dosya bekleniyor.':'Yüklemeye hazır.';bar.value=0};
go.onclick=async()=>{
 const f=file.files[0];
 if(!f||!f.size||!/\.bin$/i.test(f.name)||/ilk[_ -]?y[uü]kleme|merged/i.test(f.name)){
   msg.textContent='Güncelleme için uygulama .bin dosyasını seç.';return;
 }
 go.disabled=file.disabled=true;bar.value=0;msg.textContent='Aktarılıyor…';
 try{
   let p=0;
   while(p<f.size){
     const end=Math.min(p+32768,f.size);
     const r=await fetch('/upload',{method:'POST',headers:{'Content-Type':'application/octet-stream',
       'X-Lamp-Session':'@SESSION@','X-Lamp-Offset':String(p),'X-Lamp-Size':String(f.size)},body:f.slice(p,end)});
     const text=await r.text();
     if(!r.ok||text!==(end===f.size?'OTA_TAMAM':'OK'))throw new Error(text);
     p=end;bar.value=Math.floor(p*100/f.size);msg.textContent='Aktarıldı %'+bar.value;
   }
   msg.textContent='Tamam! Lamba yeniden başlıyor.';
 }catch(e){
   msg.textContent='Güncelleme tamamlanamadı. Dosyayı ve Wi-Fi bağlantısını kontrol edip tekrar dene. '+e.message;
   file.disabled=go.disabled=false;
 }
};
</script></html>)html";
}  // namespace

LampOta::LampOta() = default;

LampOta::~LampOta() {
  if (writing_) esp_ota_abort(handle_);
  if (server_) closeWifi();
}

bool LampOta::reboot() const {
  return ready_ && millis() - finished_ >= 1800U;
}

bool LampOta::expired() const {
  return wifi() && millis() - apStarted_ >= kWifiMs;
}

bool LampOta::fail(const char* reason) {
  if (writing_) esp_ota_abort(handle_);
  writing_ = false;
  path_ = Path::Idle;
  received_ = total_ = 0;
  target_ = nullptr;
  error_ = reason;
  return false;
}

bool LampOta::beginTransfer(Path path, size_t size) {
  target_ = esp_ota_get_next_update_partition(nullptr);
  if (!target_) return fail("HATA:OTA_BOLUMU_YOK");
  if (size < sizeof(prefix_) + 48 || size > target_->size || size % 16)
    return fail("HATA:BOYUT");
  total_ = size;
  received_ = 0;
  error_ = "";
  path_ = path;
  lastWrite_ = millis();
  return true;
}

bool LampOta::validPrefix() const {
  esp_image_header_t header;
  esp_image_segment_header_t segment;
  esp_app_desc_t desc;
  static_assert(sizeof(header) + sizeof(segment) + sizeof(desc) == sizeof(prefix_),
                "Unexpected ESP-IDF image format");
  memcpy(&header, prefix_, sizeof(header));
  memcpy(&segment, prefix_ + sizeof(header), sizeof(segment));
  memcpy(&desc, prefix_ + sizeof(header) + sizeof(segment), sizeof(desc));
  return header.magic == ESP_IMAGE_HEADER_MAGIC && header.chip_id == ESP_CHIP_ID_ESP32C3 &&
         header.segment_count >= 1 && header.segment_count <= ESP_IMAGE_MAX_SEGMENTS &&
         header.hash_appended == 1 && segment.data_len >= sizeof(desc) &&
         segment.data_len <= total_ - sizeof(header) - sizeof(segment) &&
         desc.magic_word == ESP_APP_DESC_MAGIC_WORD &&
         memcmp(desc.project_name, kProject, sizeof(kProject)) == 0;
}

// esp_ota_end imajı doğrular. Uygulamanın sonuna eklenmiş veriyi ayrıca reddet.
bool LampOta::exactLength() const {
  size_t pos = sizeof(esp_image_header_t);
  for (unsigned i = 0; i < prefix_[1]; ++i) {
    esp_image_segment_header_t segment;
    if (sizeof(segment) > total_ - pos ||
        esp_partition_read(target_, pos, &segment, sizeof(segment)) != ESP_OK)
      return false;
    pos += sizeof(segment);
    if (segment.data_len > total_ - pos) return false;
    pos += segment.data_len;
  }
  return ((pos / 16) + 1) * 16 + 32 == total_;
}

bool LampOta::append(const uint8_t* data, size_t length) {
  if (expired() || millis() - lastWrite_ >= kIdleMs) return fail(kTimeout);
  if (!data || !length || length > total_ - received_) return fail("HATA:BOYUT");
  // BLE'nin ilk paketi başlıktan küçük olabilir. İlk silme öncesi tamamını bekle.
  if (!writing_) {
    size_t n = sizeof(prefix_) - received_;
    if (n > length) n = length;
    memcpy(prefix_ + received_, data, n);
    data += n;
    length -= n;
    received_ += n;
    if (received_ == sizeof(prefix_)) {
      if (!validPrefix()) return fail("HATA:YANLIS_IMAJ");
      if (esp_ota_begin(target_, OTA_WITH_SEQUENTIAL_WRITES, &handle_) != ESP_OK)
        return fail("HATA:OTA_BASLAT");
      writing_ = true;
      if (esp_ota_write(handle_, prefix_, sizeof(prefix_)) != ESP_OK)
        return fail("HATA:OTA_YAZMA");
    }
  }
  if (length && esp_ota_write(handle_, data, length) != ESP_OK) return fail("HATA:OTA_YAZMA");
  received_ += length;
  lastWrite_ = millis();
  return true;
}

bool LampOta::write(const uint8_t* data, size_t length) {
  if (path_ != Path::Ble) {
    if (!error_.length()) error_ = "HATA:OTA_YOK";
    return false;
  }
  return append(data, length);
}

bool LampOta::finish() {
  if (expired() || millis() - lastWrite_ >= kIdleMs) return fail(kTimeout);
  if (!writing_ || received_ != total_) return fail("HATA:EKSIK_DOSYA");
  // esp_ota_end hata durumunda da tanıtıcıyı serbest bırakır.
  writing_ = false;
  if (esp_ota_end(handle_) != ESP_OK || !exactLength()) return fail("HATA:IMAJ_DOGRULAMA");
  if (esp_ota_set_boot_partition(target_) != ESP_OK) return fail("HATA:OTA_SECIM");
  path_ = Path::Idle;
  ready_ = true;
  finished_ = millis();
  return true;
}

String LampOta::command(const String& cmd) {
  if (ready_) return "HATA:YENIDEN_BASLIYOR";
  if (cmd == "OTA_IPTAL") {
    if (path_ == Path::Wifi) return "HATA:WIFI_AKTIF";
    fail("");
    return "OK:OTA_IPTAL";
  }
  if (cmd == "OTA_BITIR") {
    if (path_ != Path::Ble) return error_.length() ? error_ : String("HATA:OTA_YOK");
    return finish() ? String("OTA_TAMAM") : error_;
  }
  if (cmd == "WIFI_KAPAT") {
    if (wifi()) closeWifi();
    return "OK:WIFI_KAPAT";
  }
  if (busy()) return "HATA:OTA_MESGUL";
  if (cmd == "WIFI") return openWifi();
  if (cmd.startsWith("OTA:")) {
    if (wifi()) return "HATA:WIFI_AKTIF";
    size_t size;
    if (!number(cmd.substring(4), size)) return "HATA:BOYUT";
    return beginTransfer(Path::Ble, size) ? String("OTA_HAZIR") : error_;
  }
  return "HATA:KOMUT";
}

void LampOta::disconnected() {
  if (path_ == Path::Ble) fail("HATA:BLE_KOPTU");
}

void LampOta::tick(bool powered) {
  powered_ = powered;
  if (path_ != Path::Idle && millis() - lastWrite_ >= kIdleMs) fail(kTimeout);
  if (expired()) closeWifi();
  if (server_ && !ready_) {
    pollDns(dns_);
    server_->handleClient();
  }
}

String LampOta::openWifi() {
  if (expired()) closeWifi();
  if (!server_) {
    WiFi.persistent(false);
    ssid_ = "Pardon-" + randomText(6);
    password_ = randomText(20);
    session_ = randomText(24);
    // ESP-IDF güç sınırını ancak esp_wifi_start() sonrasında kabul eder.
    // AP olayını beklemeden, ilk geçerli anda uygula ve hatada ağı kapat.
    if (ssid_.length() != 13 || password_.length() != 20 || session_.length() != 24 ||
        !WiFi.mode(WIFI_AP) || esp_wifi_set_max_tx_power(WIFI_POWER_8_5dBm) != ESP_OK ||
        !WiFi.softAP(ssid_.c_str(), password_.c_str(), 1, 0, 1) ||
        WiFi.softAPIP().toString() != kHost || (dns_ = openDns()) < 0) {
      closeWifi();
      return "HATA:WIFI_ACILAMADI";
    }
    server_.reset(new (std::nothrow) WebServer(80));
    if (!server_) {
      closeWifi();
      return "HATA:BELLEK";
    }
    apStarted_ = millis();
    const char* keys[] = {"X-Lamp-Session", "X-Lamp-Offset", "X-Lamp-Size"};
    server_->collectHeaders(keys, 3);
    server_->on("/", HTTP_GET, [this]() {
      const String host = server_->hostHeader();
      if (!expired() && (host.equalsIgnoreCase("pardon.home.arpa") ||
                         host.equalsIgnoreCase("pardon.home.arpa:80"))) {
        // Oturum ve yükleme yalnızca sayısal adreste kalsın.
        server_->sendHeader("Location", "http://192.168.4.1/");
        server_->send(302, "text/plain", "");
        return;
      }
      if (!localHost(*server_) || expired()) {
        server_->send(403, "text/plain", "HATA:ERISIM");
        return;
      }
      String page(kPage);
      page.replace("@SESSION@", session_);
      page.replace("@POWER@", powered_ ? "" : "Güncelleme için lambayı şarj istasyonuna yerleştir.");
      server_->sendHeader("Cache-Control", "no-store");
      server_->sendHeader("X-Frame-Options", "DENY");
      server_->send(200, "text/html; charset=utf-8", page);
    });
    server_->on("/upload", HTTP_POST, [this]() { uploadReply(); }, [this]() { uploadChunk(); });
    server_->begin();
  }
  return "WIFI:" + ssid_ + "|" + password_ + "|http://" + kHost;
}

void LampOta::closeWifi() {
  if (path_ == Path::Wifi) fail("HATA:WIFI_KAPANDI");
  if (server_) server_->stop();
  server_.reset();
  if (dns_ >= 0) lwip_close(dns_);
  dns_ = -1;
  // softAPdisconnect() içindeki AP.clear(), başarısız başlangıçta AP'yi tekrar açabilir.
  WiFi.mode(WIFI_OFF);
  password_ = session_ = ssid_ = "";
}

// Safari küçük, sıralı POST istekleri gönderir. Her isteğin arasında ana döngü çalışır.
void LampOta::uploadChunk() {
  if (!server_->hasRaw()) return;
  auto& raw = server_->raw();
  if (raw.status == RAW_START) {
    requestOk_ = false;
    if (!powered_) { fail("HATA:PIL DUSUK"); return; }
    if (!localHost(*server_) || server_->header("X-Lamp-Session") != session_ || expired() || ready_) return;
    size_t offset, size;
    const int length = server_->clientContentLength();
    if (!number(server_->header("X-Lamp-Offset"), offset) ||
        !number(server_->header("X-Lamp-Size"), size) ||
        length <= 0 || length > kChunk || offset >= size || size_t(length) > size - offset) {
      if (path_ == Path::Wifi) fail("HATA:PARCA");
      return;
    }
    if (offset == 0) {
      if (path_ == Path::Wifi) fail("");
      if (path_ != Path::Idle || !beginTransfer(Path::Wifi, size)) return;
    }
    requestOk_ = path_ == Path::Wifi && received_ == offset && total_ == size;
    if (!requestOk_ && path_ == Path::Wifi) fail("HATA:PARCA_SIRASI");
  } else if (requestOk_ && raw.status == RAW_WRITE) {
    requestOk_ = append(raw.buf, raw.currentSize);
  } else if (requestOk_ && raw.status == RAW_ABORTED) {
    requestOk_ = fail("HATA:WIFI_KOPTU");
  }
}

void LampOta::uploadReply() {
  const bool valid = server_->hasRaw() && server_->raw().status == RAW_END &&
                     requestOk_ && path_ == Path::Wifi;
  requestOk_ = false;
  if (valid && received_ < total_) {
    server_->send(200, "text/plain", "OK");
  } else if (valid && finish()) {
    server_->send(200, "text/plain", "OTA_TAMAM");
  } else {
    server_->send(400, "text/plain", error_.length() ? error_ : String("HATA:PARCA"));
  }
}

}  // namespace lamp
