# Uruchamianie zestawu testów na komputerze.
"""Build the portable code on the host. No serial, network or target required."""
import argparse
import csv
import os
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--zig", type=Path)
opts = parser.parse_args()
compiler = [str(opts.zig.resolve()), "c++"] if opts.zig else [os.getenv("CXX", "g++")]
os.chdir(Path(__file__).resolve().parents[1])
Path(".pio").mkdir(exist_ok=True)
common = ["-std=c++17", "-Wall", "-Wextra", "-Werror", "-Isrc",
          "src/core/elm.cpp", "src/core/monitor.cpp"]
for program, extra in [("smart", []), ("check", []), ("regen", []), ("cffb", []), ("ui", ["src/s3/screen.cpp"]),
                       ("adv", ["src/adv/ui.cpp"]),
                       ("ble", ["-Itests/fakes", "src/ble/transport.cpp"])]:
    exe = Path(".pio") / (program + (".exe" if os.name == "nt" else ""))
    subprocess.run(compiler + common + ["tests/" + program + ".cpp", *extra, "-o", str(exe)], check=True)
    subprocess.run([str(exe.resolve())], check=True)
    if program=="ble":
        subprocess.run([str(exe.resolve()),"auto"], check=True)
        subprocess.run([str(exe.resolve()),"auto","off"], check=True)

# The BLE transport must remain the only sender.
source = [p for p in Path("src").rglob("*") if p.suffix in (".h", ".cpp")]
sites = [p.as_posix() for p in source for line in p.read_text(encoding="utf-8").splitlines()
         if "writeValue(" in line]
assert sites == ["src/ble/transport.cpp"], sites
transport = Path(sites[0]).read_text(encoding="utf-8")
assert "if (!allowed(cmd," in transport and "command(cmd)" in transport
assert "Serial.read" not in "".join(p.read_text(encoding="utf-8") for p in source)
if Path("docs/porownanie.csv").is_file():
    with open("docs/porownanie.csv", encoding="utf-8", newline="") as file:
        rows = list(csv.reader(file, delimiter=";"))
    assert len(rows) == 5 and all(len(row) == len(rows[0]) for row in rows)
    assert sorted(r[5] for r in rows[1:]) == ["22114E", "22114F", "221ABE", "222609"]
for path in ("src/main.cpp", "src/s3/portal.h"):
    code=Path(path).read_text(encoding="utf-8")
    assert all(x not in code.replace("UPLOAD_FILE_WRITE","") for x in ("SD.remove(", "SD.format(", "SD.rename(", "FILE_WRITE"))
    for line in code.splitlines():
        if "SD.begin(" in line:
            assert "false" in line
assert "SD.open(path,FILE_APPEND)" in Path("src/main.cpp").read_text(encoding="utf-8")
print("PASS: transport, command source, CSV and append-only SD")
