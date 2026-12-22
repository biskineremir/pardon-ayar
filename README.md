# Pardon Lambası

[Ayar sayfasını aç](https://biskineremir.github.io/pardon-ayar/) · [ESP32-C3 kaynak kodu](firmware/) · [Mac ve Linux için denetim aracı](tools/lamba.py)

Bu depoda ayar sayfası ve ESP32-C3 için yeni bir yazılım bulunur. **5.0.0-rc5 kartta denenmemiş bir test sürümüdür.** Son kart kontrolü rc4 üzerinde yapıldı. [Ortak geliştirme kaydı ve BLE komutları](AGENTS.md) iki geliştirici için güncel durumu özetler. Mevcut cihazın 4.x yazılımıyla aynı BLE servislerini ve komutlarını kullanmak üzere sıfırdan yazıldı. Gerçek kart sonuçları ve ilk kurulum koşulları [donanım notlarında](firmware/README.md) yer alır.

| Dizin | İçerik |
| --- | --- |
| [index.html](index.html) | GitHub Pages üzerinden çalışan Web Bluetooth arayüzü |
| [firmware](firmware/) | PlatformIO projesi, ışık, sensörler, BLE ve yerel Wi-Fi güncellemesi |
| [tools/lamba.py](tools/lamba.py) | Seçilen lambanın durumunu okuma, 32 LED ayarı ve yön testi |
| [test/ble.test.cjs](test/ble.test.cjs) | İzole Chromium ve taklit Bluetooth ile bağlantı ve aktarım testleri |
| [firmware/test](firmware/test) | Masaüstünde çalışan C++ ışık ve kablo veri testleri |

## Bağlantı ve ışık ayarları

- **4.3.3-idf** açılış ve çevirme hareketinden sonra 3 dakika görünür. Güncelleme dışında, son Bluetooth yazmasından 10 dakika sonra boş bağlantıyı kesebilir. Arayüz 9. dakikada uyarır.
- **5.0.0-rc2, rc3, rc4 ve rc5** açılış, çevirme hareketi ve bağlantı kesilmesinden sonra 15 dakika görünür. İstasyonda veya uyku modunda görünür kalır. Aktif bağlantıya süre sınırı koymaz.
- **Ambiyans → Işığı yumuşat** yalnızca destekleyen lambalarda görünür. Ayar cihaza özeldir. Sahne bağlantısı, kayıt ve geri alma bu değeri değiştirmez.
- **Pil ölçümü** yeni kurulumda kapalıdır. Donanımda ölçüm devresi yoksa kapalı tut.

## Çubuk renk kalibrasyonu

5.0.0-rc3 ve sonraki sürümlerde **Cihaz → Çubuk renk kalibrasyonu** bölümünü aç. Eski sürümlerde bu denetimler kullanılamaz. 32 LED seçildiğinde veri kablosu sırasıyla dört çubuk görünür.

1. **Çubuğu bul** ile yalnızca seçili sekiz LED'i üç saniye mavi yak. Numara fiziksel veri zincirindeki sırayı gösterir.
2. **Nötr mavi** ve **Nötr beyaz** ile bütün çubuklara aynı ışığı ver. Testler bitince lamba önceki ambiyansa döner.
3. Seçili çubuğun mavisi mora kayıyorsa **Mavi tonunu düzelt** değerini önce %4 dene. Kırmızı, yeşil ve maviyi başlangıçta %100 bırak. **Ayarlı mavi** ve **Ayarlı beyaz** ile karşılaştır. Gerekirse küçük adımlarla ilerle. Amaç bir çubuğun tonunu diğerlerine yaklaştırmak. Bu değer ölçülmüş bir fabrika ayarı değildir.
4. Bir renk fazla parlaksa yalnız o kanalı azalt. Değişiklikler otomatik kaydedilir ve lambadan geri okunur. İlk duruma dönmek için **Bu çubuğu sıfırla** düğmesini kullan.

Kalibrasyon lambaya özeldir. Sahne paylaşımına girmez. Ambiyans efektlerine uygulanır, servis çağrısının kırmızısını değiştirmez.

### Tek LED düzeltmesi

5.0.0-rc4 ile çubuğun tamamına ek olarak **tek bir fiziksel LED** için ince ayar yapılabilir. **Cihaz → Çubuk renk kalibrasyonu → Tek LED düzeltmesi** bölümündeki listeden konumu seç. **LED’i bul** ile üç saniyeliğine yalnızca o noktayı yeşil yak. Seçim veya konum testi kayıtlı düzeltmeyi değiştirmez.

Pembe görünen noktada önce kırmızıyı küçük adımlarla azalt. **LED’i kaydet** düğmesini kullanıp **Ayarlı beyaz** ile kontrol et. Tek nokta ayarı çubuk ayarının ardından uygulanır. Başka bir LED’e geçip kaydetmek önceki tek nokta düzeltmesinin yerini alır. **Tek LED ayarını sıfırla** yalnız bu ek düzeltmeyi kaldırır.

## Önce mevcut cihazı kontrol et

1. Android’de Chrome, iPhone’da [Bluefy](https://apps.apple.com/tr/app/bluefy-web-ble-browser/id1492822055) içinde yukarıdaki HTTPS adresini aç. Bluetooth iznini ver. Mac’te Chrome veya aşağıdaki Python aracı da kullanılabilir. Bir seferde bir bağlantı kullan.
2. Lambayı istasyona koy veya üç kez hızlıca ters çevirip düzelt. **Lambaya bağlan** düğmesine dokun. Adı ve masası doğru olan lambayı seç. PIN’i yalnız uygulamada gir.
3. Sürümü ve mevcut ayarları kaydet. Dört adet [8'li RGB WS2812](https://www.robotistan.com/ws2812-8li-serit-led) art arda bağlıysa toplam 32 seç. “Cihazdan okunan ayar 32 LED” görünmeli.
4. Dizilim testinde her çubukta alt uç yeşil, üst uç kırmızı yanmalı. Çubukların yönünü buna göre seç. **Düz** renkte yön seçiminin etkisi yoktur. Yeni yazılımda **Her çubuğu ayrı ayarla** seçeneğiyle veriyi üstten alan çubukları işaretle. Bu prototip için 1 ve 4 seçili başlar.
5. İstasyondan çıkarıp dik tut. Efekti **Düz**, parlaklığı yaklaşık %10 yap. Saf yeşil, kırmızı ve maviyi sırayla seç. Önceki ayarları geri yükle. Bu renk ve parlaklık ayarları kalıcıdır.

Beyaz kalan noktalar için LED sayısını ve renk ayarlarını geri oku. Sabit konumdaki hataları, yalnız yüksek parlaklıkta görülenleri ve rastgele titreşimleri ayrı kaydet. İlk beyaz nokta, 16 ile 17 arasındaki birleşim ve çubuk sınırları özellikle önemli. Düzenli beyaz nokta gözlemi tek başına LED modelini veya arızanın kaynağını belirlemez.

### Mac / Linux

Python 3.12 ve [Bleak](https://bleak.readthedocs.io/) gerekir. Aşağıdaki örneklerde `uv` paketleri ayrı bir ortamda kurar.

```sh
uv run --python 3.12 --with bleak python tools/lamba.py
uv run --python 3.12 --with bleak python tools/lamba.py --ayar
uv run --python 3.12 --with bleak python tools/lamba.py --led32 --yon-testi
```

İlk komut yalnız durum ve kanal bilgilerini okur. İkincisi PIN doğrulamasıyla ayarları okur. Üçüncüsü gerekirse 32 LED ayarını kalıcı yazar, geri okur ve yön testini ister. Hedef kesin olarak belirlenemiyorsa işlem durur. PIN komut satırına eklenmez.

### 4.3.3-idf ayarlarını taşıma

1. Lamba hâlâ **4.3.3-idf** çalıştırırken yalnız hedef lambayı görünür yap. Aynı bilgisayarda yeni bir kişisel dosyaya yedek al.

   ```sh
   uv run --python 3.12 --with bleak python tools/lamba.py --yedek ~/masa.pardon.json
   ```

2. Ayrı bir işlemle rc4 veya rc5 kurulduktan sonra aynı bilgisayarda ve aynı lambada aşağıdaki komutla değişecek değerleri incele. Devam etmek için terminalde `TASI` yaz. Tek ayar yazmasından sonra geri okunan değerler karşılaştırılır.

   ```sh
   uv run --python 3.12 --with bleak python tools/lamba.py --tasi ~/masa.pardon.json
   ```

Kapsam masa adı, renk ve parlaklıklar, efekt ve hız, ses, çağrı süreleri, LED sayısı ve eski dizilim seçimidir. Eski dizilime dönmek bağımsız yön seçimini devreden çıkarır. Yeni yön maskesi ve renk kalibrasyonları silinmez. Sonunda çubuk yönlerini kontrol et ve dik, sabit lambada sensörü kalibre et.

PIN, pil ölçümü, pil katsayısı ve sensör ekseni taşınmaz. Bu araç eski NVS'yi okumaz. Geçiş öncesi yedek yoksa eski ayarları geri getiremez. Kimlik değişmişse işlem durur. Bluetooth kimliği özeti yanlış cihaza yazmayı önlemeye yardım eder. Yalnız kendi güvenilir yedeğini kullan ve dosyayı paylaşma. Gerçek 4.3.3-idf → rc5 geçişi henüz denenmedi.

## Birlikte geliştirme

1. İşe `git fetch origin && git status -sb` ile başla. Çalışma dalını kontrol et ve `git pull --ff-only` ile güncelle. [Ortak notu](AGENTS.md) oku. `git log --oneline --decorate --graph -15 --all` ile son değişiklikleri oku. Özellikle panel ile firmware arasındaki komutları etkileyen commit’lerin açıklamalarını incele.
2. Yeni panel işini güncel `origin/main` üzerinden aç. PR #1 birleşene kadar firmware değişikliklerini `duzeltme/ble-led` dalında yap. Başka birinin açık değişikliklerini koru.
3. İlgili testleri çalıştır. Biten her işi ayrı commit’e al. Başlıkta değişen davranışı, açıklamada nedenini, test sonucunu ve varsa kartta kalan işi yaz. Örneğin bir Bluetooth değişikliğinde hangi sürümlerin gerçekten denendiğini belirt.
4. Göndermeden önce yeniden `git fetch origin` çalıştır. İki tarafta da değişiklik varsa farkları incele, uyumlu değişiklikleri birleştir ve testleri tekrarla. Ortak dalın geçmişini zorla değiştirme. İlgili dalı gönder ve uzak dalda commit’i doğrula.

Bir geliştiricinin paylaştığı dalı görmek için `git fetch origin` sonrasında `git branch -r` kullan. Örneğin `git log origin/main..origin/duzeltme/ble-led --no-merges` ile açık cihaz çalışmasındaki commit açıklamalarını okuyabilirsin. Panelin ana dala geçmesiyle ESP32’ye yazılım yüklemek ayrı işlemlerdir.

## Geliştirme ve test

Canlı arayüz `main` dalından yayımlanır. Üretim için birleştirmeden önce [donanım kontrol listesini](firmware/README.md) tamamla.

```sh
npm install --no-save --package-lock=false playwright-core@1.66.1
node --test test/ble.test.cjs
python3.12 -m unittest discover -s tools
c++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/include firmware/test/test_light/test_main.cpp -o /tmp/pardon-light-test
/tmp/pardon-light-test
c++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/include firmware/test/test_dns/test_main.cpp -o /tmp/pardon-dns-test
/tmp/pardon-dns-test
c++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/test/test_config/stub -Ifirmware/include firmware/test/test_config/test_main.cpp -o /tmp/pardon-config-test
/tmp/pardon-config-test
c++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/test/test_hardware/stub -Ifirmware/include firmware/test/test_hardware/test_main.cpp firmware/src/Hardware.cpp -o /tmp/pardon-hardware-test
/tmp/pardon-hardware-test
(cd firmware && pio run -e pardon_c3 && python3 -m unittest discover -s test)
```

Chrome kurulu olmalı veya `CHROMIUM_PATH` tanımlanmalı. Tam boyutlu yerel imajı taklit Bluetooth bağlantısında sınamak için `LAMP_OTA_BIN` ortam değişkenine uygulama dosyasının yolunu ver. Test sırasında dosya yerel tarayıcı içinde kalır.

PIN, cihaz yedeği, derlenmiş dosya ve gerçek müşteri kayıtlarını paylaşma. [Derleme ve geçiş notları](firmware/README.md)
