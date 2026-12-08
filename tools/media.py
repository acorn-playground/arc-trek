"""Convert TS-Trek art and effects to the two VIDC display formats."""
import argparse
import struct
import subprocess
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont, ImageOps

from icons import make_icons

ROOT = Path(__file__).resolve().parents[1]
PALETTE = [
    (0,0,0), (17,17,17), (34,34,34), (51,51,51), (68,68,68),
    (102,102,102), (136,136,136), (170,170,170), (204,204,204), (238,238,221),
    (0,187,85), (238,136,34), (255,68,68), (68,136,255), (51,68,85), (119,34,34)
]
parser = argparse.ArgumentParser()
parser.add_argument("reference", type=Path)
reference = parser.parse_args().reference
ref = reference / "src/assets"
out = ROOT / "assets"
palette = Image.new("P", (1,1))
palette.putpalette([c for grey in [p[0] for p in PALETTE[:10]] for c in (grey,)*3] + [0] * (246*3))

def packed(image):
    width, height = image.size
    black = Image.new("RGB",image.size)
    black.paste(image, mask=image.getchannel("A"))
    quant = ImageOps.grayscale(black).convert("RGB").quantize(palette=palette, dither=Image.Dither.FLOYDSTEINBERG)
    pixels = quant.tobytes()
    data = bytearray()
    for y in range(height):
        for x in range(0, width, 2):
            lo = pixels[y*width+x]
            hi = pixels[y*width+x+1] if x+1 < width else 0
            data.append((lo if lo<16 else 0) | ((hi if hi<16 else 0)<<4))
    return struct.pack("<HH",width,height)+data

def make_art(height):
    def yp(y): return round(y*height/480)
    items = []
    def art(name, size, angle=0):
        image = Image.open(ref/name).convert("RGBA")
        if angle: image = image.rotate(-angle, Image.Resampling.BICUBIC)
        items.append(packed(image.resize((size[0],yp(size[1])),Image.Resampling.LANCZOS)))
    art("titleScreenStarship.png",(454,224))
    title = Image.new("RGBA",(400,64))
    draw = ImageDraw.Draw(title)
    draw.text((200,32),"ArcTrek",font=ImageFont.truetype(ref/"orbitron.ttf",49),
              anchor="mm",fill=(232,227,221))
    items.append(packed(title.resize((400,yp(64)),Image.Resampling.LANCZOS)))
    for piece in ["starship","star","starbase","medium-scout","warbird","cube"]:
        art("board-pieces/"+piece+".png",(50,50))
    for piece in ("medium-scout","warbird"):
        for angle in range(1,16):
            art("board-pieces/"+piece+".png",(50,50),angle*22.5)
    art("board-pieces/starship.png",(31,31))
    # Rasterise individual glyphs on a common baseline. The coarse standard
    # monitor gets a separately hinted, wider pixel font for body copy.
    columns = [bytes.fromhex(row) for row in (ROOT/"tools/font5x7.txt").read_text().splitlines()]
    for code in range(32,127):
        s = chr(code)
        if height==256:
            columns_for_glyph = columns[code-32]
            glyph = Image.new("L",(7,8))
            for x in range(6):
                for y in range(7):
                    if columns_for_glyph[x*5//6] & (1<<y):
                        glyph.putpixel((x,y),255)
            advance = 7
        else:
            font = ImageFont.truetype(ref/"orbitron.ttf",11)
            advance = max(3,round(font.getlength(s)))
            glyph = Image.new("L",(advance,15))
            ImageDraw.Draw(glyph).text((0,0),s,font=font,fill=255)
        data = bytearray(struct.pack("<HH",advance,glyph.height))
        for y in range(glyph.height):
            for low,high in [(40,145),(145,256)]:
                bits = sum(1<<x for x in range(advance) if low<=glyph.getpixel((x,y))<high)
                data.extend(struct.pack("<H",bits))
        items.append(data)
    art("board-pieces/starship-perspective.png",(112,112))
    for headline in ("GAME OVER","YOU WON!!!"):
        bmp=Image.new("RGBA",(360,50))
        ImageDraw.Draw(bmp).text((180,25),headline,font=ImageFont.truetype(ref/"orbitron-bold.ttf",40),
                                 anchor="mm",fill=(232,227,221))
        items.append(packed(bmp.resize((360,yp(50)),Image.Resampling.LANCZOS)))
    offsets = [4*len(items)]
    for item in items: offsets.append(offsets[-1]+len(item))
    return struct.pack("<"+"I"*len(items),*offsets[:-1])+b"".join(items)

make_icons(reference, out)
for name, height in [("ClassicArt",256),("VGAArt",480)]:
    (out/name).write_bytes(make_art(height))

# One frame every 128 microseconds. VIDC samples use a sign bit in bit zero,
# three chord bits and four mantissa bits. Encode with the inverse DAC curve.
levels = [(16+(v&15)) * 2**(v>>4) - 16 for v in range(128)]
def vidc(sample):
    level = abs(sample)*levels[-1]/32768
    code = min(range(128),key=lambda n:abs(levels[n]-level))
    return (code<<1) | (sample<0)
lut = [vidc((n-2048)*16) for n in range(4096)]
sounds = []
for name in ["Beep","Shields Being Raised","Shields Being Lowered","Laser Being Fired 2",
             "Laser Being Fired","Torpedo Being Fired","Normal Explosion","Big Explosion"]:
    pcm = subprocess.check_output(["ffmpeg","-loglevel","error","-i",str(ref/"sounds"/(name+".mp3")),
                                    "-ac","1","-ar","7813","-f","s16le","-"])
    sounds.append(bytes(lut[(s[0]+32768)>>4] for s in struct.iter_unpack("<h",pcm)))
offsets = [36]
for sound in sounds: offsets.append(offsets[-1]+len(sound))
(out/"Sounds").write_bytes(struct.pack("<9I",*offsets)+b"".join(sounds))

