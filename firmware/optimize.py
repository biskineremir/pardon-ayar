from pathlib import Path
from hashlib import sha256

Import("env")
# Arduino SDK varsayılan olarak bağlayıcıda LTO'yu devre dışı bırakır.
env.Replace(LINKFLAGS=[opt for opt in env["LINKFLAGS"] if opt != "-fno-lto"])
env.Append(LINKFLAGS=["-flto=auto", "-fuse-linker-plugin"])


def verify_image(source, target, env):
    # PlatformIO'nun boyut tahminine ek olarak gerçek OTA dosyasını da denetle.
    image = Path(str(target[0])).read_bytes()
    if len(image) > 0x140000:
        raise RuntimeError("Uygulama imajı default.csv OTA alanına sığmıyor.")
    if (image[0] != 0xe9 or int.from_bytes(image[12:14], "little") != 5
            or image[80:112].split(b"\0")[0] != b"pardon_lamba"
            or image[23] != 1 or sha256(image[:-32]).digest() != image[-32:]):
        raise RuntimeError("ESP32-C3 uygulama kimliği veya bütünlük kontrolü başarısız.")
    print("OTA dosyası doğrulandı. Boş alan", 0x140000 - len(image), "bayt.")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", verify_image)
