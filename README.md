# Pardon Lambası

[Ayar sayfasını aç](https://biskineremir.github.io/pardon-ayar/) · [ESP32-C3 kaynak kodu](firmware/) · [Mac ve Linux için denetim aracı](tools/lamba.py)

Bu depoda ayar sayfası ve ESP32-C3 için yeni bir yazılım bulunur. **5.0.0-rc4 bir test sürümüdür.** Mevcut cihazın 4.x yazılımıyla aynı BLE servislerini ve komutlarını kullanmak üzere sıfırdan yazıldı. Gerçek kart sonuçları ve ilk kurulum koşulları [donanım notlarında](firmware/README.md) yer alır.

| Dizin | İçerik |
| --- | --- |
| [index.html](index.html) | GitHub Pages üzerinden çalışan Web Bluetooth arayüzü |
| [firmware](firmware/) | PlatformIO projesi, ışık, sensörler, BLE ve yerel Wi-Fi güncellemesi |
| [tools/lamba.py](tools/lamba.py) | Seçilen lambanın durumunu okuma, 32 LED ayarı ve yön testi |
| [test/ble.test.cjs](test/ble.test.cjs) | İzole Chromium ve taklit Bluetooth ile bağlantı ve aktarım testleri |
| [firmware/test](firmware/test) | Masaüstünde çalışan C++ ışık ve kablo veri testleri |

## Bağlantı ve ışık ayarları

- **4.3.3-idf** açılış ve çevirme hareketinden sonra 3 dakika görünür. Güncelleme dışında, son Bluetooth yazmasından 10 dakika sonra boş bağlantıyı kesebilir. Arayüz 9. dakikada uyarır.
- **5.0.0-rc2, rc3 ve rc4** açılış, çevirme hareketi ve bağlantı kesilmesinden sonra 15 dakika görünür. İstasyonda veya uyku modunda görünür kalır. Aktif bağlantıya süre sınırı koymaz.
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

## Birlikte geliştirme

1. İşe başlamadan önce `git status -sb` ve `git fetch origin` çalıştır. `git log --oneline --decorate --graph -15 --all` ile son değişiklikleri oku. Özellikle panel ile firmware arasındaki komutları etkileyen commit’lerin açıklamalarını incele.
2. Yeni panel işini güncel `origin/main` üzerinden aç. ESP32 kaynakları henüz ana dala geçmediyse ilgili firmware dalını temel al. Başka birinin açık değişikliklerini koru. Temiz ve yalnız geride kalmış dalı `git pull --ff-only` ile güncelle.
3. İlgili testleri çalıştır. Biten her işi ayrı commit’e al. Başlıkta değişen davranışı, açıklamada nedenini, test sonucunu ve varsa kartta kalan işi yaz. Örneğin bir Bluetooth değişikliğinde hangi sürümlerin gerçekten denendiğini belirt.
4. Göndermeden önce yeniden `git fetch origin` çalıştır. İki tarafta da değişiklik varsa farkları incele, uyumlu değişiklikleri birleştir ve testleri tekrarla. Ortak dalın geçmişini zorla değiştirme. İlgili dalı gönder ve uzak dalda commit’i doğrula.

Bir geliştiricinin paylaştığı dalı görmek için `git fetch origin` sonrasında `git branch -r` kullan. Örneğin `git log origin/main..origin/duzeltme/ble-led --no-merges` ile açık cihaz çalışmasındaki commit açıklamalarını okuyabilirsin. Panelin ana dala geçmesiyle ESP32’ye yazılım yüklemek ayrı işlemlerdir.

## Geliştirme ve test

Her işi ayrı bir dalda tut. Canlı arayüz `main` dalından yayımlanır. Üretim için birleştirmeden önce [donanım kontrol listesini](firmware/README.md) tamamla.

```sh
npm install --no-save --package-lock=false playwright-core@1.66.1
node --test test/ble.test.cjs
c++ -std=c++11 -Wall -Wextra -Werror -Ifirmware/include firmware/test/test_light/test_main.cpp -o /tmp/pardon-light-test
/tmp/pardon-light-test
```

Chrome kurulu olmalı veya `CHROMIUM_PATH` tanımlanmalı. Tam boyutlu yerel imajı taklit Bluetooth bağlantısında sınamak için `LAMP_OTA_BIN` ortam değişkenine uygulama dosyasının yolunu ver. Test sırasında dosya yerel tarayıcı içinde kalır.

PIN, cihaz yedeği, derlenmiş dosya ve gerçek müşteri kayıtlarını paylaşma. [Derleme ve geçiş notları](firmware/README.md)
