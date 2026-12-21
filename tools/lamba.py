"""Mac/Linux, Python 3.12. Kurulum: python3 -m pip install 'bleak>=1.0'."""
import argparse
import asyncio
import getpass
import logging
from pathlib import Path
import re
import warnings

if __package__:
    from . import gecis
else:
    import gecis


def uuid(n):
    return f"7a6b000{n}-5c1e-4b8e-9f3a-2d1c0e7f9a10"


def alanlar(veri):
    return dict(x.split("=", 1) for x in veri.decode().strip("\0").split(";") if "=" in x)


async def bul():
    from bleak import BleakScanner

    bulunan = await BleakScanner.discover(timeout=8, return_adv=True, service_uuids=[uuid(1)])
    aday = [cihaz for cihaz, ilan in bulunan.values()
            if uuid(1) in ilan.service_uuids
            and re.match(r"^Pardon(?: |$)", ilan.local_name or "")]
    if not aday:
        raise SystemExit("Pardon lambası görünmüyor. Görünür duruma getirip tekrar dene.")
    if len(aday) != 1:
        raise SystemExit("Birden fazla lamba var. Yalnızca hedef lambayı görünür bırak.")
    return aday[0]


async def calistir(sec):
    from bleak import BleakClient

    cihaz = await bul()
    async with BleakClient(cihaz, services=[uuid(1)], timeout=15) as bag:
        servis = bag.services.get_service(uuid(1))
        if not servis:
            raise SystemExit("Lamba servisi doğrulanamadı.")
        ayar, durum, komut, ota = [servis.get_characteristic(uuid(i)) for i in range(2, 6)]
        for ad, kanal in zip(("Ayar", "Durum", "Komut", "OTA"), (ayar, durum, komut, ota)):
            print(ad, ", ".join(kanal.properties) if kanal else "yok")
        bilgi = alanlar(await bag.read_gatt_char(durum)) if durum else {}
        print("Pil", bilgi.get("pil", "—"), "V · Mod", bilgi.get("mod", "—"))
        if not (sec.ayar or sec.led32 or sec.yon_testi or sec.yedek or sec.tasi):
            print("Sürüm", bilgi.get("fw", "için --ayar ile PIN gir."))
            return
        if not ayar or not komut:
            raise SystemExit("Ayar veya komut kanalı yok.")

        cevaplar = asyncio.Queue()
        await bag.start_notify(komut, lambda _, veri: cevaplar.put_nowait(bytes(veri).strip(b"\0 ")))

        async def gonder(kanal, veri, beklenen):
            async with asyncio.timeout(10):
                await bag.write_gatt_char(kanal, veri, response=True)
                cevap = await cevaplar.get()
            if cevap == b"HATA:PIN":
                raise SystemExit("PIN kabul edilmedi.")
            if cevap != beklenen:
                raise SystemExit("Lamba işlemi onaylamadı. İşlem durduruldu.")

        with warnings.catch_warnings():
            warnings.simplefilter("error", getpass.GetPassWarning)
            pin = getpass.getpass("Lamba PIN’i: ")
        if not re.fullmatch("[0-9]{4,8}", pin):
            raise SystemExit("PIN 4–8 rakam olmalı.")
        await gonder(komut, b"PIN:" + pin.encode(), b"OK:PIN")
        del pin
        async def oku():
            return alanlar(await bag.read_gatt_char(ayar))

        async def yaz(veri):
            await gonder(ayar, veri, b"OK:AYAR")

        a = await oku()
        if sec.yedek:
            return gecis.yedekle(sec.yedek, cihaz.address, a)
        if sec.tasi:
            return await gecis.tasi(sec.tasi, cihaz.address, a, yaz, oku)
        # rc6 halka düzeninde 8-24 arası 4'ün katları da geçerlidir.
        if a.get("led") not in {str(n) for n in range(8, 65, 4)}:
            raise SystemExit("LED ayarı okunamadı.")
        if sec.led32 and a["led"] != "32":
            # Halkadan çubuğa dönerken düzen ve sayı birlikte gönderilmeli.
            await yaz(b"led=32;dz=3" if a.get("dz") in {"4", "5"} else b"led=32")
            a = await oku()
            if a.get("led") != "32":
                raise SystemExit("32 LED doğrulanamadı. Yön testi yapılmadı.")
        print("Sürüm", a.get("fw", "—"), "· LED", a["led"], "· Efekt", a.get("ef", "—"),
              "· RGB", "/".join(a.get(k, "—") for k in ("sr", "sg", "sb")),
              "· Dizilim", a.get("dz", "—"))
        if sec.yon_testi:
            await gonder(komut, b"DIZILIM_TEST", b"OK:DIZILIM_TEST")
            print("4 saniye boyunca her çubuğun altı yeşil, üstü kırmızı olmalı.")


def secenekleri_oku(argv=None):
    parser = argparse.ArgumentParser(description="Tek Pardon lambasını bul ve durumunu oku.",
                                     allow_abbrev=False)
    parser.add_argument("--ayar", action="store_true", help="PIN ile ayarları ve sürümü oku")
    parser.add_argument("--led32", action="store_true", help="PIN ile 32 LED ayarla ve doğrula")
    parser.add_argument("--yon-testi", action="store_true", help="PIN ile çubuk yönlerini test et")
    gecis_grubu = parser.add_mutually_exclusive_group()
    gecis_grubu.add_argument("--yedek", type=Path, metavar="DOSYA",
                             help="4.3.3-idf ortak ayarlarını yeni bir .pardon.json dosyasına yaz")
    gecis_grubu.add_argument("--tasi", type=Path, metavar="DOSYA",
                             help="Aynı lambada rc4/rc5 üzerine onayla taşı (.pardon.json)")
    secenekler, bilinmeyen = parser.parse_known_args(argv)
    if bilinmeyen:
        parser.error("Bilinmeyen seçenek. PIN yalnızca gizli giriş ekranına yazılabilir.")
    yol = secenekler.yedek or secenekler.tasi
    if yol:
        if secenekler.ayar or secenekler.led32 or secenekler.yon_testi:
            parser.error("--yedek ve --tasi tek başına kullanılır.")
        if not yol.name.endswith(".pardon.json"):
            parser.error("Dosya adı .pardon.json ile bitmeli.")
    return secenekler


if __name__ == "__main__":
    logging.disable(logging.CRITICAL)  # Bluetooth hata ayıklama kayıtlarına PIN yazılmasın.
    secenekler = secenekleri_oku()
    try:
        asyncio.run(calistir(secenekler))
    except (KeyboardInterrupt, EOFError, getpass.GetPassWarning):
        raise SystemExit("Gizli giriş yapılamadı veya işlem iptal edildi.") from None
    except TimeoutError:
        raise SystemExit("Yanıt süresi doldu. Yeniden bağlanıp ayarı kontrol et.") from None
    except Exception:
        raise SystemExit("Bluetooth işlemi tamamlanamadı. Bağlantıyı ve izinleri kontrol et.") from None
