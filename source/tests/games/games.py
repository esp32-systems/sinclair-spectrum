#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      games.py
#       Purpose :   Runs many tapes, snapshots and disks at once, and puts their pictures on sheets to look at.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       games.py <list> <directory they are in> <directory for the pictures> [options for the emulator]
#
#       Each line of the list is a file, and then, if they are wanted, the model, the frames to run for, and what to type and when,
#       with tabs between. Without a model it is a 128K if the name has "128k" in it, and otherwise a 48K. There are no games in here :
#       it is for those that somebody has. It needs Pillow, and build/spectrum.
#
#       With the option -real as well, no part of a tape is passed over, so the two sets of pictures can be compared.
#
# *******************************************************************************************
# *******************************************************************************************

import concurrent.futures,os,subprocess,sys,tempfile,time
from PIL import Image,ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE,"..","..","..","build","spectrum")
FRAMES = "17000"                                                                    # Nearly six minutes
SIZE = (396,240)
ACROSS,DOWN = 4,5
JOBS = 8

def Run(item):
    n,line = item
    fields = line.split("\t") + [ "" ] * 5
    name = fields[0]
    model = fields[1] or ("128k" if "128k" in name.lower() else "48k")
    picture = os.path.join(OUT,"{0:03d}.ppm".format(n))
    if os.path.exists(picture): os.remove(picture)
    start = time.time()
    with tempfile.TemporaryDirectory() as card:
        command = [ PROGRAM,"-storage",card,"-headless","-speed","0","-model",model,"-load",os.path.join(ROOT,name),"-frames",fields[2] or FRAMES,
                    "-screenshot",picture,"-dump",picture[:-4] + ".ram" ] + OPTIONS
        if fields[3]: command += [ "-type",fields[3] ]
        if fields[4]: command += [ "-typeat",fields[4] ]
        try: subprocess.run(command,env = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy"),capture_output = True,timeout = 300)
        except subprocess.TimeoutExpired: pass
    return n,name,model,picture,time.time() - start

ROOT,OUT,OPTIONS = sys.argv[2],sys.argv[3],sys.argv[4:]
os.makedirs(OUT,exist_ok = True)
with open(sys.argv[1],errors = "surrogateescape") as f: lines = [ l.rstrip("\n") for l in f if l.strip() and l[0] != "#" ]
with concurrent.futures.ThreadPoolExecutor(JOBS) as pool: done = list(pool.map(Run,enumerate(lines)))
for first in range(0,len(done),ACROSS * DOWN):
    sheet = Image.new("RGB",(ACROSS * SIZE[0],DOWN * (SIZE[1] + 14)))
    draw = ImageDraw.Draw(sheet)
    for i,(n,name,model,picture,taken) in enumerate(done[first:first + ACROSS * DOWN]):
        x,y = i % ACROSS * SIZE[0],i // ACROSS * (SIZE[1] + 14)
        if os.path.exists(picture): sheet.paste(Image.open(picture).resize(SIZE),(x,y + 14))
        draw.text((x + 2,y + 1),"{0} {1} {2}".format(n,model,os.path.basename(name)).encode("ascii","replace").decode()[:64],(255,255,255))
    sheet.save(os.path.join(OUT,"sheet{0}.png".format(first // (ACROSS * DOWN))))
print("{0} in {1}, the slowest {2:.0f} seconds".format(len(done),OUT,max(d[4] for d in done)))
