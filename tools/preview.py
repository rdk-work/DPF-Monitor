# Tworzenie podglądu z klatek zapisanych przez symulator.
from pathlib import Path
from struct import pack
import zlib
def chunk(tag,body):
 return pack(">I",len(body))+tag+body+pack(">I",zlib.crc32(tag+body))
def raster(name):
 b=Path(".pio",name+".bmp").read_bytes()
 assert len(b)==54+240*320*3
 rgb=bytearray(len(b)-54)
 for i in range(3): rgb[i::3]=b[56-i::3]
 return zlib.compress(b"".join(b"\0"+rgb[j*720:j*720+720] for j in reversed(range(320))))
frames=[("anim%03d"%i,55) for i in range(56)]+[("ws-normal",1800),("ws-menu",1500),("ws-near",1400),("ws-warm",1400)]+[("anim%03d"%i,140) for i in range(56,80)]
out=bytearray(b"\x89PNG\r\n\x1a\n")
out+=chunk(b"IHDR",pack(">IIBBBBB",240,320,8,2,0,0,0))
out+=chunk(b"acTL",pack(">II",len(frames),0))
n=0
for name,ms in frames:
 out+=chunk(b"fcTL",pack(">IIIIIHHBB",n,240,320,0,0,ms,1000,0,0))
 n+=1
 if n==1:out+=chunk(b"IDAT",raster(name))
 else:
  out+=chunk(b"fdAT",pack(">I",n)+raster(name))
  n+=1
out+=chunk(b"IEND",b"")
assert out.count(b"fcTL")==84
Path("docs/Waveshare-0.12.png").write_bytes(out)
import base64
Path("docs/Podglad-0.12.html").write_text("""<!doctype html><html lang="pl"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><title>DPF Monitor 0.12</title><style>body{background:#090c12;color:white;font:16px system-ui;display:grid;place-items:center;min-height:96vh}main{text-align:center}img{border:10px solid #202531;border-radius:20px;width:min(78vw,360px,48vh)}p{color:#aec2d4}</style><main><h2>Passat B7 · DPF Monitor</h2><img alt="Animacja startu, menu i alarmu" src="data:image/png;base64,"""+base64.b64encode(out).decode()+'"><p>Waveshare 29667 · 0.12 · Dane testowe</p></main></html>',encoding="utf8")
print("APNG",len(frames),len(out))