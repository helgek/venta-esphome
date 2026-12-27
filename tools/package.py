#!/usr/bin/env python3
"""Puts the built program into the format that the update page of the Venta Original Firmware accepts.

  tools/package.py build/venta-ah510.bin site/firmware/venta-ah510-1.0.1.update --original my-backup.bin

The format is 32 bytes of checksums followed by the program. One checksum also covers 128 bytes that are part of the
Venta Original Firmware 1.0.0.6. They are not published here, so the tool reads them from a backup of your own AH510
(complete backup with 4 MB, or only the program). Releases take them from the variable VENTA_CHECK_DATA instead;
--print-check-data shows the value for it. The tool contacts nothing."""
import argparse,base64,hashlib,os,struct,sys
from pathlib import Path
sys.dont_write_bytecode=True;sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"esphome/tools"))
from check_image import inspect_image
APP_BYTES=1254832;APP_SHA="4b00c61c1915aaff71788f744b840d409e991e4654d9f92dd7a413c15849c542"
PACKED_SHA="ac81ec018b2426c39d78d37779477c06c76582d817a25ea0f5be1dfae5e7e878" # the original in its own update format
POINTER=0x400D071C
CHECK_SHA="df0567e89ea6dd41fff74057fd360cfd36be83a82d1a89e933f60cd368c85242"
md5=lambda b:hashlib.md5(b,usedforsecurity=False).digest()
def at(app,address,size):
    pos=24
    for _ in range(app[1]):
        start,length=struct.unpack_from("<II",app,pos);pos+=8
        if start<=address and address+size<=start+length:return app[pos+address-start:pos+address-start+size]
        pos+=length
    sys.exit("Unexpected structure of the original program.")
def pack(app,check):return md5(md5(app)+check)+md5(app)+app
def from_original(path):
    data=path.read_bytes();app=(data[0x10000:] if len(data)==0x400000 else data)[:APP_BYTES]
    if hashlib.sha256(app).hexdigest()!=APP_SHA:sys.exit("This is not the Venta Original Firmware 1.0.0.6 of an AH510.")
    check=at(app,struct.unpack("<I",at(app,POINTER,4))[0],128)
    # Proof of the format: it reproduces the update file of the original exactly.
    if hashlib.sha256(pack(app,check)).hexdigest()!=PACKED_SHA:sys.exit("The update format could not be reproduced.")
    return check
def main():
    p=argparse.ArgumentParser(description=__doc__,formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("program",type=Path,nargs="?");p.add_argument("output",type=Path,nargs="?")
    p.add_argument("--original",type=Path,help="backup of your own AH510");p.add_argument("--print-check-data",action="store_true")
    a=p.parse_args()
    if a.original:check=from_original(a.original)
    elif os.environ.get("VENTA_CHECK_DATA"):check=base64.b64decode(os.environ["VENTA_CHECK_DATA"],validate=True)
    else:sys.exit("Give --original or set VENTA_CHECK_DATA.")
    if hashlib.sha256(check).hexdigest()!=CHECK_SHA:sys.exit("Wrong check data.")
    if a.print_check_data:print(base64.b64encode(check).decode());return
    if not a.program or not a.output:p.error("program and output are needed")
    app=a.program.read_bytes();inspect_image(app)
    if len(app)>0x1e0000-0x4000:sys.exit("The program is too large.")
    done=pack(app,check);a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_bytes(done)
    print(f"{a.output}: {len(done)} bytes\nmd5    {md5(done).hex()}\nsha256 {hashlib.sha256(done).hexdigest()}")
if __name__=="__main__":main()
