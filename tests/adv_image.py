# Verify the ADV application image.
"""Check the ADV app and ensure the S3 touch and ADV builds stay separate."""
from pathlib import Path
import hashlib
import struct
import os

os.chdir(Path(__file__).resolve().parents[1])
build = Path(".pio/build/adv")
binary = Path("release/DPF-Cardputer-ADV.bin")
data = binary.read_bytes()
assert data == (build/"firmware.bin").read_bytes()
assert b"DPF-ADV-CFFB-APP-v1" in data
assert b"Cardputer ADV" in data and b"/settings" in data and b"/ota" in data
assert b"DPF Monitor" in data and b"X-DPF" in data
page = Path("src/adv/portal_page.h").read_text(encoding="utf-8")
html = page[page.index("<!doctype html>"):page.index("</html>")+7]
assert len(html) > 4000 and html.encode("utf-8") in data, "Missing or obsolete web panel"
assert data[0] == 0xE9 and data[3] >> 4 == 3
assert struct.unpack_from("<H",data,12)[0] == 9
assert data[23] == 1 and hashlib.sha256(data[:-32]).digest() == data[-32:]
assert len(data) <= 0x330000
assert binary.with_suffix(".sha256").read_text().split() == [hashlib.sha256(data).hexdigest(),binary.name]
assert (build/"src/adv/main.cpp.o").is_file() and (build/"src/adv/ui.cpp.o").is_file()
assert not (build/"src/main.cpp.o").exists() and not (build/"src/s3/screen.cpp.o").exists()
for line in Path("release/SHA256SUMS.txt").read_text().splitlines():
    digest, filename = line.split()
    assert hashlib.sha256((Path("release")/filename).read_bytes()).hexdigest() == digest
print("PASS: ADV application, 8 MB, ESP32-S3, embedded hash, SHA-256, Waveshare releases intact")
