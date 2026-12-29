#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      screen.py
#       Purpose :   Tests the picture, border and all, against MAME's.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       screen.py -mame <its ROMs' directory> [-save <directory>] [model ...]
#
#       Runs stripes.asm in both, and counts the pixels that are different. The picture should be the same, but for the +3 : MAME holds up
#       its ports as well as its memory. In the border one change in four is a character away, as MAME changes it a T-state differently.
#       It needs z80asm, MAME, Pillow, and build/spectrum.
#
# *******************************************************************************************
# *******************************************************************************************

import os,subprocess,sys,tempfile
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"..","timing"))
import timing

LINES = 240                                                                         # Of the picture, as the emulator shows it
FRAMES = 200

LUA = """
local n = 0
emu.register_frame_done(function()
    n = n + 1
    local cpu = manager.machine.devices[":maincpu"]
    local space = cpu.spaces["program"]
    if n == 5 then
        local f = io.open("{0}","rb")
        local data = f:read("*a")
        f:close()
        for i = 1,#data do space:write_u8(0x7FFF + i,data:byte(i)) end
        cpu.state["IFF1"].value = 0
        cpu.state["IFF2"].value = 0
        cpu.state["PC"].value = 0x8000
    end
    if n == {1} then
        manager.machine.video:snapshot()
        manager.machine:exit()
    end
end)
"""

def Assemble(model,start):
    with tempfile.TemporaryDirectory() as directory:
        out = os.path.join(directory,"s.bin")
        with open(os.path.join(HERE,"stripes.asm")) as f: source = f.read()
        with open(os.path.join(directory,"s.asm"),"w") as f:
            f.write("LINE: equ {0}\nSTART: equ {1}\n".format(timing.MODELS[model][3],start) + source)
        subprocess.run([ "z80asm","-o",out,os.path.join(directory,"s.asm") ],check = True)
        with open(out,"rb") as f: return f.read()

def Levels(image):                                                                  # Which of the 16 colours, whatever their values
    pixels = image.convert("RGB").load()
    return [ [ tuple(0 if c < 64 else 2 if c > 230 else 1 for c in pixels[x,y]) for x in range(image.width) ] for y in range(image.height) ]

def Here(model,code):
    return timing.Run(model,code,FRAMES,timing.Picture).crop((112,0,1168,720)).resize((352,LINES),Image.NEAREST)

def Mame(model,code,roms):
    with tempfile.TemporaryDirectory() as directory:
        name = lambda n: os.path.join(directory,n)
        with open(name("code.bin"),"wb") as f: f.write(code)
        with open(name("run.lua"),"w") as f: f.write(LUA.format(name("code.bin"),FRAMES))
        subprocess.run([ "mame",timing.MODELS[model][0],"-rompath",roms,"-video","none","-sound","none","-nothrottle","-skip_gameinfo","-cfg_directory",directory,
                         "-nvram_directory",directory,"-snapshot_directory",directory,"-snapname","shot","-autoboot_script",name("run.lua"),
                         "-autoboot_delay","0" ],cwd = directory,stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,timeout = 100)
        image = Image.open(name("shot.png")).convert("RGB")
        return image

def main():
    args = sys.argv[1:]
    value = lambda name,other: args[args.index(name) + 1] if name in args else other
    roms,shift,save = value("-mame",None),int(value("-shift","0")),value("-save",None)
    failed = 0
    for model in [ a for a in args if a in timing.MODELS ] or timing.MODELS:
        frame,line = timing.MODELS[model][1],timing.MODELS[model][3]
        start = 24 * line                                                           # The top border that is seen begins at about 40 lines
        here = Here(model,Assemble(model,start))
        there = Mame(model,Assemble(model,start),roms)
        if save:
            here.save(os.path.join(save,model + "-here.png"))
            there.save(os.path.join(save,model + "-mame.png"))
        x,y = 0,24                                                                  # (It shows 48 lines above, and we 24.)
        there = there.crop((x,y,x + 352,y + LINES))
        a,b = Levels(here),Levels(there)
        wrong = [ (i,j) for j in range(LINES) for i in range(352) if a[j][i] != b[j][i] ]
        inside = sum(1 for i,j in wrong if 48 <= i < 304 and 24 <= j < 216)
        print("{0:6} {1} pixels different, {2} of them inside the border{3}".format(model,len(wrong),inside," : first " + str(wrong[:3]) if wrong else ""))
        failed += len(wrong) != 0
    return failed != 0

if __name__ == "__main__": sys.exit(main())
