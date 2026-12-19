// Node.js 20+, playwright-core ve Chromium veya Chrome ile çalışır.
// Arayüz deposunun kökünde: node --test test/ble.test.cjs
const { before, after, test } = require('node:test');
const assert = require('node:assert/strict');
const { existsSync } = require('node:fs');
const { createHash } = require('node:crypto');
const { join } = require('node:path');
const { chromium } = require('playwright-core');

let browser;
before(async () => {
  const executablePath = process.env.CHROMIUM_PATH || chromium.executablePath();
  browser = await chromium.launch(existsSync(executablePath) ? { executablePath } : { channel: 'chrome' });
});
after(async () => browser?.close());

// Bu işlev sayfa betiğinden önce, her test için ayrı bir tarayıcı bağlamında çalışır.
function sahteLamba(secenek) {
  const iz = [], aktarimlar = [];
  window.deney = { iz, aktarimlar };
  if (secenek.destekYok) {
    Object.defineProperty(navigator, 'bluetooth', { value: undefined });
    return;
  }
  const ayar = { sr: 255, sg: 98, sb: 17, sp: 100, kp: 200, ses: 1, onay: 1000,
    gec: 120, led: 24, po: 1, ef: 0, eh: 5, dz: 0, ad: 'Masa 1', fw: '4.3', ...secenek.ayar };
  window.deney.ayar = ayar;
  const uuid = n => '7a6b000' + n + '-5c1e-4b8e-9f3a-2d1c0e7f9a10';
  const veri = s => new DataView(new TextEncoder().encode(s).buffer);
  const cihaz = Object.assign(new EventTarget(), { name: 'Pardon Masa 1', id: 'deneme-1' });
  const kanallar = {};
  for (const n of [2, 3, 4, 5]) {
    const kanal = new EventTarget();
    kanallar[uuid(n)] = kanal;
    kanal.startNotifications = async () => {
      if (n === 4 && secenek.bildirimHatasi) {
        secenek.bildirimHatasi = false;
        throw new DOMException('Bildirim açılamadı', 'NetworkError');
      }
      kanal.acik = true;
      return kanal;
    };
    kanal.stopNotifications = async () => { kanal.acik = false; return kanal; };
  }
  const ayarlar = kanallar[uuid(2)], durum = kanallar[uuid(3)], komut = kanallar[uuid(4)];
  window.deney.durum = metin => {
    durum.value = veri(metin);
    durum.dispatchEvent(new Event('characteristicvaluechanged'));
  };
  durum.readValue = async () => veri('pil=3.95;mod=NORMAL;ist=0;z=1.00;ota=0/0;wifi=0;rst=POWERON');
  ayarlar.readValue = async () => {
    if (secenek.okumaHatasi) {
      secenek.okumaHatasi = false;
      iz.push('okuma hatası');
      throw new DOMException('Ayar okunamadı', 'NetworkError');
    }
    iz.push('okundu ' + ayar.led);
    return veri(Object.entries(ayar).map(([k, v]) => k + '=' + v).join(';'));
  };
  // GATT yazmasının bitmesi, cihazın yanıtının ulaştığı anlamına gelmez.
  function bildir(metin) {
    setTimeout(() => {
      if (!komut.acik || !cihaz.gatt.connected) return;
      iz.push(metin);
      komut.value = veri(metin);
      komut.dispatchEvent(new Event('characteristicvaluechanged'));
    }, 60);
  }
  ayarlar.writeValueWithResponse = async data => {
    const s = new TextDecoder().decode(data);
    iz.push(s);
    for (const alan of s.split(';')) {
      const [k, v] = alan.split('=');
      if (!(secenek.ledUyusmaz && k === 'led' || secenek.yonUyusmaz && k === 'ym')) ayar[k] = v;
    }
    bildir('OK:AYAR');
  };
  komut.writeValueWithResponse = async data => {
    const s = new TextDecoder().decode(data);
    iz.push(s);
    if (s.startsWith('PIN:')) bildir(s === 'PIN:2746' ? 'OK:PIN' : 'HATA:PIN');
    else if (s === 'WIFI') bildir('WIFI:Pardon-Test|deneme8342|http://192.168.4.1');
    else if (/^OTA:\d+$/.test(s)) { aktarimlar.push([]); bildir('OTA_HAZIR'); }
    else if (s === 'OTA_BITIR') bildir('OTA_TAMAM');
    else if (s === 'OTA_IPTAL') bildir('OK:OTA_IPTAL');
    else if (['DIZILIM_TEST', 'BUL', 'WIFI_KAPAT'].includes(s)) bildir('OK:' + s);
    else throw Error('Beklenmeyen komut ' + s);
  };
  const ota = kanallar[uuid(5)];
  ota.writeValueWithResponse = async data => {
    const parcalar = aktarimlar.at(-1);
    // Bazı iOS köprüleri, alt dizi verilse bile tamponun tamamını gönderir.
    const baytlar = new Uint8Array(data.buffer || data);
    iz.push('parça ' + baytlar.length);
    if (parcalar.length === 1 && secenek.otaSorun) {
      const sorun = secenek.otaSorun;
      secenek.otaSorun = null;
      if (sorun === 'kop') return cihaz.gatt.disconnect();
      if (sorun === 'takıl') return new Promise(() => {});
      throw new DOMException('İletim başarısız', 'NetworkError');
    }
    parcalar.push(Array.from(baytlar));
  };
  if (secenek.eskiYazma) {
    for (const kanal of [komut, ayarlar, ota]) {
      kanal.writeValue = kanal.writeValueWithResponse;
      delete kanal.writeValueWithResponse;
    }
  }
  cihaz.gatt = {
    connected: false,
    async connect() { this.connected = true; iz.push('bağlandı'); return this; },
    disconnect() {
      if (!this.connected) return;
      this.connected = false;
      iz.push('koptu');
      cihaz.dispatchEvent(new Event('gattserverdisconnected'));
    },
    async getPrimaryService(id) {
      if (id !== uuid(1)) throw new DOMException('Servis yok', 'NotFoundError');
      return { async getCharacteristic(k) {
        if (!kanallar[k] || (secenek.otaYok && k === uuid(5))) {
          throw new DOMException('Karakteristik yok', 'NotFoundError');
        }
        return kanallar[k];
      } };
    }
  };
  window.deney.kopar = () => cihaz.gatt.disconnect();
  Object.defineProperty(navigator, 'bluetooth', { value: { async requestDevice() {
    if (secenek.bluefyIptal?.length) throw secenek.bluefyIptal.shift();
    if (secenek.iptal) {
      secenek.iptal = false;
      iz.push('iptal');
      throw new DOMException('Seçim iptal edildi', 'NotFoundError');
    }
    return cihaz;
  } } });
}

