from pathlib import Path
from runpy import run_path

Import("env")
# Arduino SDK varsayılan olarak bağlayıcıda LTO'yu devre dışı bırakır.
env.Replace(LINKFLAGS=[opt for opt in env["LINKFLAGS"] if opt != "-fno-lto"])
env.Append(LINKFLAGS=["-msave-restore", "-flto=auto", "-fuse-linker-plugin"])


def check_ota(source, target, env):
    project = Path(env.subst("$PROJECT_DIR"))
    check = run_path(str(project / "ota_check.py"))
    framework = env.PioPlatform().get_package_dir("framework-arduinoespressif32")
    tool = check["partition_tool"](framework)
    partitions = Path(env.subst("$BUILD_DIR/partitions.bin")).read_bytes()
    flash = tool.parse_int(env.GetProjectOption("board_upload.flash_size").removesuffix("B"))
    capacity = check["ota_capacity"](tool, partitions, flash)
    image = Path(str(target[0])).read_bytes()
    check["verify_image"](image, capacity, (project / "include/Version.h").read_bytes())
    print(f"OTA doğrulandı. {len(image)} / {capacity} bayt. Boş alan {capacity - len(image)} bayt.")


image_path = "$BUILD_DIR/${PROGNAME}.bin"
env.Depends(image_path, ["$BUILD_DIR/partitions.bin", "$PROJECT_DIR/ota_check.py", "$PROJECT_DIR/optimize.py"])
env.AddPostAction(image_path, check_ota)
