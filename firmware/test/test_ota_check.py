"""PlatformIO ile aynı ESP bölüm aracını kullanır. Gerçek karta erişmez."""
import os
from pathlib import Path
import unittest

from ota_check import ota_capacity, partition_tool, verify_image

CORE = Path(os.getenv("PLATFORMIO_CORE_DIR", Path.home() / ".platformio"))
FRAMEWORK = CORE / "packages/framework-arduinoespressif32"
BUILD = Path(os.getenv("PLATFORMIO_BUILD_DIR", ".pio/build")) / "pardon_c3"


class OtaChecks(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.tool = partition_tool(FRAMEWORK)
        cls.binary = (BUILD / "partitions.bin").read_bytes()
        cls.image = (BUILD / "firmware.bin").read_bytes()
        cls.version = Path("include/Version.h").read_bytes()

    def capacity(self, data):
        return ota_capacity(self.tool, data, 4 * 1024 ** 2)

    def test_real_build(self):
        verify_image(self.image, self.capacity(self.binary), self.version)
        verify_image(self.image, len(self.image), self.version)
        with self.assertRaises(ValueError):
            verify_image(self.image, len(self.image) - 1, self.version)

    def test_unequal_slots(self):
        # Sadece test verisi. Bir sonraki OTA ters yöne yazabilir.
        for small in ("ota_0", "ota_1"):
            table = self.tool.PartitionTable.from_csv(
                (FRAMEWORK / "tools/partitions/default.csv").read_text())
            next(table.find_by_type("app", small)).size = 0x110000
            self.assertEqual(self.capacity(table.to_binary()), 0x110000)

    def test_missing_or_duplicate_partitions(self):
        for kind, subtype in (("app", "ota_1"), ("data", "ota"), ("data", "nvs")):
            table = self.tool.PartitionTable.from_binary(self.binary)
            table.remove(next(table.find_by_type(kind, subtype)))
            with self.assertRaises(ValueError):
                self.capacity(table.to_binary())
        table = self.tool.PartitionTable.from_binary(self.binary)
        next(table.find_by_type("app", "ota_1")).subtype = 0x10
        with self.assertRaises(ValueError):
            self.capacity(table.to_binary())

    def test_bad_table(self):
        data = bytearray(self.binary)
        data[14] ^= 1
        with self.assertRaises(self.tool.InputError):
            self.capacity(bytes(data))
        with self.assertRaises(self.tool.InputError):
            ota_capacity(self.tool, self.binary, 1024 * 1024)
        table = self.tool.PartitionTable.from_binary(self.binary)
        next(table.find_by_type("app", "ota_1")).offset = 0x10000
        with self.assertRaises(self.tool.InputError):
            self.capacity(table.to_binary())

    def test_wrong_image_or_version(self):
        for data in (b"", self.image[:-1], self.image[:-32] + bytes(32)):
            with self.assertRaises(ValueError):
                verify_image(data, len(self.image), self.version)
        with self.assertRaises(ValueError):
            verify_image(self.image, len(self.image), b'#define LAMP_VERSION "old"')
