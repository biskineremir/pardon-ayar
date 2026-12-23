"""BLE gerektirmez. Depo kökünden python3.12 -m unittest discover -s tools"""
import contextlib
import io
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import AsyncMock, patch

if __package__:
    from . import gecis, lamba
else:
    import gecis
    import lamba


ESKI = dict(ad="Köşe", sr="0", sg="17", sb="255", sp="50", kp="10", ef="6", eh="10",
            ses="1", onay="1500", gec="1800", led="32", dz="2", fw="4.3.3-idf",
            pin="gizli", po="1", wb="renk", kal="eksen", ym="9")
YENI = dict(ESKI, fw="5.0.0-rc4", ad="Masa 1", po="0", led="8")


class GecisTest(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        self.yol = Path(self.enterContext(tempfile.TemporaryDirectory())) / "masa.pardon.json"
        self.cikti = self.enterContext(contextlib.redirect_stdout(io.StringIO()))
        self.onay = self.enterContext(patch("builtins.input", return_value="TASI"))
        self.terminal = self.enterContext(patch("sys.stdin.isatty", return_value=True))
        self.yaz = AsyncMock()
        self.oku = AsyncMock(return_value=dict(YENI, ad="Köşe", led="32"))
        gecis.yedekle(self.yol, "Cihaz-A", ESKI)

    async def aktar(self, adres="Cihaz-A", hedef=YENI):
        await gecis.tasi(self.yol, adres, hedef, self.yaz, self.oku)

    def test_dosya(self):
        self.assertEqual(self.yol.stat().st_mode & 0o777, 0o600)
        once = self.yol.read_text()
        with self.assertRaises(SystemExit):
            gecis.yedekle(self.yol, "Cihaz-B", ESKI)
        self.assertEqual(self.yol.read_text(), once)
        self.assertNotIn("Cihaz-A", once)
        self.assertEqual(set(json.loads(once)["ayar"]), set(gecis.ALANLAR))
        self.assertNotIn("gizli", once)

    def test_gecersiz_ble(self):
        for fark in [dict(fw="4.3.3"), dict(ad="ç"*11), dict(ad=""), dict(ad="a=b"),
                     dict(ad="a;b"), dict(ad="a\nb"), dict(ses="2"), dict(sg="²"),
                     dict(kp="9"), dict(eh="0"), dict(ef="7"), dict(dz="3"), dict(dz="4"),
                     dict(led="31"), dict(sp="256"), dict(gec="31"), dict(onay="555")]:
            with self.subTest(fark=fark), self.assertRaises(SystemExit):
                gecis.yedekle(self.yol.with_name("yeni.pardon.json"), "Cihaz-A", ESKI | fark)
        with self.assertRaises(SystemExit):
            gecis.ortak({})

    async def test_tek_yazim_ve_geri_okuma(self):
        for fw in ("5.0.0-rc4", "5.0.0-rc5"):
            self.oku.return_value["fw"] = fw
            await self.aktar(hedef=YENI | {"fw": fw})
            self.yaz.assert_awaited_once_with(
                "ad=Köşe;sr=0;sg=17;sb=255;sp=50;kp=10;ef=6;eh=10;ses=1;onay=1500;gec=1800;led=32;dz=2".encode())
            self.oku.assert_awaited_once()
            self.yaz.reset_mock()
            self.oku.reset_mock()
        self.assertNotIn("gizli", self.cikti.getvalue())

    async def test_maskeli_hedef(self):
        await self.aktar(hedef=YENI | {"dz": "3", "ym": "13"})
        veri = self.yaz.await_args.args[0]
        self.assertIn(b"dz=2", veri)
        self.assertNotIn(b"ym=", veri)

    async def test_red(self):
        for fark in [dict(adres="Cihaz-B"), dict(hedef=ESKI), dict(hedef=YENI | {"fw": "5.0.0"})]:
            with self.assertRaises(SystemExit):
                await self.aktar(**fark)
        await self.aktar(hedef=self.oku.return_value)
        self.terminal.return_value = False
        with self.assertRaises(SystemExit):
            await self.aktar()
        self.onay.assert_not_called()
        self.terminal.return_value = True
        self.onay.return_value = "hayır"
        with self.assertRaises(SystemExit):
            await self.aktar()
        self.yaz.assert_not_awaited()

    async def test_bozuk_yedek(self):
        veri = json.loads(self.yol.read_text())
        for fark in [dict(pin="gizli"), dict(po=1), dict(ad="a;po=1"), dict(led="32"),
                     dict(dz=3), dict(led=72), dict(ses=True), dict(ef=0.5), dict(gec=75)]:
            self.yol.write_text(json.dumps(veri | {"ayar": veri["ayar"] | fark}))
            with self.subTest(fark=fark), self.assertRaises(SystemExit):
                await self.aktar()
        for metin in ["{", '{"ad":1,"ad":2}', json.dumps(veri | {"kaynak": "4.3"})]:
            self.yol.write_text(metin)
            with self.assertRaises(SystemExit):
                await self.aktar()
        self.onay.assert_not_called()
        self.yaz.assert_not_awaited()

    async def test_uyusmayan_geri_okuma_tekrarlanmaz(self):
        self.oku.return_value = YENI
        with self.assertRaisesRegex(SystemExit, "doğrulama"):
            await self.aktar()
        self.yaz.assert_awaited_once()

    def test_cli(self):
        cli = lamba.secenekleri_oku
        self.assertTrue(cli(["--led32", "--yon-testi"]).yon_testi)
        for sec in ("--yedek", "--tasi"):
            for diger in (["--led32"], ["--ayar"], ["--yon-testi"], ["--tasi", str(self.yol)]):
                if sec == diger[0]:
                    continue
                with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                    cli([sec, str(self.yol), *diger])
            with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                cli([sec, "sade.json"])
