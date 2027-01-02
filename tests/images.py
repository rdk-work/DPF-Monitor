# Check the flash layout and firmware hashes.
"""Check the released files against the actual PlatformIO build."""
from pathlib import Path
import hashlib
import struct
import os

os.chdir(Path(__file__).resolve().parents[1])
folder = Path("release")
build = Path(".pio/build/waveshare_s3_2")
parts = {}
for line in (folder / "layout-0.31.txt").read_text().splitlines():
    offset, size, name = line.split()
    parts[name] = (int(offset, 16), int(size))
assert set(parts) == {"bootloader.bin", "partitions.bin", "boot_app0.bin", "firmware.bin"}
app = (build / "firmware.bin").read_bytes()
full = (folder / "dpf-0.31-waveshare-s3-2-full-0x0.bin").read_bytes()
app_offset, _ = parts["firmware.bin"]
assert (folder / f"dpf-0.31-waveshare-s3-2-app-0x{app_offset:X}.bin").read_bytes() == app
assert len(full) == app_offset + len(app)
for image in [app, full]:
    assert image[0] == 0xE9 and struct.unpack_from("<H", image, 12)[0] == 9  # ESP32-S3
assert full[3] >> 4 == 4  # 16 MB flash in bootloader header
core = Path(os.environ.get("PLATFORMIO_CORE_DIR", Path.home()/".platformio"))
framework = Path(os.environ.get("PLATFORMIO_PACKAGES_DIR", core/"packages")) / "framework-arduinoespressif32"
end = 0
for name, (addr, size) in sorted(parts.items(), key=lambda item: item[1][0]):
    source = framework/"tools/partitions"/name if name == "boot_app0.bin" else build/name
    assert addr >= end and full[end:addr] == bytes([255]) * (addr-end)
    assert source.read_bytes() == full[addr:addr+size]
    end = addr+size
lines = (folder/"SHA256SUMS-0.31.txt").read_text().splitlines()
assert len(lines) == 2
for line in lines:
    digest, filename = line.split()
    assert hashlib.sha256((folder/filename).read_bytes()).hexdigest() == digest
print("PASS: ESP32-S3, 16 MB, 4 images, offsets, gaps, app and SHA-256")

page=Path("src/s3/portal_page.h").read_text(encoding="utf8")
assert page[page.index("<!doctype html>"):page.index("</html>")+7].encode("utf8") in app
assert b"DPF-WS29667-CFFB-APP-v1" in app and b"DPF-ADV-CFFB-APP-v1" not in app
assert b"VOLKSWAGEN" not in app and b"0.31 TEST" in app and b"alarm_dpf" in app and b"WYPALANIE" in app
assert app[23]==1 and hashlib.sha256(app[:-32]).digest()==app[-32:]
assert app[3]>>4==4 and not (build/"src/adv/main.cpp.o").exists()
print("PASS: Waveshare portal, neutral startup, alarm, logger and app digest")

assert b"English" in app and b"Polski" in app and b"/language" in app
assert b"WS31 ready" in app and b"wifiPin" in app
assert b"WS14 FSPI RGBW" not in app and b"SW white" not in app
for tag in (b"TRP", b"REG", b"ECU", b"ms;start_ms;alarm_dpf;alarm_temp", b"csvMode", b"CSV OFF"):
    assert tag in app
print("PASS: 0.31 startup, CSV and Wi-Fi configuration")

for tag in (b"ATSH7DF", b"ATSH7E1", b"19020D", b"020200", b"0104", b"14FFFFFF"):
    assert tag in app
for tag in (b"OBDex", b"ATSH70E", b"222A26", b"1902FF", b"Auto-Scan"):
    assert tag not in app
print("PASS: combined scan, no legacy VAG scan or OBDex")

for label in ("Silnik UDS","Skrzynia UDS","Ostatni skan","Last scan","DTC_LAST.csv"):
    assert label.encode() in app
assert all(x not in page.lower() for x in ("obdex","searchdtc","/database","/dtc?"))
print("PASS: UDS labels and refreshed PL/EN portal")

screen=Path("src/s3/screen.cpp").read_text(encoding="utf8")
assert "CFFB" not in screen+page and "2.0 TDI" not in screen+page
assert 'x==76?"EGT"' not in screen
print("PASS: model-neutral Waveshare display, legacy OTA marker retained")
