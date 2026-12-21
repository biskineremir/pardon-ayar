"""ESP32-C3 OTA dosyasını derlemede üretilen bölüm tablosuna göre denetle."""
from hashlib import sha256
from importlib.util import module_from_spec, spec_from_file_location
from pathlib import Path
import re


def partition_tool(framework):
    # Aynı PlatformIO paketinin CSV → binary dönüştürücüsünü ters yönde kullan.
    spec = spec_from_file_location("gen_esp32part", Path(framework) / "tools/gen_esp32part.py")
    tool = module_from_spec(spec)
    spec.loader.exec_module(tool)
    tool.offset_part_table = 0x8000  # ESP32-C3 Arduino profili
    return tool


def ota_capacity(tool, binary, flash_bytes):
    table = tool.PartitionTable.from_binary(binary)
    table.verify()
    table.verify_size_fits(flash_bytes)
    if any(not p.size or p.size % 4096 for p in table):
        raise ValueError("Bölüm boyutları tam flash sektörü olmalı.")
    if not any(table.find_by_type("data", "ota")):
        raise ValueError("OTA seçim kaydı eksik.")
    nvs = table.find_by_name("nvs")
    if not nvs or nvs not in table.find_by_type("data", "nvs"):
        raise ValueError("Ayarlar için nvs bölümü eksik.")
    # İki yönde de güncelleme yapılabilmeli. Etiketler serbest, alt türler sabit.
    slots = [p for p in table if p.type == tool.APP_TYPE and 0x10 <= p.subtype <= 0x1f]
    if sorted(p.subtype for p in slots) != [0x10, 0x11]:
        raise ValueError("Tam olarak birer ota_0 ve ota_1 uygulama bölümü gerekli.")
    return min(p.size for p in slots)


def verify_image(image, capacity, version_header):
    if len(image) > capacity:
        raise ValueError(f"OTA dosyası {len(image)} bayt. Küçük OTA bölümü {capacity} bayt.")
    version = re.search(rb'^#define\s+LAMP_VERSION\s+"([^"]+)"', version_header, re.MULTILINE)
    if (len(image) < 336 or len(image) % 16 or image[0] != 0xe9
            or int.from_bytes(image[12:14], "little") != 5
            or image[32:36] != bytes.fromhex("3254cdab")
            or not version or image[48:80].split(b"\0")[0] != version.group(1)
            or image[80:112].split(b"\0")[0] != b"pardon_lamba"
            or image[23] != 1 or sha256(image[:-32]).digest() != image[-32:]):
        raise ValueError("ESP32-C3 uygulama kimliği, sürüm veya bütünlük kontrolü başarısız.")