async function ac(t, secenek = {}) {
  const page = await browser.newPage({
    serviceWorkers: 'block',
    userAgent: secenek.android ? 'Mozilla/5.0 (Linux; Android 15) AppleWebKit/537.36 Chrome/131.0.0.0 Mobile Safari/537.36' : 'Mozilla/5.0 (iPhone; CPU iPhone OS 17_0 like Mac OS X) AppleWebKit/605.1.15 Mobile/15E148',
    viewport: { width: 390, height: 844 }
  });
  const hatalar = [];
  page.on('pageerror', e => hatalar.push(e.message));
  t.after(async () => { await page.close(); assert.deepEqual(hatalar, []); });
  page.setDefaultTimeout(3500);
  if (secenek.otaSorun === 'takıl') await page.clock.install();
  const url = 'https://lamba.test/';
  await page.route('**/*', route => route.request().url() === url
    ? route.fulfill({ path: join(__dirname, '../index.html'), contentType: 'text/html; charset=utf-8' })
    : route.abort());
  await page.addInitScript(sahteLamba, secenek);
  await page.goto(url);
  return page;
}

const kayit = p => p.evaluate(() => window.deney.iz);
const bekle = (p, olay) => p.waitForFunction(s => window.deney.iz.includes(s), olay);
async function pin(p, kod = '2746') {
  await p.fill('#pin', kod);
  await p.click('#btnPin');
}
async function giris(p) {
  await p.click('#btnBaglan');
  await pin(p);
  await p.waitForSelector('#bolumAyar');
}

test('Bluetooth desteği yoksa uyarı görünür, bağlantı devre dışı kalır', async t => {
  const p = await ac(t, { destekYok: true });
  assert.ok(await p.isVisible('#destekYok'));
  assert.ok(await p.isDisabled('#btnBaglan'));
});

