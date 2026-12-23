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
  window.deney = { iz, aktarimlar, secimSayisi: 0 };
  if (secenek.destekYok) {
    Object.defineProperty(navigator, 'bluetooth', { value: undefined });
    return;
  }
  const ayar = { sr: 255, sg: 98, sb: 17, sp: 100, kp: 200, ses: 1, onay: 1000,
    gec: 120, led: 24, po: 1, ef: 0, eh: 5, dz: 0, ad: 'Masa 1', fw: '4.3', ...secenek.ayar };
  if (secenek.eskiAyar) { delete ayar.po; delete ayar.dz; }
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
  let istasyonda = false;
  window.deney.durum = metin => {
    const ist = /(?:^|;)ist=(\d)/.exec(metin);
    if (ist) istasyonda = ist[1] === '1';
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
    if (secenek.yazmaHatasi) {
      secenek.yazmaHatasi=false;
      throw new DOMException('Yazma hatası', 'NetworkError');
    }
    // rc6 (gb alanı var) LED sayısı ile düzeni birlikte doğrular.
    const yedek = { ...ayar };
    for (const alan of s.split(';')) {
      const [k, v] = alan.split('=');
      if (secenek.ledUyusmaz && k === 'led' || secenek.yonUyusmaz && k === 'ym' ||
          secenek.wbUyusmaz && k === 'wb' || secenek.btUyusmaz && k === 'bt' ||
          secenek.pxUyusmaz && k === 'px' ||
          secenek.renkUyusmaz && ['sr', 'sg', 'sb'].includes(k)) continue;
      ayar[k] = v;
    }
    if (ayar.gb != null) {
      const led = +ayar.led, dz = +ayar.dz, gb = +ayar.gb;
      const gecerli = (dz <= 3 ? led >= 8 && led <= 64 && led % 8 === 0
        : dz <= 5 && led >= 8 && led <= 24 && led % 4 === 0) && gb >= 120 && gb <= 960 && gb % 10 === 0;
      if (!gecerli) {
        for (const k of Object.keys(ayar)) delete ayar[k];
        Object.assign(ayar, yedek);
        return bildir('HATA:AYAR');
      }
    }
    bildir('OK:AYAR');
  };
  komut.writeValueWithResponse = async data => {
    const s = new TextDecoder().decode(data);
    iz.push(s);
    if (s.startsWith('PIN:')) bildir(s === 'PIN:2746' ? 'OK:PIN' : 'HATA:PIN');
    else if (s === 'WIFI') bildir('WIFI:Pardon-Test|deneme8342|http://192.168.4.1');
    else if (/^OTA(?:_HARICI)?:\d+$/.test(s)) {
      // Cihaz kuralı: 5.0.0-rc2'den beri istasyon ve pil ölçümü yoksa düz OTA reddedilir.
      const kuralli = parseInt(ayar.fw,10) >= 5 && ayar.fw !== '5.0.0-rc1';
      if (kuralli && s.startsWith('OTA:') && !istasyonda && String(ayar.po) === '0') return bildir('HATA:PIL DUSUK');
      if (kuralli && s.startsWith('OTA_HARICI:') && String(ayar.po) === '1') return bildir('HATA:GUC');
      aktarimlar.push([]); bildir('OTA_HAZIR');
    }
    else if (s === 'OTA_BITIR') bildir('OTA_TAMAM');
    else if (s === 'OTA_IPTAL') bildir('OK:OTA_IPTAL');
    else if (/^WB_LED:(?:[1-9]|[1-5][0-9]|6[0-4])$/.test(s)) {
      const no = Number(s.split(':')[1]);
      bildir(!ayar.px || no > ayar.led || secenek.wbRed ? 'HATA:AYAR' : 'OK:WB_LED');
    }
    else if (/^WB_(BUL:[1-8]|NOTR|BEYAZ|HAM|MAVI)$/.test(s)) {
      const [komut, no] = s.split(':');
      const mavi = ['WB_HAM','WB_MAVI'].includes(komut);
      const gruplar = ayar.gb != null && +ayar.dz === 4 ? 1 : ayar.gb != null && +ayar.dz === 5 ? 2 : ayar.led/8;
      const hata = secenek.wbRed || !ayar.wb || (mavi && !ayar.bt) || (no && +no > gruplar);
      bildir(hata ? 'HATA:AYAR' : 'OK:' + komut);
    }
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
    window.deney.secimSayisi++;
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
  await page.goto(url + (secenek.parca || ''));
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

// Teknik ayarlar yalnızca ilgili sekme ve bölüm açıldıktan sonra kullanılabilir.
async function panelAc(p, ad, hedef) {
  if (!await p.isVisible('#panel' + ad)) await p.click('#nav' + ad);
  await p.waitForSelector('#panel' + ad);
  if (!hedef) return;
  const bolumler = p.locator('details:not([open])').filter({ has: p.locator(hedef) });
  for (let n = await bolumler.count(); n > 0; n--) {
    await bolumler.first().locator(':scope > summary').click();
  }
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
  await panelAc(p, 'Cihaz', '#led');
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
  await panelAc(p, 'Cihaz', '#led');
  assert.equal(await p.inputValue('#led'), '24');
  await panelAc(p, 'Cihaz', '#dosya');
  assert.ok(!await p.isVisible('#dosya') || await p.isDisabled('#dosya'));
});

test('Wi-Fi şifresi bilgi alanında görünür, günlüğe yazılmaz', async t => {
  const p = await ac(t);
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnWifi');
  await p.click('#btnWifi');
  await p.waitForSelector('#wifiBilgi');
  assert.match(await p.textContent('#wifiBilgi'), /deneme8342/);
  assert.doesNotMatch(await p.textContent('#log'), /deneme8342/);
});

test('4.3.3 ağ bilgisi ardından wifi=0 bildirirse uyarır ve kapatma düğmesini korur', async t => {
  const p = await ac(t, {android:true});
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnWifi');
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
  await panelAc(p, 'Cihaz', '#btnWifi');
  await p.click('#btnWifi');
  await p.waitForSelector('#wifiBilgi');
  await p.evaluate(() => { deney.durum('wifi=1'); deney.durum('wifi=0'); });
  assert.equal(await p.textContent('#wifiBilgi'), '');
  assert.equal(await p.isVisible('#btnWifiKapat'), false);
});

test('ardışık iki ayarda ikinci yazma birinci OK:AYAR bildirimini bekler', async t => {
  const p = await ac(t);
  await giris(p);
  await panelAc(p, 'Isik');
  await p.fill('#sariParlak', '110');
  await panelAc(p, 'Cagri', '#kirmiziParlak');
  await p.fill('#kirmiziParlak', '190');
  await p.waitForFunction(() => window.deney.iz.filter(s => s === 'OK:AYAR').length === 2);
  const olaylar = (await kayit(p)).filter(s => /^(sp=|kp=|OK:AYAR)/.test(s));
  assert.deepEqual(olaylar, ['sp=110', 'OK:AYAR', 'kp=190', 'OK:AYAR']);
});

// İki DOM olayı arasına sürücü gecikmesi girmesin.
async function hemenTestEt(p) {
  await panelAc(p, 'Cihaz', '#btnDizilim');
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
  await panelAc(p, 'Cihaz', '#btnBul');
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  const iz = await kayit(p);
  assert.ok(iz.includes('led=32'));
  assert.ok(!iz.includes('DIZILIM_TEST'), iz.join(' → '));
});

const ozelAyar = { fw: '5.0.0-rc1', led: 32, dz: 3, ym: 10 };
const notr = '646464';
const wbAyar = { ...ozelAyar, fw:'5.0.0-rc3', wb:notr.repeat(8), ym:9, df:60, po:0 };
const btAyar = { ...wbAyar, bt:'00'.repeat(8) };
const pxAyar = { ...btAyar, fw:'5.0.0-rc4', px:'00646464', wb:'5e6461'.repeat(8), bt:'0000080000000000' };
test('prototipte yalnız birinci ve dördüncü çubuk ters işaretlidir', async t => {
  const p = await ac(t, { android:true, ayar: { ...ozelAyar, ym:9 } });
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnDizilim');
  assert.deepEqual(await p.locator('#cubuklar input').evaluateAll(els => els.map(el => el.checked)),
    [true, false, false, true]);
  await p.click('#btnDizilim');
  await bekle(p, 'OK:DIZILIM_TEST');
});

