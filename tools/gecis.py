"""4.3.3-idf'ten aynı lambaya, yalnız ortak BLE ayarlarını taşı."""
import asyncio
import hashlib
import json
import os
import re
import sys

KAYNAK = "4.3.3-idf"
HEDEFLER = {"5.0.0-rc4", "5.0.0-rc5", "5.0.0-rc6"}

# firmware/include/LampConfig.h • Config::field. Yeni alanlar kendiliğinden eklenmez.
ARALIK = {
    "sr": range(256), "sg": range(256), "sb": range(256), "sp": range(256),
    "kp": range(10, 256), "ef": range(7), "eh": range(1, 11), "ses": range(2),
    "onay": range(500, 5001, 100), "gec": range(30, 1801, 30),
    "led": range(8, 65, 8), "dz": range(4),
}
ALANLAR = ("ad", *ARALIK)


def dogrula(ayar, *, eski=False):
    if not isinstance(ayar, dict) or set(ayar) != set(ALANLAR):
        raise SystemExit("Eksik veya beklenmeyen ayar alanı.")
    ad = ayar["ad"]
    if (not isinstance(ad, str) or not ad.isprintable() or ";" in ad or "=" in ad
            or not 1 <= len(ad.encode()) <= 20):
        raise SystemExit("Masa adı geçersiz. En fazla 20 UTF-8 baytı olmalı.")
    for alan, aralik in ARALIK.items():
        if type(ayar[alan]) is not int or ayar[alan] not in aralik:
            raise SystemExit(f"Geçersiz ayar: {alan}")
    if eski and ayar["dz"] == 3:
        raise SystemExit("4.3.3-idf çubuğa özel yön maskesi kullanmaz.")
    return ayar


def ortak(ble):
    ayar = {"ad": ble.get("ad")}
    for alan in ARALIK:
        deger = ble.get(alan)
        if not isinstance(deger, str) or not re.fullmatch("[0-9]{1,8}", deger):
            raise SystemExit(f"Ayar okunamadı: {alan}")
        ayar[alan] = int(deger)
    return dogrula(ayar, eski=ble.get("fw") == KAYNAK)


def kimlik(adres):
    if not adres or not adres.strip():
        raise SystemExit("Bluetooth cihaz kimliği okunamadı.")
    return hashlib.sha256(adres.strip().upper().encode()).hexdigest()


def yedekle(yol, adres, ble):
    if ble.get("fw") != KAYNAK:
        raise SystemExit(f"Yalnız {KAYNAK} yedeklenebilir.")
    veri = {"kaynak": KAYNAK, "cihaz": kimlik(adres), "ayar": ortak(ble)}
    try:
        with open(yol, "x", encoding="utf-8", opener=lambda p, f: os.open(p, f, 0o600)) as dosya:
            json.dump(veri, dosya, ensure_ascii=False, indent=2)
    except FileExistsError:
        raise SystemExit("Bu dosya zaten var. Yeni bir ad seç.") from None
    except OSError:
        raise SystemExit("Yedek yazılamadı. Dosya yolunu ve izinleri kontrol et.") from None
    print("Ortak ayarlar kaydedildi. PIN, pil ölçümü ve kalibrasyon yedekte yok.")


def benzersiz(ciftler):
    veri = dict(ciftler)
    if len(veri) != len(ciftler):
        raise SystemExit("Yedekte tekrarlanan alan var.")
    return veri


async def tasi(yol, adres, ble, yaz, oku):
    if ble.get("fw") not in HEDEFLER:
        raise SystemExit("Yalnız 5.0.0-rc4 veya 5.0.0-rc5 üzerine taşınabilir.")
    mevcut = ortak(ble)
    try:
        with open(yol, encoding="utf-8") as dosya:
            veri = json.load(dosya, object_pairs_hook=benzersiz)
    except (OSError, ValueError, RecursionError):
        raise SystemExit("Yedek okunamadı.") from None
    if (not isinstance(veri, dict) or veri.keys() != {"kaynak", "cihaz", "ayar"}
            or veri["kaynak"] != KAYNAK or veri["cihaz"] != kimlik(adres)):
        raise SystemExit("Kaynak sürüm veya cihaz eşleşmedi. Aynı bilgisayarı ve lambayı kullan.")
    ayar = dogrula(veri["ayar"], eski=True)
    if ayar == mevcut:
        print("Ortak ayarlar zaten aynı. Yazma yapılmadı.")
        return
    print(f"{KAYNAK} → {ble['fw']} · {mevcut['ad']} · Değişecek ayarlar")
    for alan in ALANLAR:
        if mevcut[alan] != ayar[alan]:
            print(f"  {alan}: {mevcut[alan]} → {ayar[alan]}")
    print("PIN, pil ölçümü ve kalibrasyon değişmeyecek.")
    if not sys.stdin.isatty() or await asyncio.to_thread(input, "Onaylamak için TASI yaz: ") != "TASI":
        raise SystemExit("Onay verilmedi. Yazma yapılmadı.")
    await yaz(";".join(f"{k}={ayar[k]}" for k in ALANLAR).encode())
    sonra = await oku()
    if sonra.get("fw") != ble["fw"] or ortak(sonra) != ayar:
        raise SystemExit("Yazma sonrası doğrulama başarısız. Ayarları yeniden oku.")
    print("Ortak ayarlar taşındı ve lambadan geri okunarak doğrulandı.")