test('cihaz seçimi iptal edilebilir, kopuşta sayfa yenilenmeden tekrar bağlanılır', async t => {
  const p = await ac(t, { iptal: true });
  await p.click('#btnBaglan');
  await bekle(p, 'iptal');
  await giris(p);
  await p.evaluate(() => window.deney.kopar());
  await p.waitForSelector('#bolumAyar', { state: 'hidden' });
  await p.click('#btnBaglan');
  await p.waitForFunction(() => window.deney.iz.filter(s => s === 'bağlandı').length === 2);
  await p.waitForSelector('#pinAlani:visible, #bolumAyar:visible');
  if ((await kayit(p)).filter(s => s.startsWith('PIN:')).length === 1) await pin(p);
  await p.waitForSelector('#bolumAyar');
  assert.equal((await kayit(p)).filter(s => s === 'koptu').length, 1);
});

test('komut bildirimleri açılamazsa yarım bağlantı temizlenir ve yeniden denenebilir', async t => {
  const p = await ac(t, { bildirimHatasi: true });
  await p.click('#btnBaglan');
  await bekle(p, 'koptu');
  assert.equal(await p.isVisible('#pinAlani'), false);
  await giris(p);
  assert.equal((await kayit(p)).filter(s => s === 'bağlandı').length, 2);
});

test('Bluefy boş hata verdiğinde cihaz seçimi tekrar açılabilir', async t => {
  const p = await ac(t, { bluefyIptal: [undefined, '', {}] });
  for (let i = 0; i < 3; i++) {
    await p.click('#btnBaglan');
    await p.waitForSelector('#btnListe');
    assert.match(await p.textContent('#baglantiNotu'), /Seçim iptal edildi/);
    assert.ok(await p.isEnabled('#btnBaglan'));
  }
  await giris(p);
});

test('hatalı PIN düzeltilince ayarlar açılır', async t => {
  const p = await ac(t);
  await p.click('#btnBaglan');
  await pin(p, '2222');
  await bekle(p, 'HATA:PIN');
  assert.equal(await p.isVisible('#bolumAyar'), false);
  await pin(p);
  await p.waitForSelector('#bolumAyar');
  assert.equal(await p.inputValue('#led'), '24');
});

test('ayar okuması tekrarlandığında doğrulanmış PIN yeniden gönderilmez', async t => {
  const p = await ac(t, { okumaHatasi: true });
  await p.click('#btnBaglan');
  await pin(p);
  await bekle(p, 'okuma hatası');
  await p.click('#btnPin');
  await p.waitForSelector('#bolumAyar');
  assert.equal((await kayit(p)).filter(s => s.startsWith('PIN:')).length, 1);
});

test('OTA karakteristiği bulunmasa da temel ayarlara erişilebilir', async t => {
  const p = await ac(t, { otaYok: true });
  await giris(p);
  assert.equal(await p.inputValue('#led'), '24');
  assert.ok(!await p.isVisible('#dosya') || await p.isDisabled('#dosya'));
});

test('Wi-Fi şifresi bilgi alanında görünür, günlüğe yazılmaz', async t => {
  const p = await ac(t);
  await giris(p);
  await p.click('#btnWifi');
  await p.waitForSelector('#wifiBilgi');
  assert.match(await p.textContent('#wifiBilgi'), /deneme8342/);
  assert.doesNotMatch(await p.textContent('#log'), /deneme8342/);
});

test('4.3.3 ağ bilgisi ardından wifi=0 bildirirse uyarır ve kapatma düğmesini korur', async t => {
  const p = await ac(t, {android:true});
  await giris(p);
  await p.click('#btnWifi');
  await p.waitForSelector('#wifiBilgi');
  await p.evaluate(() => deney.durum('wifi=0'));
  assert.match(await p.textContent('#wifiBilgi'), /doğrulanamadı/);
  assert.match(await p.textContent('#wifiBilgi'), /Chrome/);
  assert.match(await p.textContent('#wifiBilgi'), /deneme8342/);
  p.once('dialog', d => d.accept());
  await p.click('#btnWifiKapat');
  await p.waitForSelector('#wifiBilgi', {state:'hidden'});
  assert.equal(await p.textContent('#wifiBilgi'), '');
  assert.doesNotMatch(await p.textContent('#log'), /deneme8342/);
});

