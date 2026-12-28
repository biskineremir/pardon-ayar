# İki Kahve · 17 saniyelik bir filmin yapımı

[← Sosyal medya rehberi](README.md) · [Yayımlanan filmi izle](https://www.instagram.com/sefimlambasi/reel/DhNihbqPmUh/) · [Çekim şablonunu aç](cekim-sablonu.md)

<img src="gorseller/iki-kahve-kapak.jpg" alt="Önde bal rengi lamba, adamın havada kalan eli ve gülümseyen kadın. Arkalarında tepsisiyle yoğun garson." width="285">

**21 Aralık 2026 · İkinci kurgu**

> İki kahve geldi. Bir de hesap, şefim! ☕️

İlk plandaki şaka, müşterinin sesini kahve makinesinin bastırması. Garsonun eli dolu, adamın eli havada kalıyor. Kadın çözümü biliyor. Lambayı çevirdiği anda kalabalık bir anlığına susuyor. Garsonun o masaya neden yöneldiğini artık açıklamamıza gerek yok.

## Hangi işi nerede yaptık?

| Adım | Araç | Sonuç |
| --- | --- | --- |
| Oyuncular ve mekân | Karakter çizimleri, ürün referansı ve Runway | Tek bir dikey açılış karesi. Solda adam, sağda kadın, ikisinin arasında uzakta garson. Kahveler henüz masada yok. |
| Çekim | Codex üzerinden Runway MCP | Açılış karesini izleyen beş hareketli plan ve hesap kabı için ayrı kapanış görseli. |
| Türkçe sesler | Runway içindeki ElevenLabs | Adam, kadın ve garsonun ayrı kayıtları ile restoran uğultusu. Bu yapımda kişisel ses klonu kullanılmadı. |
| Renk ve yazı | Mac üzerinde Node.js ve Canvas | Dönüşteki erken kırmızı ışığın düzeltilmesi, yansıma, konuşma yazıları ve logolu kapanış. |
| Miksaj | Python, NumPy, SciPy ve SoundFile | Replik, ortam ve temas sesleri ayrı katmanlarda. Garsonun bakışı sırasında ortam geri gelir. |
| Son video | FFmpeg | 17 sn, 408 kare, 24 kare/sn, 1080 × 1920, H.264, BT.709, AAC stereo 48 kHz. |

### Runway’i Codex’ten kullanmak

MCP, Codex’in bağlı Runway çalışma alanındaki araçları çağırmasını sağlar. Bu rehberi GitHub’dan indirmek hesaba erişim vermez. Her ekip üyesi kendi yetkili oturumunu kullanır.

1. **Mevcut malzemeyi bul.** Runway bağlantısını `whoami` ile doğrula. `search_asset` ile film adını ara. İstediğin sürüm varsa tekrar üretme.
2. **Çekimi planla.** Tek açılış karesi için `generate_image`, birbirini izleyen planlar için `generate_multishot_video` kullanılabilir. Önce seçilen ayarları `estimate_cost` ile fiyatlandır. Ücretli üretimi onaylanan kapsamda başlat.
3. **Sesi ayır.** Konuşma için `generate_speech`, mekân için `generate_sound_effect` araçlarını ayrı düşün. Bir cümleyi değiştirmek için bütün sesleri veya filmi yeniden üretmen gerekmesin.

**Ekibin kullanabileceği ilk istek**

> Bağlı Runway çalışma alanında İki Kahve’nin son sürümünü ara. Yeni üretim başlatma. Eldeki karakter ve lamba referanslarıyla, önceki iki filmden farklı bir açılış öner. Plan sürelerini, her karakterin sözünü, bakış yönünü ve ses efektlerini ayrı yaz. Kredi tahminini gösterip onay bekle.

## Çekim metninden uygulamaya

Tek kareden başlayınca bir sonraki planda masa, kıyafet ve ürün için neyin korunacağını tarif etmek kolaylaşıyor. [Karakter paftası](gorseller/karakterler.jpg) yüzleri karşılaştırmak için, [kapak](gorseller/iki-kahve-kapak.jpg) tek kadrajın nasıl görünmesi gerektiğini göstermek için kullanılabilir.

**Dönüş planının kısaltılmış Türkçe çekim metni**

> Dikey 9:16. Ceviz masanın hizasından kesintisiz yakın plan. Buzlu silindirin iki gümüş kapağı da kadrajda. İnce altın bilezikli sağ el lambayı ortasından kavrasın. Gövdeyi tek parça halinde kaldırıp yataydan geçirerek 180 derece ters çevirsin. Kapaklar yer değiştirsin. Yatay konumda ışık bal renginde kalsın. Lamba ters olarak masaya oturunca gövde ve ahşaptaki yansıması kırmızıya dönsün. El çekilsin. Ahşaba yumuşak bir temas sesi gelsin, kalabalık kısılsın. Lamba sessiz. Görüntüde yazı yok.

Bu metin hareketi tarif ediyor. Üretilen klipte kırmızı erken göründüğü için 192–210. karelerde yalnızca buzlu yüzey ve ahşap yansıması üzerinde çalıştık. Başparmağı ve metal kapakları düzeltmenin dışında tuttuk.

## Son kurgunun ses işaretleri

| Zaman | Görüntü ve ses | Kontrol noktası |
| --- | --- | --- |
| 0,00–3,00 sn | Adam elini kaldırır. İlk “Şefim!” kahve makinesinin buharına karışır. | Adamın niyeti ses kapalıyken de okunuyor mu? |
| 3,00–6,00 sn | İkinci çağrı soru gibi çıkar. Kadın “Dur, bak.” der. | Dokunuş ile replik aynı hareketin parçası mı? |
| 6,00–9,00 sn | Lamba ters çevrilir. 8,71’de ahşaba temas duyulur, ortam kısılır. | Yatayda sıcak ışık korunuyor mu? |
| 9,00–12,00 sn | Garson kırmızıyı görür. Plan lambaya dönerken “Buyurun, kahveleriniz.” duyulur. | Bakışı doğru masaya yöneliyor mu? |
| 12,00–14,29 sn | Fincan sesleri 12,21 ve 12,77’de. Adam “Bir de hesap?” der. Kadın güler. | İki fincan ayrı duyuluyor mu? Gülüşe yer kaldı mı? |
| 14,29–17,00 sn | Logolu hesap kabına geçilir. Kahve köpüğünde garsonun kıvrık bıyığını görürüz. | İzleyici hem küçük şakayı hem markayı görebiliyor mu? |

## İkinci kurguda ne değişti?

İlk kurguda ses ve mimikler yer yer birbirinden kopuyordu. Aynı çekimlerle çalıştık. İlk “Şefim!”i iki heceye yaydık. “Bir de hesap?” repliğini **545 milisaniye öne** aldık. Gülüşü ve yazıyı da yeni zamanlamaya taşıdık. Yeniden video üretmedik.

24 kare/sn ve 48 kHz seste her kareye 2.000 ses örneği düşüyor. Örneğin lamba temasını taşıyan 209. kare, sıfırdan sayıldığında yaklaşık 8,71 saniyeye denk geliyor. Böyle iki veya üç somut hareketi işaretlemek, bütün ses kanalını tahminen kaydırmaktan daha güvenilir.

Son MP4 ile miks arasında ek gecikme ölçülmedi. **Ham çekimdeki ağız şekilleri korundu.** Bazı hecelerde ve parmak hareketlerinde küçük uyumsuzluklar kalabiliyor. Yeni yakın planlarda önce Türkçe repliği kaydet. “Şefim” derken **e** sesinde çeneyi, **f** sesinde alt dudakla üst dişlerin temasını, **m** sesinde dudakların kapanmasını kontrol et.

## Ekip arşivinde nasıl bulunur?

| Aranacak parça | Yerel dosya adı |
| --- | --- |
| Kadro ve çekim planı | `planlar.png`, `cekim.txt` |
| Ham çekim ve renk düzeltmesi | `cekim.mp4`, `renk/cevir.cjs` |
| Ortam ve üç oyuncu | `telaş.mp3`, `sesM.mp3`, `sesK.mp3`, `sesG.mp3` |
| İkinci kurgunun ses ve görüntü adımları | `miks-v2.py`, `miks-v2.wav`, `kurgu-v2.cjs`, `film-v2.sh`, `kontrol.sh` |
| Onaylanan teslim | `Iki-Kahve-v2.mp4`, [kapak](gorseller/iki-kahve-kapak.jpg), `aciklama.txt` |

Runway kütüphanesindeki son dosya **Sefim-Lambasi-Iki-Kahve-TR-17s-v2.mp4**. Ham dosyalar ve kurgu betikleri ekip arşivinde kalır. Bu sayfadaki süreler İki Kahve’ye aittir. Yeni hikâyenin ritmini yeni replikler belirler.
