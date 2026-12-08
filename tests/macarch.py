"""Drive the shipping floppies through the RISC OS keyboard, mouse and disc filing system."""
import argparse
import array
import json
import re
import struct
import subprocess
import wave
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
WORK = ROOT / "build" / "macarch"
parser = argparse.ArgumentParser()
parser.add_argument("--cli", default="/Applications/MacArch.app/Contents/MacOS/macarch-cli")
parser.add_argument("--classic-rom", type=Path, required=True)
parser.add_argument("--vga-rom", type=Path, required=True)
args = parser.parse_args()
WORK.mkdir(parents=True, exist_ok=True)
boot = ["--key", "f12@18", "--type-at", "20", "--type", "Run ADFS::0.$.!Boot\\n"]
cmos = WORK / "vga.cmos"
subprocess.run([args.cli, "run", "--model", "A5000", "--rom", args.vga_rom,
                "--cmos-reset", "--key", "f12@14", "--type-at", "16",
                "--type", "Configure MonitorType 3\\n", "--save-cmos", cmos, "--seconds", "28"],
               check=True, stdout=subprocess.DEVNULL)

def check(model):
    vga = model == "A5000"
    out = WORK / model
    out.mkdir(exist_ok=True)
    image = ROOT / ("ArcTrek-A5000-VGA.adf" if vga else "ArcTrek-A3000.adf")
    cmd = [args.cli,"run","--model",model,"--cpu","ARM3" if vga else "ARM2",
           "--ram-kb","2048" if vga else "1024","--rom",args.vga_rom if vga else args.classic_rom,
           "--disc",image]
    layout = (ROOT/"build"/("vga.map" if vga else "classic.map")).read_text()
    addr,size = re.search(r"^([0-9a-f]+)\s+([0-9a-f]+)\s+Zero-init g from",layout,re.M).groups()
    state = None
    pointer = (0,0)
    words = []
    step = 0

    def run(options,seconds,picture=None):
        nonlocal state,pointer,words,step
        next_state = out/f"run{step%2}.state"
        step += 1
        inputs = ["--load-snapshot",state] if state else (["--cmos",cmos] if vga else ["--cmos-reset"])
        shot = ["--screenshot",out/(picture+".png")] if picture else []
        result = json.loads(subprocess.check_output(cmd+inputs+options+shot+["--seconds",str(seconds),
            "--save-snapshot",next_state,"--dump",f"{addr},{size},{out/'game.ram'}"]))
        assert result["stop"]=="completed" and not result.get("screenshotError"),result
        if vga:
            assert result["frame"].startswith("640x480"),result
        px,py=map(int,result["pointer"].split(","))
        pointer=(px+21,py) if vga else (px-27,round((py-18)*480/256))
        data=(out/"game.ram").read_bytes()
        words=list(struct.unpack("<"+"i"*(len(data)//4),data))
        state=next_state
        return result

    def move(x,y):
        # Feed actual mouse counts and use the hardware pointer position as
        # feedback. RISC OS 2 and 3 use different default mouse multipliers.
        for _ in range(7):
            dx,dy=x-pointer[0],y-pointer[1]
            if abs(dx)<=2 and abs(dy)<=2: return
            factor_x,factor_y=(1.5,1.5) if vga else (0.5,0.46875)
            rx,ry=round(dx/factor_x),round(-dy/factor_y)
            run(["--mouse",f"{rx},{ry}@0.1"],max(1,max(abs(rx),abs(ry))*0.0012+0.5))
        raise AssertionError((model,"mouse",pointer,(x,y)))

    def click(x,y,seconds=1,picture=None):
        move(x,y)
        run(["--key","select@0.15:100"],seconds,picture)

    def objects(q):
        return [(i,words[112+i*9],words[114+i*9]) for i in range(1,238) if words[113+i*9]==q]

    def check_starfield(snapshot, initial, page):
        probe = cmd + ["--load-snapshot", snapshot]
        trace = subprocess.check_output(probe + ["--swi-log", "6", "--seconds", "3"], text=True)
        waits = [float(t) for t in re.findall(r"^t=([\d.]+).* SWI &6 r0=00000013 ", trace, re.M)]
        refresh = 60 if vga else 50
        assert len(waits) >= refresh * 3 * 0.9, (model, "slow starfield", page, len(waits))
        assert max(b-a for a,b in zip(waits, waits[1:])) < 2.5 / refresh, (model, "stutter", page)
        later = out/(page+"-later.png")
        sampled = json.loads(subprocess.check_output(probe + ["--seconds", "0.12", "--screenshot", later]))
        assert sampled["frameChecksum"] != initial["frameChecksum"], (model, "frozen stars", page)
        if page == "about":
            panel = (36,46,604,434) if vga else (84,86,652,498)
            with Image.open(out/"about.png") as first, Image.open(later) as second:
                assert first.crop(panel).tobytes() == second.crop(panel).tobytes(), (model, "About panel")

    title = run(boot,55,"title")
    check_starfield(state, title, "title")
    about_state = out/"about.state"
    about = json.loads(subprocess.check_output(cmd + ["--load-snapshot", state, "--key", "a@0.1",
        "--seconds", "2", "--save-snapshot", about_state, "--screenshot", out/"about.png"]))
    check_starfield(about_state, about, "about")
    # A stock ROM has no URI handler. The click must still dispatch the
    # exact address and leave a readable fallback on the title screen.
    rx = round((80-pointer[0]) / (1.5 if vga else 0.5))
    ry = round((pointer[1]-460) / (1.5 if vga else 0.46875))
    link = subprocess.check_output(cmd + ["--load-snapshot", state,
        "--mouse", f"{rx},{ry}@0.1", "--key", "select@1.2:150", "--seconds", "2.5",
        "--swi-log", "4e381", "--screenshot", out/"title-link.png"], text=True)
    call = re.search(r"SWI &[46][Ee]381 r0=00000000 r1=([0-9A-Fa-f]+) r2=00000000", link)
    assert call, (model, "title website link", link)
    url = b"https://acornplayground.org/\0"
    subprocess.run(cmd + ["--load-snapshot", state, "--seconds", "0.01",
        "--dump", f"{call[1]},{len(url):x},{out/'website.bin'}"], check=True, stdout=subprocess.DEVNULL)
    assert (out/"website.bin").read_bytes() == url
    caption = (12, 442, 172, 457) if vga else (60, 508, 220, 524)
    with Image.open(out/"title.png") as title_screen, Image.open(out/"title-link.png") as clicked:
        assert title_screen.crop(caption).tobytes() != clicked.crop(caption).tobytes(), (model, "URL fallback")
    about_click = subprocess.check_output(cmd + ["--load-snapshot", about_state,
        "--mouse", f"{rx},{ry}@0.1", "--key", "select@1.2:150", "--seconds", "2.5",
        "--swi-log", "4e381"], text=True)
    assert not re.search(r"SWI &[46][Ee]381 ", about_click), (model, "website link still on About")
    click(194,392,6,"bridge")
    assert words[1]==1 and words[111]==99,(model,"new game")
    # The strip above the instruments is empty space across the whole bridge.
    with Image.open(out/"bridge.png") as bridge:
        sky = (0, 0, 640, 24) if vga else (48, 36, 688, 60)
        rgb = bridge.convert("RGB")
        assert rgb.crop(sky).getbbox() is None, (model, "decorative stars on bridge")
        for _, kind, sector in objects(words[3]):
            if kind == 1:  # A star in the current quadrant.
                x, y = 29 + 50*(sector%8), 49 + 50*(sector//8)
                if not vga:
                    x, y = x + 48, 36 + 2*((y*8+8)*4369 >> 16)
                assert rgb.crop((x-5, y-5, x+5, y+5)).getbbox(), (model, "missing star", sector)
    # Raise the shields by clicking the ship at the centre of the four arcs.
    move(583,142)
    wav=out/"shield.wav"
    run(["--key","select@0.2:320","--wav",wav],4)
    assert words[10]==1,(model,"shields")
    with wave.open(str(wav)) as stream:
        samples=array.array("h",stream.readframes(stream.getnframes()))
    assert max(samples)>1000 and min(samples)<-1000,(model,"silent sound")
    # Drag to an empty square, then let every enemy take its turn.
    cell=words[4]
    occupied={s for _,_,s in objects(words[3])}|{cell}
    dest=min((i for i in range(64) if i not in occupied),
             key=lambda s: abs(s%8-cell%8)+abs(s//8-cell//8))
    sx,sy=29+50*(cell%8),49+50*(cell//8)
    dx,dy=50*(dest%8-cell%8),50*(dest//8-cell//8)
    move(sx,sy)
    rx=round(dx/(1.5 if vga else 0.5))
    ry=round(-dy/(1.5 if vga else 0.46875))
    run(["--key","select@0.1:1500","--mouse",f"{rx},{ry}@0.55"],16)
    assert words[4]==dest and words[2]==100,(model,"impulse",cell,dest,words[4],pointer)
    # Warp to a populated quadrant via the scanner's grid and Engage button.
    q=words[3]
    target=min((i for i in range(64) if i!=q and any(k>=3 for _,k,_ in objects(i))),
               key=lambda i:(i%8-q%8)**2+(i//8-q//8)**2)
    click(217,447,3,"long-range")
    click(39+48*(target%8),88+29*(target//8))
    click(200,401,16)
    assert words[3]==target and words[2]>100,(model,"warp",q,target,words[3])
    foe,_,sector=next(o for o in objects(target) if o[1]>=3)
    click(29+50*(sector%8),49+50*(sector//8),1,"contact")
    left=min(359,4+50*(sector%8)+38)
    top=min(226,24+50*(sector//8)+15)
    # Let the lock autosave finish before taking a floppy-controller snapshot.
    click(left+68,top+119,9,"target")
    assert words[43]==1 and words[40]==foe,(model,"target lock")
    old_energy,old_date=words[5],words[2]
    click(454,446,18,"after-phaser")
    assert words[5]<old_energy and words[2]==old_date+100,(model,"phaser")
    click(305,448,3,"status")
    run(["--key","escape@0.2"],1)
    click(370,447,3,"log")
    # Materialise the sectors written by FileCore, then power on a separate
    # machine with that floppy. No RAM or CPU state can survive this transition.
    saved=words.copy()
    snap=state.read_bytes()
    assert snap[:12]==b"MACARCHS\x02\x00\x00\x00"
    header_size=struct.unpack_from("<I",snap,12)[0]
    body=zlib.decompress(snap[28+header_size:])
    fdc=body.rindex(b"FDC ",0,body.rindex(b"SCHD"))
    assert body[fdc+12:fdc+14]==b"\x01\x00"
    count=struct.unpack_from("<I",body,fdc+14)[0]
    assert count>0
    disc=bytearray(image.read_bytes())
    pos=fdc+18
    for _ in range(count):
        offset,length=struct.unpack_from("<QI",body,pos)
        assert length==1024 and offset+length<=len(disc)
        disc[offset:offset+length]=body[pos+12:pos+12+length]
        pos+=12+length
    played=out/"mission.adf"
    played.write_bytes(disc)
    cmd[-1]=played
    state=None
    run(boot,56,"resume-title")
    assert words==saved,(model,"disc resume")
    click(320,393,2,"resumed")
    assert words==saved
    # The final control has an explicit arm step and a live abort window.
    click(623,446,2)
    click(345,394,1)
    click(319,284,2)
    assert words[1]==1,(model,"abort")
    click(623,446,2)
    click(345,394,12,"game-over")
    assert words[1]==3,(model,"self-destruct")
    # Set up the final encounter from the guest's own save record; run the
    # normal Continue, targeting and fire controls to reach the victory screen.
    raw=struct.pack("<"+"i"*len(saved),*saved)
    at=disc.find(raw)
    assert at>=16
    magic,version,generation,_=struct.unpack_from("<4I",disc,at-16)
    assert (magic,version)==(0x54524341,1)
    finale=saved.copy()
    # A cleared quadrant can still host the final scout; use an empty cell.
    last=130
    occupied={finale[4]}|{finale[114+i*9] for i in range(1,238)
        if finale[112+i*9]<3 and finale[113+i*9]==finale[3]}
    cell=next(i for i in range(64) if i not in occupied)
    for i in range(1,238):
        if finale[112+i*9]>=3: finale[113+i*9]=-1
    obj=112+9*last
    finale[obj:obj+9]=[3,finale[3],cell,1,0,7500,0,0,0]
    finale[0]=1
    finale[36]=9
    finale[43]=0
    finale[108:112]=[53,36,9,1]
    finale[13]=2000
    finale[22]=3000
    new=struct.pack("<"+"i"*len(finale),*finale)
    checksum=2166136261^generation
    for value in new: checksum=((checksum^value)*16777619)&0xffffffff
    struct.pack_into("<I",disc,at-4,checksum)
    disc[at:at+len(new)]=new
    fixture=out/"last-scout.adf"
    fixture.write_bytes(disc)
    cmd[-1]=fixture
    state=None
    run(boot,56)
    click(320,393,2)

    # Branch from Continue: an impulse order makes the surviving scout turn
    # and fire. Inspect the displayed scanner through the entire reply,
    # then resume the original mission snapshot for the victory check.
    player = finale[4]
    occupied = {cell, player} | {sector for _,_,sector in objects(finale[3])}
    step_to = min((sector for sector in range(64) if sector not in occupied),
                  key=lambda sector: abs(sector%8-player%8) + abs(sector//8-player//8))
    move(29+50*(player%8), 49+50*(player//8))
    rx = round(50*(step_to%8-player%8) / (1.5 if vga else 0.5))
    ry = round(-50*(step_to//8-player//8) / (1.5 if vga else 0.46875))
    symbols = (ROOT/"build"/("vga.sym" if vga else "classic.sym")).read_text()
    effect_pc = re.search(r"([0-9a-f]+) effect\b", symbols)[1]
    turn = out/"turn.state"
    stopped = subprocess.run(cmd + ["--load-snapshot", state, "--key", "select@0.1:1500",
        "--mouse", f"{rx},{ry}@0.55", "--break", effect_pc, "--seconds", "5",
        "--save-snapshot", turn], check=False, capture_output=True)
    assert json.loads(stopped.stdout)["stop"] == "stopped", (model, "enemy reply")
    left, top = 4+50*(cell%8), 24+50*(cell//8)
    if not vga:
        left += 48
        top = 36 + 2*((top*8+8)*4369 >> 16)
    saw_beam = False
    shot = out/"turn.png"
    for tenth in range(1, 27):
        subprocess.run(cmd + ["--load-snapshot", turn, "--seconds", str(tenth/10),
            "--screenshot", shot], check=True, stdout=subprocess.DEVNULL)
        with Image.open(shot) as displayed:
            hull = displayed.convert("RGB").crop((left+2, top+2, left+48, top+48))
            colours = hull.getcolors(hull.width*hull.height)
        assert sum(n for n,rgb in colours if min(rgb) >= 85) > 30, (model, "ship vanished", tenth)
        saw_beam |= any(g > r+65 and g > b+30 for _,(r,g,b) in colours)
    assert saw_beam, (model, "missing enemy beam")

    click(29+50*(cell%8),49+50*(cell//8),2)
    click(min(359,4+50*(cell%8)+38)+68,min(226,24+50*(cell//8)+15)+119,2)
    click(555,446,6,"victory")
    assert words[1]==2 and words[111]==0 and words[108]==54,(model,"victory")
    print(f"{model}: boot, new game, sampled sound, drag, warp, target, phasers, status, log, cold resume and both endings passed.", flush=True)

with ThreadPoolExecutor(max_workers=2) as pool:
    list(pool.map(check,["A3000","A5000"]))

