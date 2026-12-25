"""Validate the NRO assets and metadata, not executable correctness."""
import argparse
import pathlib
import struct
import re

def require(condition,message):
    if not condition:
        raise ValueError(message)

def inspect(data,icon,expected_version):
    require(len(data)>=0x80 and data[0x10:0x14]==b"NRO0","Missing NRO header")
    nro_size=struct.unpack_from("<I",data,0x18)[0]
    require(nro_size>=0x80 and nro_size+56<=len(data),"Invalid NRO/ASET boundary")
    magic,version,*sections=struct.unpack_from("<4sI6Q",data,nro_size)
    require(magic==b"ASET" and version==0,"Invalid asset header")
    items={}
    occupied=[]
    for i,name in enumerate(("icon","nacp","romfs")):
        offset,size=sections[i*2:i*2+2]
        require(offset>=56 and size>0 and offset+size<=len(data)-nro_size,f"Invalid {name} bounds")
        require(all(offset+size<=a or offset>=b for a,b in occupied),f"Overlapping {name} asset")
        occupied.append((offset,offset+size))
        items[name]=data[nro_size+offset:nro_size+offset+size]
    require(items["icon"]==icon and icon[:2]==b"\xff\xd8","Embedded icon does not match icon.jpg")
    nacp=items["nacp"]
    require(len(nacp)==0x4000,"Invalid NACP size")
    def field(offset,size): return nacp[offset:offset+size].split(b"\0",1)[0].decode("utf-8")
    require(field(0,512)=="DevOpsNX2","Incorrect NACP title")
    require(field(512,256)=="Alberto Antonio Mariscal Casado","Incorrect NACP author")
    require(field(0x3060,16)==expected_version,"Incorrect NACP version")
    return {"title":field(0,512),"author":field(512,256),"version":field(0x3060,16),"icon_bytes":len(icon),"romfs_bytes":len(items["romfs"])}

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("nro",type=pathlib.Path)
    args=parser.parse_args()
    root=pathlib.Path(__file__).resolve().parents[1]
    expected=re.search(r"^APP_VERSION\s*:=\s*([^\s]+)",(root/"Makefile").read_text(),re.M)
    if not expected: raise SystemExit("APP_VERSION missing from Makefile")
    try:
        result=inspect(args.nro.read_bytes(),(root/"icon.jpg").read_bytes(),expected.group(1))
    except (ValueError,OSError,struct.error) as error:
        raise SystemExit(f"NRO metadata verification failed: {error}")
    print("NRO metadata verified:",result)
if __name__=="__main__":
    main()
