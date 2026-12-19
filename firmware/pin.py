"""Her yerel derleme klasörü için ayrı başlangıç PIN'i. Hiçbir zaman günlüğe yazma."""
from pathlib import Path
import secrets
import os
import re

Import("env")
root = Path(env.subst("$PROJECT_DIR"))
pin_file = root / "initial-pin.txt"
if not pin_file.exists():
    with os.fdopen(os.open(pin_file, os.O_WRONLY | os.O_CREAT | os.O_EXCL, 0o600), "w") as f:
        f.write(str(10000000 + secrets.randbelow(90000000)) + "\n")
pin = pin_file.read_text().strip()
if not re.fullmatch("[0-9]{8}", pin):
    raise ValueError("initial-pin.txt tam sekiz rakam içermeli.")
header = root / "include" / "LocalPin.h"
content = '#pragma once\n#define LAMP_INITIAL_PIN "' + pin + '"\n'
if not header.exists() or header.read_text() != content:
    with os.fdopen(os.open(header, os.O_WRONLY | os.O_CREAT | os.O_TRUNC, 0o600), "w") as f:
        f.write(content)
