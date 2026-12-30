# Eksport obrazu aplikacji po kompilacji dla ADV.
"""Export only the ESP application image. Never merge flash or touch the board."""
from pathlib import Path
import hashlib
Import("env")


def export_adv(source, target, env):
    data = Path(str(target[0])).read_bytes()
    if data[0] != 0xE9 or data[12:14] != bytes([9, 0]) or data[3] >> 4 != 3:
        raise ValueError("Expected ESP32-S3, 8 MB flash")
    if len(data) > 0x330000:
        raise ValueError("Application exceeds default 8 MB OTA slot")
    release = Path(env.subst("$PROJECT_DIR")) / "release"
    release.mkdir(exist_ok=True)
    path = release / "DPF-Cardputer-ADV.bin"
    path.write_bytes(data)
    path.with_suffix(".sha256").write_text(hashlib.sha256(data).hexdigest() + "  " + path.name + "\n", encoding="ascii")
    print("ADV application:", path.name, len(data), "bytes")


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", export_adv)
