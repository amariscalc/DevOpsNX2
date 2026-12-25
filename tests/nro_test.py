import pathlib
import struct
import sys
sys.path.insert(0,str(pathlib.Path(__file__).resolve().parents[1]/"tools"))
from check_nro import inspect

icon=b"\xff\xd8example jpeg\xff\xd9"
nacp=bytearray(0x4000)
for pos,s in [(0,b"DevOpsNX2"),(512,b"Alberto Antonio Mariscal Casado"),(0x3060,b"0.0.6")]:
    nacp[pos:pos+len(s)]=s
header=bytearray(0x80)
header[0x10:0x14]=b"NRO0"
struct.pack_into("<I",header,0x18,len(header))
romfs=b"synthetic-romfs"
aset=struct.pack("<4sI6Q",b"ASET",0,56,len(icon),56+len(icon),len(nacp),56+len(icon)+len(nacp),len(romfs))
valid=bytes(header)+aset+icon+nacp+romfs
assert inspect(valid,icon,"0.0.6")["version"]=="0.0.6"
for candidate,expected,version in [(valid[:-1],icon,"0.0.6"),(valid,b"wrong","0.0.6"),(valid,icon,"0.0.5"),(b"",icon,"0.0.6")]:
    try: inspect(candidate,expected,version)
    except ValueError: pass
    else: raise AssertionError("Invalid fixture accepted")
overlap=bytearray(valid);struct.pack_into("<Q",overlap,0x80+24,56)
try: inspect(bytes(overlap),icon,"0.0.6")
except ValueError: pass
else: raise AssertionError("Overlapping assets accepted")
print("6 synthetic NRO metadata checks passed.")