test('açıldığı doğrulanan ağ kapanınca bilgiler hemen silinir', async t => {
  const p = await ac(t);
  await giris(p);
  await p.click('#btnWifi');
  await p.waitForSelector('#wifiBilgi');
  await p.evaluate(() => { deney.durum('wifi=1'); deney.durum('wifi=0'); });
  assert.equal(await p.textContent('#wifiBilgi'), '');
  assert.equal(await p.isVisible('#btnWifiKapat'), false);
});

test('ardışık iki ayarda ikinci yazma birinci OK:AYAR bildirimini bekler', async t => {
  const p = await ac(t);
  await giris(p);
  await p.fill('#sariParlak', '110');
  await p.fill('#kirmiziParlak', '190');
  await p.waitForFunction(() => window.deney.iz.filter(s => s === 'OK:AYAR').length === 2);
  const olaylar = (await kayit(p)).filter(s => /^(sp=|kp=|OK:AYAR)/.test(s));
  assert.deepEqual(olaylar, ['sp=110', 'OK:AYAR', 'kp=190', 'OK:AYAR']);
});

// İki DOM olayı arasına sürücü gecikmesi girmesin.
async function hemenTestEt(p) {
  await p.evaluate(() => {
    const led = document.getElementById('led');
    led.value = '32';
    led.dispatchEvent(new Event('input', { bubbles: true }));
    led.dispatchEvent(new Event('change', { bubbles: true }));
    document.getElementById('btnDizilim').click();
  });
}

test('32 LED seçilir seçilmez test istenirse önce yazma, onay ve geri okuma tamamlanır', async t => {
  const p = await ac(t);
  await giris(p);
  await hemenTestEt(p);
  await bekle(p, 'OK:DIZILIM_TEST');
  const iz = await kayit(p);
  const sira = ['led=32', 'OK:AYAR', 'okundu 32', 'DIZILIM_TEST'].map(s => iz.indexOf(s));
  assert.ok(sira.every((n, i) => n >= 0 && (!i || n > sira[i - 1])), iz.join(' → '));
  assert.equal(await p.inputValue('#led'), '32');
});

test('cihaz 32 yerine 24 LED bildirirse dizilim testi gönderilmez', async t => {
  const p = await ac(t, { ledUyusmaz: true });
  await giris(p);
  await hemenTestEt(p);
  await p.waitForFunction(() => window.deney.iz.filter(s => s === 'okundu 24').length >= 2);
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  const iz = await kayit(p);
  assert.ok(iz.includes('led=32'));
  assert.ok(!iz.includes('DIZILIM_TEST'), iz.join(' → '));
});

const ozelAyar = { fw: '5.0.0-rc1', led: 32, dz: 3, ym: 10 };
test('prototipte yalnız birinci ve dördüncü çubuk ters işaretlidir', async t => {
  const p = await ac(t, { android:true, ayar: { ...ozelAyar, ym:9 } });
  await giris(p);
  assert.deepEqual(await p.locator('#cubuklar input').evaluateAll(els => els.map(el => el.checked)),
    [true, false, false, true]);
  await p.click('#btnDizilim');
  await bekle(p, 'OK:DIZILIM_TEST');
});

test('yönler kablo sırasına göre görünür, LED sayısı değişince diğer bitler korunur', async t => {
  const p = await ac(t, { ayar: ozelAyar });
  await giris(p);
  const kutular = p.locator('#cubuklar input');
  const yonler = () => kutular.evaluateAll(els => els.map(el => el.checked));
  assert.deepEqual(await yonler(), [false, true, false, true]);
  await p.fill('#led', '16');
  assert.deepEqual(await yonler(), [false, true]);
  await kutular.first().check();
  await p.fill('#led', '64');
  assert.deepEqual(await yonler(), [true, true, false, true, false, false, false, false]);
  await kutular.last().check();
  await p.click('#btnDizilim');
  await bekle(p, 'OK:DIZILIM_TEST');
  const iz = await kayit(p);
  const yaz = iz.indexOf('dz=3;ym=139');
  const onay = iz.indexOf('OK:AYAR', yaz);
  const okuma = iz.indexOf('okundu 64', onay);
  assert.ok(yaz >= 0 && yaz < onay && onay < okuma && okuma < iz.indexOf('DIZILIM_TEST'), iz.join(' → '));
});

