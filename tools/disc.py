"""Build a bootable ADFS D-format floppy with native RISC OS filetypes."""
from pathlib import Path
import struct
import sys


def put24(buf, offset, value):
    buf[offset:offset + 3] = value.to_bytes(3, "little")


def map_check(data):
    total = carry = 0
    for value in reversed(data):
        total = total + value + carry
        carry = total >> 8
        total &= 255
    return total


def directory(name, parent, entries):
    buf = bytearray(2048)
    buf[1:5] = buf[2043:2047] = b"Hugo"
    put24(buf, 2010, parent)
    for base in (2013, 2032):
        buf[base:base + len(name) + 1] = name.encode("ascii") + b"\r"
    end = 5
    for label, kind, length, address, attr in sorted(entries, key=lambda e: e[0].upper()):
        buf[end:end + len(label)] = label.encode("ascii")
        if len(label) < 10:
            buf[end + len(label)] = 13
        struct.pack_into("<III", buf, end + 10, 0xfff0005d | kind << 8, 0x3f5c0000, length)
        put24(buf, end + 22, address >> 8)
        buf[end + 25] = attr
        end += 26
    acc = 0
    def fold(value):
        nonlocal acc
        acc = value ^ ((acc >> 13) | ((acc << 19) & 0xffffffff))
    for base in range(0, end & ~3, 4):
        fold(struct.unpack_from("<I", buf, base)[0])
    for byte in buf[end & ~3:end]:
        fold(byte)
    for base in range(2008, 2044, 4):
        fold(struct.unpack_from("<I", buf, base)[0])
    buf[-1] = (acc ^ acc >> 8 ^ acc >> 16 ^ acc >> 24) & 255
    return buf


ROOT = Path(__file__).resolve().parents[1]

def make_disc(model, image):
    disc = bytearray(819200)
    offset = 0x1400
    def file(name,kind,content):
        nonlocal offset
        if isinstance(content,str):
            content=content.replace("\n","\r").encode("ascii")
        start=offset
        offset += (len(content)+1023)&~1023
        if offset>len(disc):
            raise ValueError("Disc is full")
        disc[start:start+len(content)]=content
        return name,kind,len(content),start,0x13
    art = "ClassicArt" if model=="A3000" else "VGAArt"
    slot = 256 if model=="A3000" else 408
    app = [
        file("!Boot",0xfeb,"IconSprites <Obey$Dir>.!Sprites\n"),
        file("!Run",0xfeb,f"Set ArcTrek$Dir <Obey$Dir>\nWimpSlot -min {slot}K -max {slot}K\nRun <ArcTrek$Dir>.!RunImage\n"),
        file("!RunImage",0xff8,image),
        file("!Sprites",0xff9,(ROOT/"assets/!Sprites").read_bytes()),
        file("!Sprites22",0xff9,(ROOT/"assets/!Sprites22").read_bytes()),
        file(art,0xffd,(ROOT/"assets"/art).read_bytes()),
        file("Sounds",0xffd,(ROOT/"assets/Sounds").read_bytes()),
        file("!Help",0xfff,f"ArcTrek for the {model}. Double-click !ArcTrek to play.\nChoose About for flight instructions. Missions save to this application.\n"),
    ]
    disc[0xc00:0x1400]=directory("!ArcTrek",4,app)
    root=[("!ArcTrek",0xfff,2048,0xc00,0x1b),file("!Boot",0xfeb,"Run <Obey$Dir>.!ArcTrek.!Run\n")]
    disc[0x400:0xc00]=directory("$",4,root)
    put24(disc,0,offset>>8)
    put24(disc,256,(len(disc)-offset)>>8)
    put24(disc,252,len(disc)>>8)
    title=("ArcTrek"+("300" if model=="A3000" else "VGA")).encode()
    disc[247:252],disc[502:507]=title[::2],title[1::2]
    disc[507:511]=bytes((0x41,0x54,2,3))
    disc[255],disc[511]=map_check(disc[:255]),map_check(disc[256:511])
    return disc

if __name__=="__main__":
    model, executable, output=sys.argv[1:]
    Path(output).write_bytes(make_disc(model,Path(executable).read_bytes()))