test('yönler kablo sırasına göre görünür, LED sayısı değişince diğer bitler korunur', async t => {
  const p = await ac(t, { ayar: ozelAyar });
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnDizilim');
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
  await panelAc(p, 'Cihaz', '#btnDizilim');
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
  await panelAc(p, 'Cihaz', '#btnDizilim');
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
    await panelAc(p, 'Cihaz', '#btnDizilim');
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

const renk = (p, name) => p.locator('#palet').getByRole('button', { name });
const sahne = (p, name) => p.locator('#sahneler').getByRole('button', { name }).first();
const yazilanlar = async p => (await kayit(p)).filter(s => /^[a-z]+=/.test(s));
const isik = p => p.evaluate(() =>
  ['sariRenk', 'sariParlak', 'ef', 'eh'].map(id => document.getElementById(id).value));
const ayarOkundu = p => p.waitForFunction(() => {
  const iz = window.deney.iz;
  const onay = iz.lastIndexOf('OK:AYAR');
  return onay >= 0 && iz.slice(onay + 1).some(s => s.startsWith('okundu '));
});

test('Bluetooth bağlantısı olmadan renkler denenir ve bağlantıda gerçek ayarlar okunur', async t => {
  const p = await ac(t, { ayar: {sr: 0, sg: 66, sb: 169, sp: 163, po: 0} });
  assert.ok(await p.isVisible('#panelIsik'));
  const tonlar = new Set();
  for (const ad of ['Gün ışığı', 'Mavi', 'Sarı', 'Yeşil']) {
    await renk(p, ad).click();
    tonlar.add(await p.inputValue('#sariRenk'));
    assert.equal(await renk(p, ad).getAttribute('aria-pressed'), 'true');
    assert.equal(await p.locator('#palet button[aria-pressed="true"]').count(), 1);
  }
  assert.equal(tonlar.size, 4);
  assert.equal(await p.inputValue('#sariRenk'), '#00ff00');
  await p.fill('#sariParlak', '64');
  assert.equal(await p.evaluate(() => deney.secimSayisi), 0);
  assert.deepEqual(await kayit(p), []);
  await giris(p);
  assert.deepEqual(await isik(p), ['#0042a9', '163', '0', '5']);
  // Bul komutu, varsa bekleyen ayar kuyruğunu boşaltır.
  await panelAc(p, 'Cihaz', '#btnBul');
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  assert.deepEqual(await yazilanlar(p), []);
  assert.equal(await p.evaluate(() => deney.ayar.po), 0);
});

test('hazır yeşil tek RGB yazmasıyla doğrulanır, diğer ayarlar korunur', async t => {
  const p = await ac(t, {android: true, ayar: { led: 32, po: 0 }});
  await giris(p);
  await renk(p, 'Yeşil').click();
  await ayarOkundu(p);
  const iz = await kayit(p);
  assert.deepEqual(await yazilanlar(p), ['sr=0;sg=255;sb=0']);
  const yaz = iz.indexOf('sr=0;sg=255;sb=0');
  const onay = iz.indexOf('OK:AYAR', yaz);
  assert.ok(yaz >= 0 && yaz < onay && iz.indexOf('okundu 32', onay) > onay);
  assert.deepEqual(await isik(p), ['#00ff00', '100', '0', '5']);
});

test('lambanın kabul etmediği renk doğrulanmış gibi seçili kalmaz', async t => {
  const p = await ac(t, {renkUyusmaz:true, ayar:{sr:0, sg:255, sb:0}});
  await giris(p);
  await renk(p, 'Mavi').click();
  await ayarOkundu(p);
  await p.waitForFunction(() => document.getElementById('sariRenk').value === '#00ff00');
  assert.equal(await renk(p, 'Yeşil').getAttribute('aria-pressed'), 'true');
  assert.equal(await renk(p, 'Mavi').getAttribute('aria-pressed'), 'false');
});

test('çağrı önizlemesi bağlı lambaya komut yollamaz ve seçili ışığı korur', async t => {
  const p = await ac(t);
  await giris(p);
  const oncekiIsik = await isik(p);
  const oncekiKayit = await kayit(p);
  await p.click('#cevir');
  assert.equal(await p.getAttribute('#cevir', 'aria-pressed'), 'true');
  await p.click('#cevir');
  assert.equal(await p.getAttribute('#cevir', 'aria-pressed'), 'false');
  assert.deepEqual(await isik(p), oncekiIsik);
  assert.deepEqual(await kayit(p), oncekiKayit);
});

test('çevrimdışı sahne kaydı sayfa yenilenince geri gelir ve ışık ayarlarını yükler', async t => {
  const p = await ac(t);
  await sahne(p, 'Gece').click();
  await renk(p, 'Yeşil').click();
  await p.fill('#sariParlak', '72');
  const kayitli = await isik(p);
  await p.click('#sahneEkle');
  await p.fill('#sahneAdi', 'Bahçe');
  await p.click('#sahneKaydet');
  await sahne(p, 'Bahçe').waitFor();
  assert.deepEqual(await kayit(p), []);
  await p.reload();
  await renk(p, 'Mavi').click();
  await sahne(p, 'Bahçe').click();
  assert.deepEqual(await isik(p), kayitli);
  assert.equal(await p.evaluate(() => deney.secimSayisi), 0);
});

test('hazır sahne yalnızca ambiyans rengini, parlaklığı ve efekti ayarlar', async t => {
  const p = await ac(t, {ayar:{led:32, po:0, dz:1, ef:1, eh:2, sp:15}});
  await giris(p);
  await sahne(p, 'Gece').click();
  const [ton, sp, ef, eh] = await isik(p);
  await ayarOkundu(p);
  // Bekleyen tüm yazmaların ve cihazdan geri okumanın bitmesini sağla.
  await panelAc(p, 'Cihaz', '#btnBul');
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  const alanlar = (await yazilanlar(p)).flatMap(s => s.split(';')).map(a => a.split('=')[0]);
  assert.ok(['sr', 'sg', 'sb'].every(k => alanlar.includes(k)));
  assert.ok(alanlar.every(k => ['sr', 'sg', 'sb', 'sp', 'ef', 'eh'].includes(k)), alanlar.join(', '));
  const a = await p.evaluate(() => deney.ayar);
  const rgb = ton.slice(1).match(/../g).map(s => parseInt(s, 16));
  assert.deepEqual([a.sr, a.sg, a.sb, a.sp, a.ef, a.eh].map(Number), [...rgb, +sp, +ef, +eh]);
  assert.deepEqual([a.po, a.kp, a.led, a.dz, a.ses, a.onay, a.gec], [0, 200, 32, 1, 1, 1000, 120]);
});

test('bağlantı koparsa bekleyen renk yeni oturuma aktarılmaz', async t => {
  const p = await ac(t);
  await giris(p);
  // Kopuşu tek olay döngüsünde, renk yazma gecikmesi dolmadan üret.
  await renk(p, 'Yeşil').evaluate(btn => {
    btn.click();
    window.deney.kopar();
  });
  await p.waitForSelector('#bolumAyar', { state: 'hidden' });
  await p.evaluate(() => Object.assign(deney.ayar, {sr: 78, sg: 96, sb: 255}));
  await giris(p);
  assert.equal(await p.inputValue('#sariRenk'), '#4e60ff');
  await panelAc(p, 'Cihaz', '#btnBul');
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  assert.deepEqual(await yazilanlar(p), []);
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
  await panelAc(p, 'Cihaz', '#btnOta');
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
  await panelAc(p, 'Cihaz', '#btnBul');
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  await guncelle(p);
  await aktarimiDogrula(p);
});

for (const otaSorun of ['kop', 'takıl']) {
  const neden = otaSorun === 'kop' ? 'kopuş' : 'yanıtsız yazma';
  test('OTA sırasında ' + neden + ' sonrası yeni bağlantıyla aktarım tamamlanır', async t => {
    const p = await ac(t, { otaSorun, ayar: otaSorun === 'takıl' ? {...pxAyar,po:1} : {} });
    await giris(p);
    await guncelle(p);
    if (otaSorun === 'takıl') {
      await p.waitForFunction(() => deney.iz.filter(s => s === 'parça 180').length === 2);
      for (const id of ['led', 'btnOta', 'dosya', 'btnWifi', 'btnDizilim', 'sariRenk', 'sariParlak',
        'kirmiziParlak', 'df', 'wbR', 'wbG', 'wbB', 'wbT', 'pxLed', 'pxR', 'pxG', 'pxB']) {
        assert.ok(await p.isDisabled('#' + id), id);
      }
      for (const kutu of ['#palet', '#sahneler', '#wbKontrol']) {
        const dugmeler = p.locator(kutu + ' button');
        assert.ok(await dugmeler.count() > 0);
        assert.ok(await dugmeler.evaluateAll(els => els.every(el => el.matches(':disabled'))), kutu);
      }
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

test('özel renk geçersiz HEX kodunu reddeder, geçerli rengi yalnızca onayla gönderir', async t => {
  const p = await ac(t);
  await giris(p);
  await p.clock.install();
  const ilk = await isik(p);
  await p.click('#renkAc');
  for (const kod of ['#AB12', '#GG1234']) {
    await p.fill('#hexGiris', kod);
    assert.equal(await p.getAttribute('#hexGiris', 'aria-invalid'), 'true');
    assert.ok(await p.isDisabled('#ozelUygula'));
    await p.press('#hexGiris', 'Enter');
    assert.ok(await p.isVisible('#renkPanel'));
  }
  await p.fill('#hexGiris', '#1aB2C3');
  assert.equal(await p.getAttribute('#hexGiris', 'aria-invalid'), 'false');
  assert.equal(await p.inputValue('#ozelSecim'), '#1ab2c3');
  assert.ok(await p.isEnabled('#ozelUygula'));
  // Gecikmeli gönderim süresi geçse bile seçim taslak kalmalı.
  await p.clock.fastForward(600);
  assert.deepEqual(await isik(p), ilk);
  assert.deepEqual(await yazilanlar(p), []);
  await p.click('#ozelUygula');
  await ayarOkundu(p);
  assert.deepEqual(await yazilanlar(p), ['sr=26;sg=178;sb=195']);
  assert.equal(await p.inputValue('#sariRenk'), '#1ab2c3');
});

test('fotoğraftaki iki renk örneklenir, kapatınca görsel temizlenir ve lamba değişmez', async t => {
  const p = await ac(t);
  await giris(p);
  const ilk = await isik(p);
  const png = await p.evaluate(() => {
    const c = document.createElement('canvas');
    c.width = 160;
    c.height = 80;
    const ctx = c.getContext('2d');
    ctx.fillStyle = '#123456';
    ctx.fillRect(0, 0, 80, 80);
    ctx.fillStyle = '#fedcba';
    ctx.fillRect(80, 0, 80, 80);
    return c.toDataURL('image/png').split(',')[1];
  });
  await p.click('#renkAc');
  await p.setInputFiles('#fotoKaynak', {
    name: 'iki-renk.png', mimeType: 'image/png', buffer: Buffer.from(png, 'base64')
  });
  const canvas = p.locator('#ornekKanvas');
  await canvas.waitFor();
  const kutu = await canvas.boundingBox();
  assert.equal(await p.locator('#fotoRenkler button').count(), 2);
  for (const [oran, kod] of [[0.25, '#123456'], [0.75, '#FEDCBA']]) {
    await canvas.click({ position: { x: kutu.width * oran, y: kutu.height / 2 } });
    assert.equal(await p.inputValue('#hexGiris'), kod);
    assert.ok(await p.isVisible('#imlec'));
  }
  await p.locator('#fotoRenkler').getByRole('button', { name: /#123456/ }).click();
  assert.equal(await p.inputValue('#ozelSecim'), '#123456');
  await p.click('#renkPanel [data-close]');
  await p.waitForFunction(() => document.getElementById('ornekAl').hidden);
  assert.deepEqual(await canvas.evaluate(c => [c.width, c.height]), [1, 1]);
  assert.equal(await p.locator('#fotoRenkler button').count(), 0);
  assert.equal(await p.inputValue('#fotoKaynak'), '');
  assert.deepEqual(await isik(p), ilk);
  await panelAc(p, 'Cihaz', '#btnBul');
  await p.click('#btnBul');
  await bekle(p, 'OK:BUL');
  assert.deepEqual(await yazilanlar(p), []);
});

test('pil ölçümü kapalıyken cihaz gerilim bildirse de pil kapalı görünür', async t => {
  const p = await ac(t, { ayar: { po: 0 } });
  await giris(p);
  await panelAc(p, 'Cihaz', '#po');
  await p.evaluate(() => deney.durum('pil=4.12'));
  assert.match(await p.textContent('#dPil'), /kapalı/i);
  assert.equal(await p.isChecked('#po'), false);
  assert.equal(await p.isVisible('#pilPanel'), false);
  assert.deepEqual(await yazilanlar(p), []);
});

test('yeşili seçip hemen bağlantıyı kesince renk önce yazılır ve doğrulanır', async t => {
  const p = await ac(t);
  await giris(p);
  await renk(p, 'Yeşil').evaluate(btn => {
    btn.click();
    document.getElementById('btnBaglan').click();
  });
  await bekle(p, 'koptu');
  const iz = await kayit(p);
  assert.deepEqual(await yazilanlar(p), ['sr=0;sg=255;sb=0']);
  assert.deepEqual(iz.slice(iz.indexOf('sr=0;sg=255;sb=0')), [
    'sr=0;sg=255;sb=0', 'OK:AYAR', 'okundu 24', 'koptu'
  ]);
  assert.equal(await p.isVisible('#bolumAyar'), false);
});

test('sahne bağlantısı yalnızca dört ışık değerini taşır, alıcı bağlanınca uygulamak için bekler', async t => {
  const p = await ac(t, {ayar:{ad:'Özel masa', po:0, led:32, kp:143, sr:0, sg:102, sb:255, sp:71, ef:4, eh:6}});
  await giris(p);
  await p.evaluate(() => Object.defineProperty(navigator, 'clipboard', {
    value: {writeText: async s => {window.deney.link = s;}}
  }));
  await p.click('#sahnePaylas');
  const link = await p.evaluate(() => deney.link);
  assert.equal(link, 'https://lamba.test/#sahne=0066ff-71-4-6');
  const alici = await ac(t, {parca:new URL(link).hash});
  assert.deepEqual(await isik(alici), ['#0066ff','71','4','6']);
  assert.deepEqual(await kayit(alici), []);
  await giris(alici);
  assert.deepEqual(await isik(alici), ['#ff6211','100','0','5']);
  assert.deepEqual(await yazilanlar(alici), []);
  await alici.click('#gelenUygula');
  await ayarOkundu(alici);
  assert.deepEqual(await isik(alici), await isik(p));
  assert.deepEqual(await yazilanlar(alici), ['sp=71','sr=0;sg=102;sb=255','eh=6','ef=4']);
  await alici.click('#geri');
  assert.deepEqual(await isik(alici), ['#ff6211','100','0','5']);
  await alici.click('#gelenKapat');
  assert.equal(new URL(alici.url()).hash, '');
});

test('geçersiz sahne bağlantısı yok sayılır', async t => {
  for (const parca of ['#sahne=ff0011-256-4-6','#sahne=ff0011-60-0-7;po=1']) {
    const p = await ac(t, {parca});
    assert.equal(await p.isVisible('#gelen'), false);
    assert.equal(await p.inputValue('#sariRenk'), '#ffcf88');
    assert.deepEqual(await kayit(p), []);
  }
});

test('BLE yazması başarısız olursa eski renk gösterilir, aynı seçime tekrar basılabilir', async t => {
  const p = await ac(t, {yazmaHatasi:true});
  await giris(p);
  await renk(p,'Mavi').click();
  await p.waitForSelector('#bolumAyar[data-durum="hata"]');
  assert.equal(await p.inputValue('#sariRenk'), '#ff6211');
  await renk(p,'Mavi').click();
  await ayarOkundu(p);
  assert.equal(await p.inputValue('#sariRenk'), '#0066ff');
  assert.deepEqual(await yazilanlar(p), ['sr=0;sg=102;sb=255','sr=0;sg=102;sb=255']);
});

test('eski cihaz pil ölçümünü bildirmiyorsa anahtar gizlenir, düz yön testi yine yapılabilir', async t => {
  const p = await ac(t, {eskiAyar:true});
  await giris(p);
  assert.equal(await p.isChecked('#po'), false);
  assert.equal(await p.evaluate(() => document.getElementById('pilSecenek').hidden), true);
  await panelAc(p, 'Cihaz', '#btnDizilim');
  await p.click('#btnDizilim');
  await bekle(p, 'OK:DIZILIM_TEST');
  assert.deepEqual(await yazilanlar(p), []);
});

test('PIN, bekleyen ayar yazılırken sabit kalır ve kayda girmez', async t => {
  const p = await ac(t);
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnPinDegis');
  const kilitli = await p.evaluate(() => {
    const pin=document.getElementById('yeniPin');
    document.querySelector('[data-renk="#00ff00"]').click();
    pin.value='674501';
    document.getElementById('btnPinDegis').click();
    const kilit=pin.disabled;
    pin.value='552201';
    return kilit;
  });
  assert.ok(kilitli);
  await bekle(p, 'pin=674501');
  await p.waitForSelector('#yeniPin:enabled');
  assert.deepEqual(await yazilanlar(p), ['sr=0;sg=255;sb=0','pin=674501']);
  assert.equal(await p.inputValue('#yeniPin'),'');
  assert.doesNotMatch(await p.textContent('#log'), /674501|552201/);
});

test('4.3.3’te 9 dakika sonra yerel uyarı gösterilir, yeni yazma süreyi yeniler', async t => {
  const p = await ac(t, {ayar:{fw:'4.3.3-idf'}});
  await p.clock.install();
  await giris(p);
  const ilk = await kayit(p);
  await p.clock.fastForward(8*60000);
  await p.evaluate(() => deney.durum('z=1.00;ota=0/0'));
  assert.equal(await p.textContent('#baglantiNotu'), '');
  await p.clock.fastForward(61000);
  assert.match(await p.textContent('#baglantiNotu'), /9 dakika.*10 dakika/);
  assert.deepEqual(await kayit(p), ilk);
  await renk(p,'Mavi').click();
  await ayarOkundu(p);
  assert.equal(await p.textContent('#baglantiNotu'), '');
  await p.clock.fastForward(61000);
  assert.equal(await p.textContent('#baglantiNotu'), '');
  await p.clock.fastForward(9*60000);
  assert.match(await p.textContent('#baglantiNotu'), /9 dakika/);
  await p.evaluate(() => deney.kopar());
  assert.match(await p.textContent('#baglantiNotu'), /10 dakika.*Lambaya bağlan/);
  await giris(p);
  assert.equal(await p.textContent('#baglantiNotu'), '');
  assert.deepEqual(await yazilanlar(p), ['sr=0;sg=102;sb=255']);
});

test('bağlantı uyarısı kısa kopuşta, Wi-Fi aktarımında ve rc2’de yanıltıcı gerekçe göstermez', async t => {
  const p = await ac(t,{ayar:{fw:'4.3.3-idf'}});
  await p.clock.install();
  await giris(p);
  await p.clock.fastForward(3*60000);
  await p.evaluate(() => deney.kopar());
  assert.doesNotMatch(await p.textContent('#baglantiNotu'), /dakika/);
  await giris(p);
  await p.evaluate(() => deney.durum('ota=42/4096'));
  await p.clock.fastForward(11*60000);
  assert.equal(await p.textContent('#baglantiNotu'),'');
  await p.evaluate(() => {deney.kopar(); deney.ayar.fw='5.0.0-rc2';});
  assert.match(await p.textContent('#baglantiNotu'), /Güncelleme/);
  await giris(p);
  await p.clock.fastForward(16*60000);
  assert.equal(await p.textContent('#baglantiNotu'),'');
  assert.deepEqual(await yazilanlar(p), []);
});

test('ışığı yumuşatma yalnızca destekleyen cihazda yazılır ve sahne ile geri almadan bağımsızdır', async t => {
  const p = await ac(t,{ayar:{fw:'5.0.0-rc2',df:0,po:0}});
  assert.equal(await p.isVisible('#yumusatma'),false);
  await giris(p);
  assert.equal(await p.isVisible('#yumusatma'),true);
  assert.equal(await p.textContent('#vDf'),'%0');
  await p.fill('#df','100');
  await ayarOkundu(p);
  assert.deepEqual(await yazilanlar(p),['df=100']);
  assert.equal(await p.textContent('#vDf'),'%100');
  await sahne(p,'Boğaz').click();
  await p.waitForFunction(() => deney.iz.filter(x=>x.startsWith('okundu ')).length>=3);
  await p.click('#geri');
  await p.waitForFunction(() => deney.iz.filter(x=>x.startsWith('okundu ')).length>=4);
  assert.deepEqual((await yazilanlar(p)).filter(x=>/^(df|po)=/.test(x)),['df=100']);
  assert.equal(await p.inputValue('#df'),'100');
  await p.evaluate(() => deney.kopar());
  assert.equal(await p.isVisible('#yumusatma'),false);
  await giris(p);
  assert.equal(await p.inputValue('#df'),'100');
});

test('eski sürüme ve yumuşatma değeri eksik veya bozuk cihaza df yazılmaz', async t => {
  for (const ayar of [{fw:'4.3.3-idf',df:20},{fw:'5.0.0-rc1'},{fw:'5.0.0-rc2',df:101}]) {
    const p = await ac(t,{ayar});
    await giris(p);
    assert.equal(await p.isVisible('#yumusatma'),false);
    await p.locator('#df').evaluate(el=>{ el.value=35; el.dispatchEvent(new Event('input')); });
    await p.click('#btnBaglan');
    await bekle(p,'koptu');
    assert.deepEqual(await yazilanlar(p),[]);
  }
});

const wbSec = (p, no) => p.locator('#wbCubuklar button[data-bar="'+no+'"]').click();
const wbDegerler = p => p.evaluate(() => ['wbR','wbG','wbB'].map(id => +document.getElementById(id).value));

async function wbAc(t, secenek = {}) {
  const p = await ac(t,{...secenek, ayar:{...wbAyar,...secenek.ayar}});
  await giris(p);
  await panelAc(p,'Cihaz','#wbR');
  return p;
}

test('çubuk kalibrasyonu kablo sırasını izler, üç kanal tek yazmada doğrulanır', async t => {
  const p = await wbAc(t);
  const once = await p.evaluate(() => deney.ayar);
  assert.equal(await p.locator('#wbCubuklar button:visible').count(),4);
  assert.equal(await p.isVisible('#wbTon'),false);
  assert.deepEqual(await wbDegerler(p),[100,100,100]);
  await wbSec(p,4);
  assert.equal(await p.getAttribute('#wbCubuklar button[aria-pressed="true"]','data-bar'),'4');
  // Aynı olay döngüsünde üç kanalı değiştir ve kaydetme gecikmesi dolmadan testi iste.
  await p.evaluate(() => {
    for (const [id,v] of [['wbR',0],['wbG',9],['wbB',83]]) {
      const el = document.getElementById(id);
      el.value = v;
      el.dispatchEvent(new Event('input',{bubbles:true}));
    }
    document.getElementById('wbBul').click();
  });
  await bekle(p,'OK:WB_BUL');
  const wb = notr.repeat(3)+'000953'+notr.repeat(4);
  assert.deepEqual(await yazilanlar(p),['wb='+wb]);
  const iz = await kayit(p);
  const onay = iz.indexOf('OK:AYAR'), okuma = iz.indexOf('okundu 32',onay);
  assert.ok(iz.indexOf('wb='+wb)<onay && onay<okuma && okuma<iz.indexOf('WB_BUL:4'),iz.join(' → '));
  await wbSec(p,1);
  assert.deepEqual(await wbDegerler(p),[100,100,100]);
  await wbSec(p,4);
  assert.deepEqual(await wbDegerler(p),[0,9,83]);
  assert.deepEqual(await p.evaluate(() => deney.ayar),{...once,wb});
});

test('çubuk kalibrasyonu yalnız seçileni veya onayla görünür çubukları sıfırlar', async t => {
  const gizli = '631d42'.repeat(4);
  const p = await wbAc(t,{ayar:{wb:'5b6460'.repeat(4)+gizli,bt:'0102030405060708'}});
  await wbSec(p,2);
  assert.deepEqual(await wbDegerler(p),[91,100,96]);
  assert.equal(await p.inputValue('#wbT'),'2');
  await p.click('#wbSifirla');
  await ayarOkundu(p);
  const tek = 'wb=5b6460'+notr+'5b6460'.repeat(2)+gizli+';bt=0100030405060708';
  assert.deepEqual(await yazilanlar(p),[tek]);
  assert.deepEqual(await wbDegerler(p),[100,100,100]);
  assert.equal(await p.inputValue('#wbT'),'0');
  await wbSec(p,3);
  p.once('dialog',d => d.dismiss());
  await p.click('#wbTum');
  assert.deepEqual(await wbDegerler(p),[91,100,96]);
  assert.equal(await p.inputValue('#wbT'),'3');
  p.once('dialog',d => d.accept());
  await p.click('#wbTum');
  const tum = 'wb='+notr.repeat(4)+gizli+';bt=0000000005060708';
  await bekle(p,tum);
  await p.waitForFunction(() => deney.iz.filter(s=>s==='okundu 32').length>=3);
  assert.deepEqual(await yazilanlar(p),[tek,tum]);
  await panelAc(p,'Cihaz','#led');
  await p.fill('#led','64');
  await bekle(p,'okundu 64');
  await panelAc(p,'Cihaz','#wbR');
  assert.equal(await p.locator('#wbCubuklar button:visible').count(),8);
  await wbSec(p,8);
  assert.deepEqual(await wbDegerler(p),[99,29,66]);
  assert.equal(await p.inputValue('#wbT'),'8');
  await p.setViewportSize({width:320,height:720});
  assert.ok(await p.locator('#wbPanel').evaluate(el => el.scrollWidth<=el.clientWidth+1));
});

test('çubuk kalibrasyonu ile geçici beyaz karşılaştırması sahne ve çağrı ayarlarını değiştirmez', async t => {
  const p = await wbAc(t,{ayar:{wb:'64625f'.repeat(8), bt:'06'.repeat(8), ef:6, eh:2}});
  const once = await p.evaluate(() => deney.ayar);
  await p.click('#wbBeyaz');
  await bekle(p,'OK:WB_BEYAZ');
  await p.click('#wbNotr');
  await bekle(p,'OK:WB_NOTR');
  assert.deepEqual(await yazilanlar(p),[]);
  assert.deepEqual(await p.evaluate(() => deney.ayar),once);
  await panelAc(p,'Isik');
  await sahne(p,'Boğaz').click();
  await ayarOkundu(p);
  await p.click('#geri');
  await p.click('#btnBaglan');
  await bekle(p,'koptu');
  assert.ok((await yazilanlar(p)).every(m => !/(wb|bt)=/.test(m)));
  assert.deepEqual(await p.evaluate(() => [deney.ayar.wb,deney.ayar.bt]),[once.wb,once.bt]);
});

test('çubuk kalibrasyonu eski yazılımda veya hatalı veride devre dışıdır', async t => {
  const p = await wbAc(t,{ayar:btAyar});
  for (const ayar of [
    {fw:'4.3.3-idf',wb:wbAyar.wb}, {fw:'5.0.0-rc2',wb:wbAyar.wb},
    {}, {wb:notr.repeat(7)}, {wb:wbAyar.wb+'00'},
    {wb:'65'+wbAyar.wb.slice(2)}, {wb:wbAyar.wb.slice(2)+'zz'}
  ]) {
    await p.click('#btnBaglan');
    await p.evaluate(a => {
      delete deney.ayar.wb;
      Object.assign(deney.ayar,{fw:'5.0.0-rc3',dz:0},a);
    },ayar);
    await giris(p);
    await panelAc(p,'Cihaz','#wbNot');
    assert.ok(await p.isVisible('#wbNot'));
    assert.equal(await p.isVisible('#wbKontrol'),false);
    await p.locator('#wbR').evaluate(el => {
      el.value='30';
      el.dispatchEvent(new Event('input'));
      document.getElementById('wbBul').click();
    });
  }
  await p.click('#btnBaglan');
  assert.deepEqual((await kayit(p)).filter(s => /^(wb=|bt=|WB_)/.test(s)),[]);
});

test('çubuk kalibrasyonu onaydan sonra farklı okunursa kaydedilmiş görünmez', async t => {
  const p = await wbAc(t,{wbUyusmaz:true});
  await p.fill('#wbB','85');
  await ayarOkundu(p);
  await p.waitForSelector('#bolumAyar[data-durum="hata"]');
  assert.deepEqual(await wbDegerler(p),[100,100,100]);
  assert.deepEqual(await yazilanlar(p),['wb=646455'+notr.repeat(7)]);
});

test('çubuk kalibrasyonu testini reddeden cihazda ayarlar değişmez, bağlantı kullanılabilir', async t => {
  const p = await wbAc(t,{wbRed:true});
  await p.click('#wbBeyaz');
  await bekle(p,'HATA:AYAR');
  await p.waitForSelector('#wbBeyaz:enabled');
  assert.deepEqual(await yazilanlar(p),[]);
  await panelAc(p,'Isik');
  await renk(p,'Yeşil').click();
  await ayarOkundu(p);
  assert.deepEqual(await yazilanlar(p),['sr=0;sg=255;sb=0']);
});

test('çubuk kalibrasyonunda kopan oturumun bekleyen ayarı başka lambaya geçmez', async t => {
  const p = await wbAc(t,{ayar:btAyar});
  await wbSec(p,4);
  await p.locator('#wbR').evaluate(el => {
    el.value='70';
    el.dispatchEvent(new Event('input'));
    const ton = document.getElementById('wbT');
    ton.value='11';
    ton.dispatchEvent(new Event('input'));
    deney.kopar();
    delete deney.ayar.bt;
    Object.assign(deney.ayar,{ad:'Masa 2',led:8,wb:'4c645a'+'646464'.repeat(7)});
  });
  await giris(p);
  await panelAc(p,'Cihaz','#wbR');
  assert.equal(await p.locator('#wbCubuklar button:visible').count(),1);
  assert.equal(await p.isVisible('#wbTon'),false);
  assert.deepEqual(await wbDegerler(p),[76,100,90]);
  await p.click('#wbBul');
  await bekle(p,'OK:WB_BUL');
  assert.deepEqual((await kayit(p)).filter(s=>/^(wb=|bt=|WB_)/.test(s)),['WB_BUL:1']);
});

test('mavi tonu ve RGB kablo sırasıyla tek pakette saklanır, iki mavi testi geçicidir', async t => {
  const p = await wbAc(t,{android:true,ayar:{bt:'0e030f0507010802'}});
  const once = await p.evaluate(() => deney.ayar);
  assert.equal(await p.getAttribute('#wbT','max'),'20');
  assert.equal(await p.inputValue('#wbT'),'14');
  await wbSec(p,3);
  assert.equal(await p.inputValue('#wbT'),'15');
  await p.evaluate(() => {
    const b = document.getElementById('wbB'), ton = document.getElementById('wbT');
    b.value='94';
    b.dispatchEvent(new Event('input'));
    ton.value='20';
    ton.dispatchEvent(new Event('input'));
  });
  await ayarOkundu(p);
  const wb = notr.repeat(2)+'64645e'+notr.repeat(5), bt = '0e03140507010802';
  const paket = 'wb='+wb+';bt='+bt;
  assert.equal(await p.getAttribute('#wbT','aria-valuetext'),'%20');
  assert.equal(await p.getAttribute('#wbDurum','data-durum'),'ok');
  await p.click('#wbHam');
  await bekle(p,'OK:WB_HAM');
  await p.click('#wbMavi');
  await bekle(p,'OK:WB_MAVI');
  assert.deepEqual((await kayit(p)).filter(s=>/^(wb=|bt=|WB_)/.test(s)),[paket,'WB_HAM','WB_MAVI']);
  assert.deepEqual(await p.evaluate(() => deney.ayar),{...once,wb,bt});
  await p.click('#btnBaglan');
  await giris(p);
  await panelAc(p,'Cihaz','#wbT');
  await wbSec(p,3);
  assert.equal(await p.inputValue('#wbT'),'20');
  assert.deepEqual(await wbDegerler(p),[100,100,94]);
});

test('mavi tonu geçersizse RGB yine çalışır ve hatalı bt geri yazılmaz', async t => {
  for (const bt of ['00'.repeat(7),'00'.repeat(9),'0g'+'00'.repeat(7),'00'.repeat(7)+'15']) {
    const p = await wbAc(t,{ayar:{bt}});
    assert.equal(await p.isVisible('#wbTon'),false);
    assert.ok(await p.isDisabled('#wbT'));
    await p.fill('#wbG','92');
    await ayarOkundu(p);
    assert.deepEqual(await yazilanlar(p),['wb=645c64'+notr.repeat(7)]);
    assert.equal(await p.evaluate(() => deney.ayar.bt),bt);
  }
});

test('mavi tonu onaylandığı halde yanlış okunursa ayarlı mavi komutu gönderilmez', async t => {
  const p = await wbAc(t,{ayar:btAyar,btUyusmaz:true});
  await p.locator('#wbT').evaluate(el=>{
    el.value='10';
    el.dispatchEvent(new Event('input'));
    document.getElementById('wbMavi').click();
  });
  await p.waitForSelector('#wbDurum[data-durum="hata"]');
  await p.waitForSelector('#wbMavi:enabled');
  assert.equal(await p.inputValue('#wbT'),'0');
  assert.deepEqual(await yazilanlar(p),['wb='+btAyar.wb+';bt=0a'+'00'.repeat(7)]);
  assert.ok(!(await kayit(p)).includes('WB_MAVI'));
});

async function pxAc(t, secenek = {}) {
  const p = await wbAc(t,{...secenek,ayar:{...pxAyar,...secenek.ayar}});
  await panelAc(p,'Cihaz','#pxLed');
  return p;
}
const pxDegerler = p => p.evaluate(() => ['pxR','pxG','pxB'].map(id => +document.getElementById(id).value));
const pxAdresler = p => p.locator('#pxLed option').evaluateAll(els => els.map(el => +el.value));

test('tek LED testi 3. çubuğun üstünü ondalık 24 ile bulur ve hiçbir ayar yazmaz', async t => {
  const p = await pxAc(t);
  const once = await p.evaluate(() => deney.ayar);
  assert.deepEqual(await pxAdresler(p),[
    1,2,3,4,5,6,7,8, 16,15,14,13,12,11,10,9,
    24,23,22,21,20,19,18,17, 25,26,27,28,29,30,31,32
  ]);
  await p.selectOption('#pxLed','24');
  assert.match(await p.textContent('#pxLed option:checked'),/3\. çubuk.*[Üü]st.*24/);
  await p.click('#pxBul');
  await bekle(p,'OK:WB_LED');
  assert.deepEqual((await kayit(p)).filter(s => s.startsWith('WB_')),['WB_LED:24']);
  assert.deepEqual(await yazilanlar(p),[]);
  assert.deepEqual(await p.evaluate(() => deney.ayar),once);
  await p.setViewportSize({width:320,height:720});
  assert.ok(await p.locator('#pxPanel').evaluate(el => el.scrollWidth<=el.clientWidth+1));
});

test('tek LED düzeltmesi yalnız Kaydet ile yazılır, çubuk ve ton ayarlarını korur', async t => {
  const p = await pxAc(t);
  const once = await p.evaluate(() => deney.ayar);
  await p.selectOption('#pxLed','24');
  await p.fill('#pxR','90');
  await p.click('#pxGeri');
  assert.deepEqual(await pxDegerler(p),[100,100,100]);
  await p.selectOption('#pxLed','24');
  await p.fill('#pxR','90');
  assert.deepEqual(await yazilanlar(p),[]);
  const bas = (await kayit(p)).length;
  await p.click('#pxKaydet');
  await ayarOkundu(p);
  assert.deepEqual((await kayit(p)).slice(bas),['okundu 32','px=185a6464','OK:AYAR','okundu 32']);
  assert.deepEqual(await p.evaluate(() => deney.ayar),{...once,px:'185a6464'});
  await p.click('#btnBaglan');
  await giris(p);
  await panelAc(p,'Cihaz','#pxLed');
  await p.selectOption('#pxLed','24');
  assert.deepEqual(await pxDegerler(p),[90,100,100]);
  await p.click('#pxSifirla');
  await bekle(p,'px=00646464');
  await p.waitForFunction(() => deney.iz.filter(s=>s==='OK:AYAR').length===2);
  await ayarOkundu(p);
  assert.deepEqual(await yazilanlar(p),['px=185a6464','px=00646464']);
  assert.deepEqual(await p.evaluate(() => deney.ayar),once);
});

test('tek LED kaydı başka bir adrese taşınmadan onay ister, 64. adres desteklenir', async t => {
  const p = await pxAc(t,{ayar:{led:64,px:'185a6464',ym:13}});
  assert.deepEqual((await pxAdresler(p)).slice(16,24),[17,18,19,20,21,22,23,24]);
  await p.selectOption('#pxLed','64');
  assert.deepEqual(await pxDegerler(p),[100,100,100]);
  await p.fill('#pxG','0');
  await p.fill('#pxB','77');
  const sorular = [];
  p.on('dialog',d => {
    sorular.push(d.message());
    return sorular.length===1 ? d.dismiss() : d.accept();
  });
  await p.click('#pxKaydet');
  assert.equal(sorular.length,1);
  assert.deepEqual(await yazilanlar(p),[]);
  assert.equal(await p.evaluate(() => deney.ayar.px),'185a6464');
  await p.click('#pxKaydet');
  await ayarOkundu(p);
  assert.equal(sorular.length,2);
  assert.deepEqual(await yazilanlar(p),['px=4064004d']);
  await p.selectOption('#pxLed','24');
  assert.deepEqual(await pxDegerler(p),[100,100,100]);
});

test('tek LED sayının dışında kalırsa kaydı saklanır, tekrar görünürken geri yüklenir', async t => {
  const p = await pxAc(t,{ayar:{px:'185a6464'}});
  await panelAc(p,'Cihaz','#led');
  await p.fill('#led','16');
  await bekle(p,'okundu 16');
  await panelAc(p,'Cihaz','#pxLed');
  assert.equal((await pxAdresler(p)).length,16);
  assert.match(await p.textContent('#pxBilgi'),/LED sayısı/);
  assert.equal(await p.evaluate(() => deney.ayar.px),'185a6464');
  await p.fill('#led','32');
  await p.waitForFunction(() => document.querySelectorAll('#pxLed option').length===32);
  await p.selectOption('#pxLed','24');
  assert.deepEqual(await pxDegerler(p),[90,100,100]);
  assert.deepEqual(await yazilanlar(p),['led=16','led=32']);
});

test('tek LED ayarı eski veya bozuk px bildiren cihazlarda kullanılamaz', async t => {
  const p = await pxAc(t);
  await p.selectOption('#pxLed','24');
  await p.fill('#pxR','85');
  for (const a of [
    {fw:'5.0.0-rc3',px:'185a6464'}, {}, {px:'000000'}, {px:'0064646400'},
    {px:'41646464'}, {px:'18646564'}, {px:'18zz6464'}
  ]) {
    await p.click('#btnBaglan');
    await p.evaluate(ayar => {
      delete deney.ayar.px;
      Object.assign(deney.ayar,{fw:'5.0.0-rc4'},ayar);
    },a);
    await giris(p);
    await panelAc(p,'Cihaz','#wbR');
    assert.ok(await p.isEnabled('#wbR'));
    assert.equal(await p.isVisible('#pxPanel'),false);
    await p.evaluate(() => {
      for (const id of ['pxKaydet','pxBul','pxSifirla']) document.getElementById(id).click();
    });
  }
  await p.click('#btnBaglan');
  assert.deepEqual((await kayit(p)).filter(s => /^(px=|WB_LED)/.test(s)),[]);
});

test('tek LED ayarı onaylansa bile geri okuma eşleşmeden başarı gösterilmez', async t => {
  const p = await pxAc(t,{pxUyusmaz:true});
  await p.selectOption('#pxLed','24');
  await p.fill('#pxR','90');
  await p.click('#pxKaydet');
  await ayarOkundu(p);
  await p.waitForSelector('#pxDurum[data-durum="hata"]');
  assert.deepEqual(await yazilanlar(p),['px=185a6464']);
  assert.equal(await p.evaluate(() => deney.ayar.px),pxAyar.px);
});

test('tek LED taslağı yeni cihaza taşınmaz ve uzaktan güncellemede kontroller kilitlenir', async t => {
  const p = await pxAc(t);
  await p.selectOption('#pxLed','24');
  await p.fill('#pxR','82');
  await p.evaluate(() => {
    deney.kopar();
    Object.assign(deney.ayar,{ad:'Masa 2',led:8,px:'03556461'});
  });
  await giris(p);
  await panelAc(p,'Cihaz','#pxLed');
  await p.selectOption('#pxLed','3');
  assert.deepEqual(await pxDegerler(p),[85,100,97]);
  await p.evaluate(() => deney.durum('ota=42/4096'));
  assert.ok(await p.locator('#pxPanel input, #pxPanel select, #pxPanel button')
    .evaluateAll(els => els.every(el => el.disabled)));
  await p.evaluate(() => deney.durum('ota=0/0'));
  assert.ok(await p.isEnabled('#pxLed'));
  await p.click('#pxBul');
  await bekle(p,'OK:WB_LED');
  assert.deepEqual((await kayit(p)).filter(s => /^(px=|WB_LED)/.test(s)),['WB_LED:3']);
});

const hariciGucSurumleri = ['5.0.0-rc2', '5.0.0-rc3', '5.0.0-rc4', '5.0.0-rc5', '5.0.0-rc6', '5.0.0-rc50', '5.0.0', '6.1.0'];
const digerSurumler = ['4.3.3-idf', '5.0.0-rc1'].map(fw => [fw,0,0]);
const istasyonVeyaPil = hariciGucSurumleri.flatMap(fw => [[fw,1,0],[fw,0,1]]);
for (const fw of hariciGucSurumleri)
test(fw+' istasyon ve pil ölçümü yoksa her Bluetooth yüklemesinde ayrı güç onayı ister', async t => {
  const p = await ac(t,{ayar:{fw,po:0},otaSorun:'hata'});
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnOta');
  await p.setInputFiles('#dosya', {name:'test.bin',mimeType:'application/octet-stream',buffer:ornekImaj()});
  const sorular = [];
  let hariciOnay = false;
  p.on('dialog', d => {
    sorular.push(d.message());
    return sorular.length%2 || hariciOnay ? d.accept() : d.dismiss();
  });
  await p.click('#btnOta');
  await p.waitForFunction(() => document.getElementById('otaYazi').textContent.includes('iptal edildi'));
  assert.equal(sorular.length,2);
  assert.match(sorular[0],/lambaya yüklensin mi/);
  assert.match(sorular[1],/Harici güç kablosunun.*kesintisiz/);
  assert.deepEqual((await kayit(p)).filter(s => s.startsWith('OTA')),[]);
  hariciOnay=true;
  await p.click('#btnOta');
  await bekle(p,'OK:OTA_IPTAL');
  assert.ok((await kayit(p)).includes('OTA_HARICI:592'));
  await p.waitForFunction(() => document.getElementById('otaYazi').textContent.includes('Bluetooth ile tekrar dene'));
  assert.equal(sorular.length,4);
  hariciOnay=false;
  await p.click('#btnOta');
  await p.waitForFunction(() => document.getElementById('otaYazi').textContent.includes('iptal edildi'));
  assert.equal(sorular.length,6);
  assert.deepEqual((await kayit(p)).filter(s=>/^OTA(?:_HARICI)?:/.test(s)),['OTA_HARICI:592']);
  hariciOnay=true;
  await p.click('#btnOta');
  await bekle(p,'OTA_TAMAM');
  assert.equal(sorular.length,8);
  assert.deepEqual((await kayit(p)).filter(s=>/^OTA(?:_HARICI)?:/.test(s)),['OTA_HARICI:592','OTA_HARICI:592']);
});

test('diğer sürümler, istasyon veya pil ölçümü normal OTA yolunu kullanır', async t => {
  for (const [fw,po,ist] of [...digerSurumler,...istasyonVeyaPil]) {
    const p = await ac(t,{ayar:{fw,po}});
    await giris(p);
    await p.evaluate(n => {deney.durum('ist='+n);deney.durum('z=1.00');},ist);
    await guncelle(p);
    await aktarimiDogrula(p);
    assert.equal((await kayit(p)).some(s => s.startsWith('OTA_HARICI:')),false);
  }
});

for (const fw of hariciGucSurumleri)
test(fw+' ışık açık, istasyon ve pil ölçümü yoksa Wi-Fi isteğinde yalnızca uyku adımını gösterir', async t => {
  const p = await ac(t,{ayar:{fw,po:0}});
  await giris(p);
  await panelAc(p,'Cihaz','#btnWifi');
  await p.evaluate(() => deney.durum('rst=9;ist=0;mod=NORMAL'));
  assert.match(await p.textContent('#dRst'),/Besleme gerilimi düştü.*Wi-Fi/);
  assert.match(await p.textContent('#wifiGucNotu'),/Ağ kapandıktan sonra Uyandır/);
  const once = await kayit(p);
  await p.click('#btnWifi');
  await p.waitForSelector('#uykuNotu');
  assert.ok(await p.isVisible('#btnKapat'));
  assert.deepEqual(await kayit(p),once);
  await p.evaluate(() => deney.durum('mod=KAPALI'));
  assert.equal(await p.isVisible('#uykuNotu'),false);
  await p.click('#btnWifi');
  await p.waitForSelector('#wifiBilgi');
  p.once('dialog',d => d.accept());
  await p.click('#btnWifiKapat');
  await bekle(p,'OK:WIFI_KAPAT');
  assert.match(await p.textContent('#log'),/Wi-Fi kapandı.*Uyandır/);
  assert.deepEqual((await kayit(p)).filter(s=>['WIFI','WIFI_KAPAT','AC','KAPAT'].includes(s)),['WIFI','WIFI_KAPAT']);
  assert.deepEqual(await yazilanlar(p),[]);
});

test('istasyon, açık ölçüm veya eski sürümde Wi-Fi doğrudan başlatılır', async t => {
  for (const [fw,po,ist] of [...digerSurumler,...istasyonVeyaPil]) {
    const p = await ac(t,{ayar:{fw,po}});
    await giris(p);
    await panelAc(p,'Cihaz','#btnWifi');
    await p.evaluate(n => deney.durum('rst=9;ist='+n),ist);
    if (fw.startsWith('4.')) assert.equal(await p.textContent('#dRst'),'9');
    await p.click('#btnWifi');
    await p.waitForSelector('#wifiBilgi');
    assert.equal(await p.isVisible('#uykuNotu'),false);
  }
});

const halkaAyar = { ...pxAyar, fw:'5.0.0-rc6', gb:240 };
const dzYazilari = async p => (await kayit(p)).filter(s => /(^|;)dz=|^led=|^gb=/.test(s));

test('rc6 halka düzeni LED sayısıyla tek yazmada gider ve geri okunur', async t => {
  const p = await ac(t, { android:true, ayar: halkaAyar });
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnDizilim');
  assert.deepEqual(await p.locator('#dz option').evaluateAll(els => els.map(el => el.value)),
    ['0','1','2','3','4','5']);
  assert.ok(await p.isVisible('#gb'));
  await p.selectOption('#dz', '4');
  await p.waitForFunction(() => document.getElementById('ledDurum').textContent.includes('tek halka'));
  assert.deepEqual(await dzYazilari(p), ['led=12;dz=4']);
  assert.deepEqual(await p.evaluate(() => [deney.ayar.led, deney.ayar.dz]), ['12', '4']);
  assert.deepEqual(await p.evaluate(() => { const l = document.getElementById('led'); return [l.max, l.step, l.value]; }),
    ['24', '4', '12']);
  // Halkada çubuk yönleri ve yumuşatma görünmez, renk dengesi tek gruptur.
  assert.ok(!await p.isVisible('#ozelYon'));
  assert.ok(!await p.isVisible('#df'));
  await panelAc(p, 'Cihaz', '#wbCubuklar');
  assert.equal(await p.locator('#wbCubuklar button').count(), 1);
  assert.equal(await p.textContent('#wbEtiket'), 'Halka');
  // Halkada LED sayısı değişikliği de düzenle birlikte gönderilir.
  await p.fill('#led', '16');
  await p.waitForFunction(() => window.deney.ayar.led === '16');
  assert.deepEqual((await dzYazilari(p)).at(-1), 'led=16;dz=4');
  await p.click('#btnDizilim');
  await bekle(p, 'OK:DIZILIM_TEST');
  assert.match(await p.textContent('#dizilimNot'), /ilk LED yeşil/);
});

test('halkadan çubuğa dönüşte LED sayısı 8in katına çekilir', async t => {
  const p = await ac(t, { ayar: { ...halkaAyar, led:12, dz:4 } });
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnDizilim');
  assert.equal(await p.inputValue('#led'), '12');
  await p.selectOption('#dz', '0');
  await p.waitForFunction(() => window.deney.ayar.dz === '0');
  assert.deepEqual(await dzYazilari(p), ['led=16;dz=0;ym=9']);
  assert.equal(await p.inputValue('#led'), '16');
});

test('güç sınırı yalnız destekleyen lambada görünür ve kaydedilir', async t => {
  const p = await ac(t, { ayar: halkaAyar });
  await giris(p);
  await panelAc(p, 'Cihaz', '#gb');
  await p.fill('#gb', '500');
  await p.waitForFunction(() => window.deney.ayar.gb === '500');
  assert.equal(await p.textContent('#vGb'), '~500 mA');
  assert.deepEqual(await dzYazilari(p), ['gb=500']);
  // Eski sürümde ne güç sınırı ne halka seçeneği görünür.
  await p.click('#btnBaglan');
  await p.evaluate(() => { delete window.deney.ayar.gb; window.deney.ayar.fw = '5.0.0-rc5'; });
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnDizilim');
  assert.ok(!await p.isVisible('#gb'));
  assert.deepEqual(await p.locator('#dz option').evaluateAll(els => els.map(el => el.value)),
    ['0','1','2','3']);
});

test('eski sürüm halka düzeni bildirirse ayar reddedilir', async t => {
  const p = await ac(t, { ayar: { ...pxAyar, led:12, dz:4 } });
  await p.click('#btnBaglan');
  await pin(p);
  await p.waitForFunction(() => /geçersiz/.test(document.getElementById('baglantiNotu').textContent));
});

// Önceki kaydın yanıtını saymamak için onayı ve okumayı bu yazmadan sonra ara.
const yazmaBitti = (p, yazma, okuma) => p.waitForFunction(([y, o]) => {
  const iz = window.deney.iz, n = iz.lastIndexOf(y);
  const onay = n < 0 ? -1 : iz.indexOf('OK:AYAR', n + 1);
  return onay > 0 && iz.indexOf(o, onay + 1) > 0;
}, [yazma, okuma]);

test('halkadan ayrı yön seçimine dönünce bütün çubukların kutuları gelir', async t => {
  for (const hizli of [true, false]) {
    const p = await ac(t, { ayar: { ...halkaAyar, dz:3 } });
    await giris(p);
    await panelAc(p, 'Cihaz', '#btnDizilim');
    if (hizli) await p.evaluate(() => {
      const dz = document.getElementById('dz');
      for (const v of ['4', '3']) { dz.value = v; dz.dispatchEvent(new Event('change')); }
    });
    else {
      await p.selectOption('#dz', '4');
      await p.waitForFunction(() => window.deney.ayar.dz === '4');
      assert.equal(await p.locator('#cubuklar input').count(), 0);
      await p.selectOption('#dz', '3');
    }
    await yazmaBitti(p, 'led=32;dz=3;ym=9', 'okundu 32');
    assert.equal(await p.inputValue('#led'), '32');
    assert.deepEqual(await p.locator('#cubuklar input').evaluateAll(e => e.map(k => k.checked)), [true,false,false,true]);
    // Dördüncü çubuğun yönü gerçekten değiştirilebilir.
    await p.locator('#cubuklar input').nth(3).uncheck();
    await yazmaBitti(p, 'led=32;dz=3;ym=1', 'okundu 32');
    assert.deepEqual(await p.evaluate(() => [deney.ayar.led, deney.ayar.dz, deney.ayar.ym].map(String)), ['32','3','1']);
    assert.deepEqual(await p.locator('#cubuklar input').evaluateAll(e => e.map(k => k.checked)), [true,false,false,false]);
  }
});

test('tek halkadan çift halkaya geçince 2 × 12 LED yazılır ve iki renk grubu gelir', async t => {
  const p = await ac(t, { ayar: { ...halkaAyar, led:12, dz:4 } });
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnDizilim');
  await p.selectOption('#dz', '5');
  await yazmaBitti(p, 'led=24;dz=5', 'okundu 24');
  await p.waitForFunction(() => document.getElementById('ledDurum').textContent.includes('iki halka × 12'));
  assert.deepEqual(await dzYazilari(p), ['led=24;dz=5']);
  assert.deepEqual(await p.evaluate(() => [deney.ayar.led, deney.ayar.dz].map(String)), ['24', '5']);
  assert.equal(await p.inputValue('#led'), '24');
  await panelAc(p, 'Cihaz', '#wbCubuklar');
  const gruplar = p.locator('#wbCubuklar button');
  assert.equal(await gruplar.count(), 2);
  await gruplar.nth(1).click();
  assert.equal(await p.textContent('#wbEtiket'), '2. halka');
  // Her düzen kendi son sayısını korur.
  await p.fill('#led', '16');
  await yazmaBitti(p, 'led=16;dz=5', 'okundu 16');
  await p.selectOption('#dz', '4');
  await yazmaBitti(p, 'led=12;dz=4', 'okundu 12');
  await p.selectOption('#dz', '5');
  // Aynı komut yukarıda da yazıldı. Önce yeni yazmanın cihaza ulaşmasını bekle.
  await p.waitForFunction(() => window.deney.ayar.dz === '5');
  await yazmaBitti(p, 'led=16;dz=5', 'okundu 16');
  assert.deepEqual([await p.inputValue('#led'), await p.evaluate(() => deney.ayar.led)], ['16', '16']);
});

test('çubuk ve halka arasında hızlı gidip gelince kaydırıcı, cihaz ve geri okuma aynı kalır', async t => {
  const p = await ac(t, { ayar: halkaAyar });
  await giris(p);
  await panelAc(p, 'Cihaz', '#btnDizilim');
  assert.equal(await p.inputValue('#led'), '32');
  // 250 ms beklemeden iki seçim: halkaya geç ve hemen çubuğa dön.
  await p.evaluate(() => {
    const dz = document.getElementById('dz');
    for (const v of ['4', '0']) { dz.value = v; dz.dispatchEvent(new Event('change')); }
  });
  await ayarOkundu(p);
  await p.waitForFunction(() => document.getElementById('ledDurum').textContent.startsWith('Cihazdan'));
  const [kaydirici, cihaz, dz] = [await p.inputValue('#led'),
    ...await p.evaluate(() => [deney.ayar.led, deney.ayar.dz])];
  const okunan = (await kayit(p)).filter(s => s.startsWith('okundu ')).at(-1);
  assert.deepEqual([kaydirici, cihaz, okunan, dz], ['32', '32', 'okundu 32', '0']);
  assert.deepEqual(await dzYazilari(p), ['led=32;dz=0;ym=9']);
  // Halkaya geçip tekrar dönünce son halka sayısı da korunur.
  await p.selectOption('#dz', '4');
  await p.waitForFunction(() => window.deney.ayar.dz === '4');
  await p.fill('#led', '20');
  await p.waitForFunction(() => window.deney.ayar.led === '20');
  await p.selectOption('#dz', '0');
  await p.waitForFunction(() => window.deney.ayar.dz === '0');
  assert.equal(await p.inputValue('#led'), '32');
  await p.selectOption('#dz', '4');
  await p.waitForFunction(() => window.deney.ayar.dz === '4');
  assert.deepEqual([await p.inputValue('#led'), await p.evaluate(() => deney.ayar.led)], ['20', '20']);
});