test('özel yön ve hızlı kutu seçimleri tek ayarda birlikte doğrulanır', async t => {
  const p = await ac(t, { ayar: { ...ozelAyar, dz: 1, ym: 0 } });
  await giris(p);
  assert.equal(await p.isVisible('#ozelYon'), false);
  await p.evaluate(() => {
    const dz = document.getElementById('dz');
    dz.value = '3';
    dz.dispatchEvent(new Event('change'));
    const kutular = document.querySelectorAll('#cubuklar input');
    kutular[1].click();
    kutular[2].click();
    document.getElementById('btnDizilim').click();
  });
  await bekle(p, 'OK:DIZILIM_TEST');
  assert.deepEqual((await kayit(p)).filter(s => /^(dz|ym)=/.test(s)), ['dz=3;ym=6']);
});

test('cihaz farklı yön bildirirse bağlantı testi durur', async t => {
  const p = await ac(t, { ayar: ozelAyar, yonUyusmaz: true });
  await giris(p);
  await p.locator('#cubuklar input').first().check();
  await p.click('#btnDizilim');
  await p.waitForFunction(() => document.getElementById('ledDurum').textContent.includes('Test durduruldu'));
  const iz = await kayit(p);
  assert.ok(iz.includes('dz=3;ym=11'));
  assert.ok(!iz.includes('DIZILIM_TEST'));
});

test('eski yazılıma veya geçersiz yön bildiren cihaza özel ayar gönderilmez', async t => {
  const p = await ac(t, { ayar: ozelAyar });
  await giris(p);
  for (const ayar of [{fw:'4.3.3-idf', ym:10}, {fw:'5.0.0', ym:256}, {fw:'5.0.0'}]) {
    await p.click('#btnBaglan');
    await p.evaluate(a => {
      delete window.deney.ayar.ym;
      Object.assign(window.deney.ayar, a, { dz: 0 });
    }, ayar);
    await giris(p);
    assert.equal(await p.locator('#dz option').count(), 3);
    assert.ok(!await p.isVisible('#ozelYon'));
    await p.selectOption('#dz', '1');
    await p.click('#btnDizilim');
    await p.waitForFunction(() => !document.getElementById('btnDizilim').disabled);
  }
  const iz = await kayit(p);
  assert.deepEqual(iz.filter(s => /^(dz|ym)=/.test(s)), ['dz=1', 'dz=1', 'dz=1']);
});

test('yön bilgisi olmadan gelen özel dizilim kabul edilmez', async t => {
  const p = await ac(t, { ayar: { fw: '5.0.0', dz: 3 } });
  await p.click('#btnBaglan');
  await pin(p);
  await bekle(p, 'okundu 24');
  await p.waitForFunction(() => document.getElementById('baglantiNotu').textContent.includes('geçersiz'));
  assert.equal(await p.isVisible('#bolumAyar'), false);
});

// Çalıştırılabilir kod içermeyen tek segmentli test verisi. Gerçek .bin gerekmez.
function ornekImaj(proje = 'pardon_lamba') {
  const govde = Buffer.alloc(560); // 24 başlık + 8 segment başlığı + 512 veri + 16 dolgu
  govde[0] = 0xe9;
  govde[1] = 1;
  govde.writeUInt16LE(5, 12); // ESP32-C3
  govde[23] = 1;
  govde.writeUInt32LE(512, 28);
  govde.writeUInt32LE(0xabcd5432, 32);
  govde.write('test-4.3', 48);
  govde.write(proje, 80);
  for (let i = 288; i < 544; i++) govde[i] = i % 251;
  govde[559] = govde.subarray(32, 544).reduce((a, b) => a ^ b, 0xef);
  return Buffer.concat([govde, createHash('sha256').update(govde).digest()]);
}

async function guncelle(p, buffer = ornekImaj()) {
  await p.setInputFiles('#dosya', { name: 'pardon_v4_guncelleme.bin', mimeType: 'application/octet-stream', buffer });
  p.once('dialog', d => d.accept());
  await p.click('#btnOta');
}

