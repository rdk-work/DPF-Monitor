# Przygotowanie obrazów APP i FULL oraz sum SHA-256 dla Waveshare.
"""Assemble the exact PlatformIO upload layout without opening a serial port."""
from pathlib import Path
import hashlib
import struct
Import("env")


def release(source, target, env):
    app = Path(str(target[0]))
    offset = int(env.subst("$ESP32_APP_OFFSET"), 0)
    inputs = [(int(env.subst(str(a)), 0), Path(env.subst(str(f))))
              for a, f in env["FLASH_EXTRA_IMAGES"]]
    inputs.append((offset, app))
    partition = next(p for _, p in inputs if p.name == "partitions.bin").read_bytes()
    entries = [struct.unpack_from("<HBBII", partition, i)
               for i in range(0, len(partition)-31, 32)]
    if not any(magic == 0x50AA and t == 0 and sub in (0, 16) and
               pos == offset and size >= app.stat().st_size
               for magic, t, sub, pos, size in entries):
        raise ValueError("Application does not fit configured partition layout")
    merged = bytearray()
    layout = []
    for address, path in sorted(inputs):
        data = path.read_bytes()
        if address < len(merged) or address + len(data) > 16 * 1024**2:
            raise ValueError("Invalid image layout")
        merged.extend(b"\xff" * (address - len(merged)))
        merged.extend(data)
        layout.append(f"0x{address:06X}  {len(data):8d}  {path.name}")
    folder = Path(env.subst("$PROJECT_DIR")) / "release"
    folder.mkdir(exist_ok=True)
    hashes = []
    for kind, address, data in [("app", offset, app.read_bytes()), ("full", 0, merged)]:
        path = folder / f"dpf-0.17-waveshare-s3-2-{kind}-0x{address:X}.bin"
        path.write_bytes(data)
        hashes.append(hashlib.sha256(data).hexdigest() + "  " + path.name)
    (folder / "SHA256SUMS-0.17.txt").write_text("\n".join(hashes) + "\n", encoding="ascii")
    (folder / "layout-0.17.txt").write_text("\n".join(layout) + "\n", encoding="ascii")
    print("\n".join(layout))


env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", release)
