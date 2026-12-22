# Pardon Lambası · ESP32-C3 · 5.0.0-rc5

**rc5 kartta denenmedi.** Son doğrulanan kart sürümü 5.0.0-rc4. iPhone ile Bluetooth bağlantısı ve PIN girişi mevcut `4.3.3-idf` sürümünde doğrulandı. Yeni bir kartta ilk denemeyi yapmadan önce kartın tam yedeğini ve kablolu kurtarma yöntemini doğrula.

## İlk prototipte doğrulananlar

4.3.3-idf’den 5.0.0-rc2’ye Bluetooth üzerinden 1.307.168 baytlık uygulama imajı gönderildi. Cihaz aktarımı onayladı. Yeniden başlatma sonrası sürüm, 32 LED, pil ölçümü kapalı ve Degrade ayarları geri okundu. Düz ve Degrade arasında geçiş aynı bağlantıda doğrulandı. Yön sensörü kalibrasyondan sonra dik konumda yaklaşık 1,00 bildirdi.

Denemede Degrade açıkken Wi-Fi başlatıldığında kart besleme gerilimi düşüşü nedeniyle yeniden başladı. 5.x yazılımındaki `rst=9` bu olayı gösterir. Yükün hangi devre elemanında gerilim düşüşüne neden olduğu ölçülmedi. [Espressif’in gerilim düşüşü açıklaması](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-guides/fatal-errors.html#brownout)

Işık kapalıyken aynı deneyde erişim noktası çalıştı ve ağ taramada görüldü. İstemcinin ağa katılımı ve Wi-Fi aktarımı doğrulanmadı. İstasyon dışındayken pil ölçümü kapalı olan bu sürümde arayüz önce uyku adımını gösterir. İşlem bittikten sonra erişim noktasını kapat ve lambayı uyandır.

### Sonraki Bluetooth denemeleri

| Geçiş | Aktarım | Kart yeniden açılınca |
|---|---|---|
| rc2 → rc3 | 186 saniye | Durum ve ayar kanallarında rc3 okundu. Geçiş öncesi karşılaştırılan ayarlar korundu. |
| rc3 → rc4 | 173 saniye | İki kanalda da rc4 okundu. Çubuk ve ambiyans ayarları korundu. |

Bu süreler aynı prototipteki tekil denemelere ait. rc4’te üçüncü çubuğun üst ucundaki renk farkı için yalnız 17. LED’e ek düzeltme uygulandı. Aynı yüzdeleri tüm LED’lere uygulama denemesi geri alındı. Geri okunan ayarlar önceki profille eşleşti. Başka bir kartta konumu ve renkleri yeniden kontrol et.

**Sıradaki donanım kontrolü** · Dördüncü çubuğun yönünü, o çubuğun ilk ve son LED’ini ayrı ayrı yakarak doğrula. Wi-Fi aktarımı ve iPhone üzerinden rc4 güncellemesi bu Bluetooth denemeleriyle doğrulanmış sayılmaz.

## rc6 adayı: 12'li halka

Ürün tabanda 12'li WS2812 halka kullanacak. Veri hattı yine GPIO10. Halka, ışığı opal tüpün içine verir.

- **Düzen** · `dz=4` tek çevreli halka, `dz=5` aynı deseni yakan iki eş halkadır. Halkada çubuk yönü (`ym`) ve yumuşatma (`df`) saklanır ama uygulanmaz. `led` halkada 8–24 arası 4'ün katıdır. Ayar metni tüm alanlar okunduktan sonra doğrulanır. Bu yüzden düzen değişirken `led` ve `dz` aynı yazmada gönderilir.
- **Efektler** · Düz, mum, nefes ve pırıltı değişmez. Degrade çevre boyunca kesintisiz sıcak bir geçiştir. Dönen dalga halkanın etrafında döner. Yukarı akış halkada dolaşan dar bir ışık bandıdır. Yön testinde ilk LED yeşil, çevrenin son LED'i kırmızıdır. Yan yana durdukları için dönüş yönü görülür.
- **Renk dengesi** · Tek halkada bütün LED'ler 1. grubun `wb/bt` değerini kullanır. İki eş halkada her halka bir gruptur. `WB_BUL:1` tek halkanın tamamını yakar. `px` fiziksel adresle aynen çalışır.
- **Güç sınırı** · `gb` yaklaşık LED akımıdır (mA). Kanal başına tam değer yaklaşık 20 mA kabul edilir: `bütçe = gb × 64 / 5`. Varsayılan 240, eski sabit 3072 bütçesidir. Bu bütçede 12 LED tam beyaz kanal başına 85'te kalır. `gb=720` 12 LED'i sınırlamaz. Değer gerçek akımı ölçmez. Pil, besleme ve ısınma ölçülerek belirlenmeli.
- **Kayıt ve geri dönüş** · `cfg4` 104 bayt olarak kalır. Halka düzeni, LED sayısı ve `gb` 20 baytlık `cfg5` ek kaydındadır. Halka seçiliyken `cfg4`'e eski sürümlerin kabul ettiği çubuk karşılığı yazılır (12 → 16 LED, `dz=0`). rc5'e dönülürse lamba 16 LED çubuk ayarıyla açılır.
  - **Yazma sırası:** Önce `cfg5`, sonra `cfg4` yazılır. `cfg5` yeni ek ayarları ve diskteki `cfg4` ile eşleşen önceki ek ayarları taşır. Her biri ilgili `cfg4` baytlarının FNV-1a özetiyle saklanır.
  - **Açılışta seçim:** `cfg4` yeni özetle eşleşirse yeni ek ayarlar kullanılır. Önceki özetle eşleşirse (`cfg4` yazılamadan kesildi) önceki ek ayarlar kullanılır. Hiçbiriyle eşleşmezse eski bir sürüm `cfg4`'ü bilerek değiştirmiştir ve ek kayıt yok sayılır.
  - **Kesinti güvenliği:** NVS tek anahtarı atomik yazar. Bu yüzden iki yazmanın arasında kesinti olsa da son tam ayar geri gelir.
  - **Yalnız ek ayar değişirse:** `cfg4` baytları aynı kalır ve yeniden yazılmaz. Kayıt `cfg5` yazılınca tamamlanır.
  - **Eski sürümde değişiklik:** Düzen, LED sayısı veya `gb` değiştiren bir kayıt tamamlanınca `cfg5`'teki önceki ek ayar silinir. Böylece rc5'te yapılan değişiklik `cfg4`'ü eski içeriğine eşitlese bile eski halka ayarı geri gelmez.
  - **Sınırı:** Silme yazması yarım kalırsa ya da kayıt yarıda kesilirse bir sonraki rc6 açılışı temizler. rc6 hiç açılmadan rc5'e dönülür ve `cfg4` tam olarak o ara içeriğe getirilirse, bu durum kesintiden ayırt edilemez.
- **VARSAYILAN** · LED sayısı, düzen, çubuk yönleri ve `gb` artık donanım ayarı sayılır ve korunur.
- **Süreler** · Özel ışık modunun ve PIN beklemesinin bitiş zamanı dolunca sıfırlanır. Önceden 24,9 gün sonra yeniden etkinleşip çağrı ışığını örtebiliyordu.
- **Sensör toparlanması** · Kendi başına sıfırlanan MPU6050 I²C'ye yanıt verir ama üç ekseni de tam 0 okur. Art arda beş böyle örnekten sonra `sensor=0` bildirilir ve sensör bir saniye sonra yeniden başlatılır. Bağlı telefona durum, sensör değişince 1,5 saniyelik aralık beklenmeden bildirilir. Masaüstünde taklit sensörle denendi, kartta denenmedi.

## rc5 ile değişenler

4.x'in kaynak kodu ilk geliştirmede mevcut değildi. 5.x, aynı BLE sözleşmesine uyum için PlatformIO üzerinde Arduino-ESP32 ve NimBLE ile yeniden yazıldı. Bu seçim 4.x'ten bir kaynak taşıması gerektirmedi. ESP-IDF'nin OTA, SPI, Wi-Fi güç yönetimi ve görev bekçisi API'leri doğrudan kullanılıyor. rc4 ile rc5 arasında BLE UUID'leri, komutlar ve kayıt düzeni aynıdır.

- **Wi-Fi ve besleme** · Erişim noktası sürücüsü başladıktan hemen sonra `WIFI_POWER_8_5dBm` istenir. Ayar başarısızsa ağ kapatılır. [Espressif güç tablosu](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32c3/api-reference/network/esp_wifi.html#_CPPv425esp_wifi_set_max_tx_power6int8_t) 34 çeyrek dBm isteğini 8 dBm kademesine eşler. Başlangıcın ilk anında bu sınır henüz geçerli değildir. Işık açık ve kapalı durumlarda gerilim ve yeniden başlatma nedeni ölçülmeli. BLE'deki `rst` alanı `esp_reset_reason()` değeridir. ROM açılış günlüğünün sayılarını bu alanla karıştırma.
- **Yerel DNS** · Erişim noktası açıkken `http://pardon.home.arpa/` yalnızca `http://192.168.4.1/` adresine yönlendirir. Yükleme sayfası, oturum ve aktarım sayısal adresi kullanır. İnternet denetimleri dahil dış adlara `REFUSED` döner. iPhone ağda kalmayı sorarsa [İnternet Olmadan](https://support.apple.com/tr-tr/102554) seçeneğini kullan. DNS tek başına iOS'un davranışını garanti etmez.
- **Task WDT** · BLE hazır olunca ve ilk OTA onayından önce [görev bekçisi](https://docs.espressif.com/projects/esp-idf/en/v5.5/esp32c3/api-reference/system/wdts.html) ana döngüye bağlanır. Her tamamlanan turda beslenir. 30 saniye tek turun sınırıdır. Uyku ve OTA sırasında izleme sürer. Yavaş bir Wi-Fi istemcisinde son paketi, uyandırmayı ve kontrollü takılma denemesini yedek kartta doğrula.
- **Telefondan uyku** · rc4'te de olan `KAPAT` ve `AC` komutlarıyla ışık, hareket sensörü ve ses uyutulur veya uyandırılır. BLE açık kalır. Yeniden başlatmada uyku sıfırlanır. Düşük pil korumasının derin uykusu ayrıdır.

## Derleme

Depo kökünde [PlatformIO](https://platformio.org/) ile çalıştır.

```sh
cd firmware
pio run -e pardon_c3
```

[platformio.ini](platformio.ini) Arduino, NimBLE ve 4 MB DIO flash ile `esp32-c3-devkitm-1` profilini kullanır. Standart çıktı `.pio/build/pardon_c3/firmware.bin` dosyasıdır. [Derleme denetimi](optimize.py) aynı paketin bölüm aracıyla üretilen `partitions.bin` tablosunu okur. İki OTA yuvasının küçüğünü esas alır. 4 MB sınırı, NVS, OTA seçim kaydı, ESP32-C3 kimliği, `pardon_lamba`, sürüm ve dosyanın SHA-256 özeti denetlenir. RISC-V için `-msave-restore` ortak kayıt saklama ve geri yükleme kodu kullanarak imajı küçültür.

| Yerel OTA imajı | Dosya boyutu | `default.csv` içinde kalan |
|---|---:|---:|
| rc2 | 1.307.168 | 3.552 bayt |
| rc4 | 1.309.488 | 1.232 bayt |
| rc5 | 1.306.272 | 4.448 bayt |

**Karttaki tablo ayrıca doğrulanmalı.** Derleme tablosu 1.310.720 baytlık iki yuvaya sahip. rc5 çalışınca seri günlük 115200 baud hızında çalışan uygulamanın ve sonraki OTA hedefinin başlangıç adresiyle boyutunu sırasıyla yazar. OTA başlangıcında hedefin gerçek kapasitesi tekrar kontrol edilir. Bir uygulama OTA'sı bölüm tablosunu değiştirmez. Özgün 4.x CSV'si geldikten sonra OTA, NVS, OTA seçim kaydı ve diğer bölüm adreslerini karttan alınan tabloyla karşılaştır. Farkı çözmeden bölüm tablosu veya birleşik imaj yazma.

**PIN ve ayarlar.** [pin.py](pin.py) ilk derlemede bu çalışma kopyasına özel sekiz rakamlı bir PIN üretir. `initial-pin.txt` ve `include/LocalPin.h` yerelde kalır. Aynı imajla kurulan cihazlar aynı başlangıç PIN’ini kullanır. PIN’i içeren derleme çıktılarını ve cihaz yedeklerini paylaşma.

rc4 ve rc5, NVS içinde `pardon_v5/cfg4` kaydını kullanır. Bu kayıt yoksa önce rc3’ün 100 baytlık `cfg3` kaydını, o da yoksa rc1 veya rc2’nin 68 baytlık `cfg` kaydını okur. İlk değişiklikte bütün ayarları tek bir 104 baytlık kayda yazar. Eski kayıtlar olduğu gibi kalır. Eski sürüme dönülürse PIN dahil o sürümdeki son ayarlar geçerli olur. 4.x kayıtları otomatik okunmaz. 4.3.3-idf geçişinden önce [ortak BLE ayarlarını yedekle](../README.md#433-idf-ayarlarını-taşıma). Kalibrasyonu ayrıca kaydet ve geçiş sonrası yeniden yap. İlk kurulumda yerel PIN ile girip cihaza özel bir PIN belirle. Sonraki güncellemelerde kayıtlı PIN korunur. Okunamayan NVS kaydında başlatma durur. Bu durumda seri günlüğü incele ve yedeği koru.

## Kart üzerinde doğrulanacak bağlantılar

| İşlev | GPIO | Kodun varsayımı |
| --- | --- | --- |
| WS2812 veri çıkışı | 10 | Dört adet 8’li RGB çubuk, her çıkış sonraki girişe bağlı. GRB sırası, SPI2 ve DMA, 2,4 MHz |
| MPU6050 | 6 ve 7 | SDA 6, SCL 7, I²C adresi `0x68` |
| Ses | 4 | PWM ile sürülen buzzer |
| İstasyon | 1 | ADC ölçümü 1.500 mV üzerinde, durum 500 ms kararlı |
| Pil | 3 | Pil gerilimini yarıya indiren ölçüm devresi |

[Işık kodu](include/LightFrame.h) 32 noktayı aynı zaman örneğiyle hesaplar. [Veri kodu](include/StripFrame.h) tüm renkleri aynı oranda sınırlar ve tek karede gönderir. Beslemenin yük altında yeterli olduğunu ayrıca ölç.

### Çubukların yönü

Bu prototipin ilk ayarı 32 LED ve çubuğa özel yöndür. Uçları, ESP32’ye bağlı çubuktan başlayıp kabloyu takip ederek sırala. Düz bağlantı testinde yeşil sırasıyla üstte, altta, altta ve üstte görünüyorsa **Her çubuğu ayrı ayarla** altında yalnız 1 ve 4 işaretli olmalı. Dördüncü uç, dört çubuktaki iki yeşil üst uçtan ve ilk üçünün testinden çıkarıldı. Kurulumdan sonra dört alt ucun da yeşil olduğunu tekrar kontrol et.

BLE ayarında `dz=3` bağımsız yön seçimini etkinleştirir. `ym` bir bayttır. En düşük bit ilk çubuk, ikinci bit ikinci çubuktur. Bir bitin 1 olması, o çubuğun veriyi üstten aldığını belirtir. İlk kurulumda `ym=9` kullanılır. rc4 konum testinde prototipin üçüncü çubuğunda LED 17 üstte ve 24 altta görüldü. Bu lambaya özel kayıt `ym=13` olarak düzeltildi. Dördüncü çubuğun yönünü ayrı olarak doğrula. 4.x yazılımına yalnızca önceki üç seçenek sunulur.

### Işığın gövdeye dağılımı

Ayar kanalında `df=0` ile `df=100` arasındaki değerler kabul edilir. Varsayılan 0, filtreyi kapatır. 100 değerinde her LED, kendi rengiyle aynı yükseklikteki çubukların ortalamasını eşit ağırlıkla karıştırır. Uçlardan ortaya doğru ışık seviyesi sırasıyla %0, %7, %14 ve %18 azaltılır. Düşük ayarlarda her iki etki de orantılı olarak zayıflar. Kırmızı çağrı, istasyon, yön testi ve güncelleme ışıkları bu filtreden geçmez.

Işık şiddeti, izin verilen toplam RGB bütçesine göre ölçeklenir. Örneğin 32 LED'de Degrade efektinin parlaklık kaydırıcısı artık üst kısımda da ışığı değiştirir. Düz renkte aynı sıradaki tüm LED'ler zaten aynı değeri üretir. Çubuklar arasındaki ışık boşluğu için LED ile dış kapak arasındaki mesafeyi ve opal difüzörü dene.

### Çubuk renk kalibrasyonu

[Kullanım adımları](../README.md#çubuk-renk-kalibrasyonu) · [Protokol](include/BarBalance.h) · [Işık işleme sırası](include/StripFrame.h)

Dört çubuklu lambada 1–8. LED'ler birinci, 9–16. LED'ler ikinci, 17–24. LED'ler üçüncü ve 25–32. LED'ler dördüncü çubuktur. Yön seçimi bu numaraları değiştirmez. Çubuklara ait iki alan vardır. Tek LED düzeltmesi aşağıda ayrıca açıklanır.

| Alan | Biçim | Nötr değer |
| --- | --- | --- |
| `wb` | Kablo sırasıyla sekiz çubuk, her birinde R, G, B için üç yüzde değeri. Her değer 0–100 arası, iki basamaklı küçük onaltılık sayı. Toplam 48 karakter. | Çubuk başına `646464` |
| `bt` | Her çubuk için mavi kanaldan yeşile aktarılacak oran. 0–20 arası, iki basamaklı küçük onaltılık sayı. Toplam 16 karakter. | Çubuk başına `00` |

Panel iki alanı tek bir ayar yazmasında gönderir ve sonucu geri okur. Kullanılmayan çubukların ayarları saklanır. Yumuşatma ve toplam parlaklık sınırı önce uygulanır. Ardından mavi kanaldan yeşile taşmayacak kadar aktarım yapılır ve her kanala kendi yüzdesi uygulanır. Bir çubuğu kısmak diğerlerinin parlaklığını artırmaz. Varsayılan ayarlarda rc2 ışık verisi korunur. Kalibrasyon yalnız ambiyansı etkiler.

| Komut | Üç saniyelik deneme |
| --- | --- |
| `WB_BUL:1` … `WB_BUL:8` | Yalnız seçilen aktif çubuk mavi. Onay `OK:WB_BUL`. |
| `WB_HAM`, `WB_MAVI` | Tümü nötr veya ayarlı mavi, temel RGB 0/0/32. |
| `WB_NOTR`, `WB_BEYAZ` | Tümü nötr veya ayarlı beyaz, temel RGB 24/24/24. |

Komutlar normal ambiyans sırasında çalışır. Oturum kapanınca veya cihazın modu değişince deneme biter. Bu komutlar kalıcı ayar yazmaz. Tamsayı yuvarlaması nedeniyle küçük adımlar aynı ışığı üretebilir.

### Tek LED düzeltmesi

rc4, `px` alanında dört baytı sekiz küçük onaltılık karakterle saklar. İlk bayt 1–64 arası fiziksel zincir numarasıdır, 0 düzeltmeyi kapatır. Kalan üç bayt 0–100 arası kırmızı, yeşil ve mavi yüzdeleridir. Varsayılan `00646464` düzeltmeyi kapalı tutar. Örneğin `18506464`, 24. LED'in kırmızısını çubuk işleminden sonra %80'e indirir. Kalıcı ayar tek bir LED içindir. LED sayısı küçültülürse dışarıda kalan adres saklanır ve yeniden etkinleşene kadar uygulanmaz.

`WB_LED:24` komutu adresi ondalık alır. Yalnız seçili LED'i üç saniye RGB 0/48/0 ile yakar ve `OK:WB_LED` döner. Nötr denemeler, bulma komutları, çağrı ve diğer özel modlar tek LED düzeltmesinden etkilenmez. Düzeltilmiş beyaz, düzeltilmiş mavi ve normal ambiyans çubuk ayarını ve ardından tek LED yüzdelerini uygular. Yön maskesi adresi değiştirmez. Sonuç 1 tabanlı fiziksel adrese bağlıdır.

### Ayarlar ve görünürlük

- Sıfır kurulumda pil ölçümü ve ses kapalıdır. rc1 kaydı varsa okuma sırasında eski ayarlar korunur ve yumuşatma kapalı başlar. rc2 kaydındaki yumuşatma değeri korunur. rc3 kaydından çubuk yüzdeleri ve ton ayarları alınır. İlk kayıtta şema 4 olur.
- Bağlantı yokken cihaz açılış, üçlü çevirme veya bağlantı kesilmesinden itibaren 15 dakika görünür. İstasyon ve uyku bu sınıra tabi değildir. Bağlı bir telefon bu pencere dolunca oturumdan çıkarılmaz.
- Eski 4.x yazılımın ayarları ve eksen kalibrasyonu otomatik taşınmaz. Yeni PIN ile giriş yaptıktan sonra masa dik ve sabitken **Cihaz → Sensör ve kalibrasyon** adımını uygula.

## İlk deneme ve geri dönüş

1. Daha önce kullanılan FT232 ile seri bağlantıyı ve kartın [yükleme moduna](https://docs.espressif.com/projects/esptool/en/latest/esp32c3/advanced-topics/boot-mode-selection.html) girebildiğini doğrula. Kartın bağlantı şemasını esas al. Flash boyutunu ve bölüm tablosunu kaydet. Tam flash yedeği alıp yeniden okuyarak karşılaştır. Uygulama dosyası tek başına tam yedek yerine geçmez.
2. Kesintisiz besleme sağla. Kartta [OTA bölümlerini](https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/ota.html) ve pasif bölümün dosyaya yeteceğini doğrula. Kablosuz yüklemede yalnızca güvendiğin uygulama imajını kullan. Yükleyici, bölüm tablosu veya birleştirilmiş imaj seçme.
3. İlk açılışta seri günlüğü 115200 baud ile izle. [Ayar sayfasında](https://biskineremir.github.io/pardon-ayar/) sürümü ve 32 LED ayarını geri oku. [Yön ve renk testlerini](../README.md#önce-mevcut-cihazı-kontrol-et) uygula. Özellikle 16. ve 17. LED’i karşılaştır. Lambayı ters çevirince kırmızıya, düzeltince seçilen renge döndüğünü kontrol et. İstasyonu, sesi ve yeniden başlatınca ayarların korunduğunu dene. Gerilim ölçüm donanımı olmayan kartlarda pil ölçümünü kapalı tut.
4. Yükleyici destekliyorsa ve yeni imaj onay bekliyorsa uygulama SPI iletimini, ayar kaydını, BLE kurulumunu ve görünürlüğü kontrol ettikten sonra imajı onaylar. Açılış veya Bluetooth başarısız olursa otomatik geri dönüşe güvenme. FT232 ile yeniden yükleme moduna gir. Aynı karta ait doğrulanmış tam yedeği özgün konumuna geri yükle. Önceki sürümü ve ayarları kontrol et.

## 5.0.0-rc2 ile rc5 arasında güncelleme

Normal güncellemede lamba istasyonu algılamalı veya açık pil ölçümü en az 3,60 V göstermeli. `0,00 V` ile doluluk bilinmez. Bu koşulu ve aşağıdaki süreleri yeni sürüm uygular. 4.x üzerinden ilk geçişi cihazda çalışan eski yazılım yönetir.

- **Bluetooth** için Bluefy’da ayar sayfasını açık tut. Wi-Fi güncelleme ağı kapalı olmalı. Pil ölçümü kapalı ve istasyon yoksa yalnızca kesintisiz harici besleme bağlandığında ayrı onayı ver. Bu onay yalnızca bir Bluetooth aktarımı için geçerlidir. Cihaz harici kabloyu algılayamaz. Ölçüm açıkken düşük pil uyarısı varsa yükleme yapma. Bağlantı koparsa çalışan sürümü kontrol et.
- **Wi-Fi** için dosyayı önce telefona kaydet. PIN ile giriş yaptıktan sonra lambanın Wi-Fi ağını aç. Gösterilen ağ bilgileriyle bağlanıp Safari’de [yerel yükleme sayfasını](http://192.168.4.1) aç. Tek istemciye izin veren ağ beş dakika sonra kapanır. Ağda sürüm görüntüleme ve yazılım yükleme bulunur. Işık kontrolü Bluetooth üzerinden yapılır. Pil ölçümü kapalıysa Wi-Fi üzerinden yükleme için istasyon gerekir.

İki yöntemde de 45 saniye veri gelmezse aktarım iptal olur. Yükleme bittiğinde yeniden bağlanıp çalışan sürümü kontrol et.
