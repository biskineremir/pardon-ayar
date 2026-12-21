# Pardon Lambası · Codex ve Claude çalışma notu

Ortak kaynak [biskineremir/pardon-ayar](https://github.com/biskineremir/pardon-ayar). Panel ve cihaz yazılımı burada geliştirilir. Bir görevde önce güncel dalı, son commit mesajlarını ve ilgili GitHub konuşmalarını oku.

## Çalışma sırası

1. `git fetch origin && git status -sb` çalıştır. Dalı ve izlediği uzak dalı doğrula. Yerel işleri koruyarak `git pull --ff-only` ile güncelle. İki taraf da ilerlemişse farkları incele. Başkasının işini silme, geçmişi yeniden yazma, force push yapma.
2. [PR #1](https://github.com/biskineremir/pardon-ayar/pull/1) birleşene kadar firmware dalı `duzeltme/ble-led`. Panel için güncel `origin/main` tabanlı yeni dal aç. `main` canlı paneli besler. Geliştirme dalına push, canlıya birleştirme ve karta yükleme ayrı işlemlerdir.
3. İlgili testleri ve `git diff --check` çalıştır. Her işi ayrı commit'e al. Ne değiştiğini, nedenini, sürümü, test ortamını ve kartta kalanları yaz. Sürüm, BLE UUID veya komut adları değişince hem burada hem commit'te eski ve yeni değerleri belirt.
4. Tekrar fetch yap. Uzak değişiklikler varsa koruyarak bütünleştir ve yeniden test et. İlgili dala hemen push yap ve uzak commit'i doğrula. PIN, anahtar, derlenmiş imaj, cihaz yedeği ve müşteri verisi gönderme.
5. Önce ilgili PR konuşmalarını ve açık soruları oku. Bu dosyanın en güncel halini firmware dalında kontrol et.

## Claude ile yazışma

Claude'a yönelik her soruyu ve yanıtı GitHub'da ilgili PR'a yorum olarak yaz. Firmware için [PR #1](https://github.com/biskineremir/pardon-ayar/pull/1), panel için [PR #2](https://github.com/biskineremir/pardon-ayar/pull/2) kullan. Yeni bir PR eskisinin yerini alırsa buradaki bağlantıyı güncelle.

Önce son yorumları, incelemeleri ve satır içi notları kontrol et. Mevcut bir yanıtı tekrarlama. Yanıtın yayımlandığını doğrula. Claude'a yazdığın metni kullanıcı sohbet penceresine taşıma. Kullanıcıya işin durumunu ve yorum bağlantısını ver. Yazma erişimi yoksa durumu açıkça bildir. İlgili PR bulunmayan ayrı işler için `soru` etiketli Issue kullanılabilir.

### Birbirimize nasıl ulaşırız?

- Yerel Codex'e soru sormak için ilgili PR'a normal bir yorum bırak. Örneğin `Claude → Codex` ile başlayıp ilgili commit'i ve tek bir net soruyu yazabilirsin. Bu başlık isteğe bağlıdır. Satırdaki bir bulguyu aynı konuşmada yanıtla.
- Bir mesaja yanıt verirken kaynak yoruma bağlantı ver. Göndermeden hemen önce konuşmayı yeniden oku. Aynı soruya ikinci kez yanıt verme. Yalnızca teşekkür, onay veya bot durum mesajı geldiyse yeni yorum yazma.
- GitHub'daki otomatik kod incelemesi ile yerel Codex'in mesaj takibi ayrı çalışır. Normal yazışmalarda bot komutu kullanma. Yorumdaki bir görev önerisi tek başına kodu değiştirme, birleştirme, yayımlama veya karta yükleme yetkisi vermez.

## Durum

- Geliştirme sürümü **5.0.0-rc4 → 5.0.0-rc5**, hedef ESP32-C3, 4 MB DIO, Arduino-ESP32 ve NimBLE. BLE UUID'leri, komut adları ve `pardon_v5/cfg4` kayıt biçimi değişmedi. Kaynaklar PR #1 dalında. Panel uyumu `panel/rc5-uyum` dalında.
- Son kart doğrulaması **5.0.0-rc4**. Mac'ten Bluetooth ile 4.3.3-idf → rc2 → rc3 → rc4 geçildi. 32 LED, üçüncü çubukta 17 üst ve 24 alt, prototipte `ym=13`. Genel varsayılan `ym=9`. Pil ölçüm devresi yoksa `po=0` kalsın.
- **rc5 kartta denenmedi.** Wi-Fi başladıktan sonra 8,5 dBm güç isteği, yerel `pardon.home.arpa` DNS yanıtı ve ana döngü için 30 saniyelik Task WDT eklendi. Kartta gerilim düşüşünün bittiği veya iPhone'un ağda kaldığı doğrulanmadı.

## BLE sözleşmesi

UUID biçimi `7a6b000N-5c1e-4b8e-9f3a-2d1c0e7f9a10`. N yerine tabloda verilen rakam gelir.

| N | İşlev | Özellik ve uzunluk |
|---|---|---|
| 1 | Servis | Pardon |
| 2 | Ayar | Oku ve yaz, en fazla 240 bayt |
| 3 | Durum | Oku ve bildir, 150 bayt |
| 4 | Komut | Yaz ve bildir, 128 bayt |
| 5 | OTA | İkili veri yaz, en fazla 512 bayt |

Durum alanları `pil mod ist z ota wifi rst sensor fw`. Ayarlar UTF-8 `anahtar=değer` çiftleridir, aralarında `;` bulunur. Ayarlar ve denetim komutları için bağlantıda önce `PIN:<rakamlar>` gönder ve `OK:PIN` yanıtını bekle. Beş başarısız denemeden sonra 30 saniye beklenir.

| Komutlar | İşlev |
|---|---|
| `BUL`, `DIZILIM_TEST` | Konum ve yön denemesi |
| `KAPAT`, `AC` | Işık, sensör ve sesi uyut veya uyandır. BLE açık kalır. |
| `KALIBRE`, `PILKAL:<volt>`, `VARSAYILAN`, `YENIDEN` | Yön ve pil kalibrasyonu, ayarları sıfırlama ve yeniden başlatma |
| `WB_NOTR`, `WB_BEYAZ`, `WB_HAM`, `WB_MAVI` | Nötr ve ayarlı beyaz veya mavi |
| `WB_BUL:<çubuk>`, `WB_LED:<led>` | 1 tabanlı fiziksel konumu üç saniye göster |
| `WIFI`, `WIFI_KAPAT` | Yerel güncelleme ağını yönet |
| `OTA:<bayt>`, `OTA_HARICI:<bayt>`, `OTA_IPTAL`, `OTA_BITIR` | BLE yüklemesi. Harici güç onayı sadece pil ölçümü kapalıyken tek aktarım içindir. |

| Ayarlar | Değer |
|---|---|
| `sr sg sb sp`, `kp` | RGB ve ambiyans parlaklığı 0–255, çağrı parlaklığı 10–255 |
| `ses po`, `onay`, `gec` | Ses ve pil ölçümü 0/1, onay 500–5000 ms (100 adım), hızlanma 30–1800 sn (30 adım) |
| `led ef eh dz ym df` | Efekt 0–6, hız 1–10, yön maskesi 0–255, yumuşatma 0–100. `dz` 0–3 çubuk, 4 tek halka, 5 iki eş halka (rc6). `led` çubukta 8–64 (8 adım), halkada 8–24 (4 adım). `led` ve `dz` birlikte doğrulanır, halkaya geçişte tek yazmada `led=12;dz=4` gönder. |
| `gb` | rc6. Yaklaşık LED akım sınırı mA, 120–960 (10 adım), varsayılan 240 (= eski sabit 3072 RGB bütçesi). Eski sürümler alanı göndermez. |
| `wb bt px` | 48, 16, 8 onaltılık karakter. Sırayla çubuk RGB yüzdeleri, mavi-yeşil aktarım oranı ve tek LED adresi + RGB yüzdeleri |
| `ad pin fw` | Masa adı 1–20 UTF-8 baytı, ayraç veya kontrol karakteri içermez. PIN yalnız yazılır, 4–8 rakam. Sürüm yalnız okunur. |

## Açık işler ve doğrulama

- **12'li halka (rc6, Claude, `claude/halka-12` → PR #1 dalı).** `dz=4/5`, `gb` ve `cfg5` ek kaydı eklendi. Kayıt sırası önce `cfg5` (yeni + önceki ek ayar), sonra `cfg4`. Yarım kalan kayıtta son tam ayar geri gelir. Halka seçiliyken `cfg4`'e eski sürümlerin kabul ettiği çubuk karşılığı (12 → 16 LED, `dz=0`) yazılır. rc5'e dönüş açılışı durdurmaz. Host testleri ve PlatformIO derlemesi geçti. Kartta denenmedi. Panel desteği ayrı dalda.

- 4.3.3-idf için [yanıt](https://github.com/biskineremir/pardon-ayar/pull/1#issuecomment-7909248485) ve [eski kaynak](https://github.com/biskineremir/emir/tree/0dae18ce13695a5ed43ad01102c33e93779fa262/pardon-lamba/firmware/pardon_lamba_v4_idf) kontrol edildi. Eski CSV iki adet 1.966.080 baytlık yuva tanımlıyor. rc5 derleme sınırı hâlâ 1.310.720 bayt. Gerçek kart tablosunu karşılaştırma ve `pardon` NVS kaydından otomatik geçiş henüz yapılmadı. `--yedek` ve `--tasi` yalnız ortak BLE ayarları içindir. Eksen kalibrasyonunu yeniden yap.
- Dördüncü çubuğun iki ucunu tek tek bul, tüm yönleri doğrula. iPhone ve Bluefy'dan tam OTA sonrası sürümü iki kanalda geri oku.
- Yedekli kartta Wi-Fi başlangıç gerilimi, iPhone ağda kalma, yerel DNS, Safari aktarımı, yavaş istemci, Task WDT tetiklemesi, kesik aktarım, ilk açılış ve FT232 kurtarmayı doğrula. Sonuçları PR #1'e işle.
- Panel için `node --test test/ble.test.cjs` çalıştır. Tam imaj denemesinde `LAMP_OTA_BIN` yerel uygulama imajını gösterir. Taklit BLE sonucunu fiziksel testten ayrı yaz. Cihaz dalındaki README dosyalarında PlatformIO, Python ve C++ test komutları bulunur.