async function aktarimiDogrula(p) {
  await bekle(p, 'OTA_TAMAM');
  const { iz, aktarimlar } = await p.evaluate(() => ({ iz: deney.iz, aktarimlar: deney.aktarimlar }));
  const parcalar = aktarimlar.at(-1);
  assert.deepEqual(iz.slice(iz.lastIndexOf('OTA:592'), iz.indexOf('OTA_TAMAM') + 1),
    ['OTA:592', 'OTA_HAZIR', 'parça 180', 'parça 180', 'parça 180', 'parça 52', 'OTA_BITIR', 'OTA_TAMAM']);
  assert.deepEqual(Buffer.from(parcalar.flat()), ornekImaj());
}

for (const eskiYazma of [false, true]) {
  const yontem = eskiYazma ? 'writeValue' : 'writeValueWithResponse';
  test('iPhone OTA, ' + yontem + ' ile 180 baytlık parçaları kayıpsız aktarır', async t => {
    const p = await ac(t, { eskiYazma });
    await giris(p);
    await guncelle(p);
    await aktarimiDogrula(p);
    await p.waitForSelector('#bolumOta', { state: 'hidden' });
    assert.match(await p.textContent('#baglantiNotu'), /onaylandı|tamamlandı/);
  });
}

test('bozuk veya farklı projeye ait uygulama için OTA başlatılmaz', async t => {
  const p = await ac(t);
  await giris(p);
  const bozuk = ornekImaj();
  bozuk[390] ^= 1;
  for (const [veri, hata] of [[bozuk, /bütünlüğü bozuk/], [ornekImaj('baska_lamba'), /proje adı/]]) {
    await guncelle(p, veri);
    await p.waitForSelector('#btnOta:enabled');
    assert.match(await p.textContent('#otaYazi'), hata);
    assert.equal((await kayit(p)).some(s => s.startsWith('OTA:')), false);
  }
});

test('ara yazma hatasında OTA iptal edilir ve yeni deneme baştan başlar', async t => {
  const p = await ac(t, { otaSorun: 'hata' });
  await giris(p);
  await guncelle(p);
  await bekle(p, 'OK:OTA_IPTAL');
  assert.ok(!(await kayit(p)).includes('OTA_BITIR'));
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  await guncelle(p);
  await aktarimiDogrula(p);
});

for (const otaSorun of ['kop', 'takıl']) {
  const neden = otaSorun === 'kop' ? 'kopuş' : 'yanıtsız yazma';
  test('OTA sırasında ' + neden + ' sonrası yeni bağlantıyla aktarım tamamlanır', async t => {
    const p = await ac(t, { otaSorun });
    await giris(p);
    await guncelle(p);
    if (otaSorun === 'takıl') {
      await p.waitForFunction(() => deney.iz.filter(s => s === 'parça 180').length === 2);
      for (const id of ['led', 'btnOta', 'dosya', 'btnWifi', 'btnDizilim']) assert.ok(await p.isDisabled('#' + id));
      await p.clock.fastForward(16000);
    }
    await bekle(p, 'koptu');
    assert.ok(!(await kayit(p)).includes('OTA_BITIR'));
    assert.match(await p.textContent('#baglantiNotu'), /kesildi|zaman aşımı/);
    await giris(p);
    await guncelle(p);
    await aktarimiDogrula(p);
  });
}

if (process.env.LAMP_OTA_BIN) {
  for (const android of [false, true]) test('yerel uygulama imajı eksiksiz aktarılır · ' + (android ? 'Android' : 'iPhone'), async t => {
    const p = await ac(t, { eskiYazma: !android, android });
    const image = require('node:fs').readFileSync(process.env.LAMP_OTA_BIN);
    await giris(p);
    await guncelle(p, image);
    await bekle(p, 'OTA_TAMAM');
    const [pieces, digest] = await p.evaluate(async () => {
      const chunks = window.deney.aktarimlar[0];
      const bytes = new Uint8Array(chunks.flat());
      return [chunks.length, Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256', bytes)))];
    });
    assert.equal(pieces, Math.ceil(image.length / 180));
    assert.deepEqual(Buffer.from(digest), createHash('sha256').update(image).digest());
  });
}
