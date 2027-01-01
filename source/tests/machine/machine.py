#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      machine.py
#       Purpose :   Tests the machines : BASIC on each, every key, joysticks, sound, the printer, the paging's lock, and quick taps of the emulator's keys.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       machine.py                             It needs build/spectrum
#
# *******************************************************************************************
# *******************************************************************************************

import os,struct,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"..","..","scripts"))
import control

PROGRAM = os.path.join(HERE,"..","..","..","build","spectrum")
ENVIRONMENT = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
OLD = ("16k","48k")
failed = 0

def Check(what,ok,seen = ""):
    global failed
    print(("ok      " if ok else "FAILED  ") + what + ("" if ok else " : " + str(seen)))
    failed += not ok

def Run(*args):                                                                     # Until it ends by itself : what was on the screen
    with tempfile.TemporaryDirectory() as card:
        subprocess.run([ PROGRAM,"-storage",card,"-headless","-speed","0","-text",card + "/text","-samples",card + "/sound" ] + list(args),
                       stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = ENVIRONMENT,timeout = 100)
        with open(card + "/text",encoding = "latin-1") as f: text = f.read()
        with open(card + "/sound","rb") as f: sound = f.read()
        printed = b""
        if os.path.exists(card + "/printer.txt"):
            with open(card + "/printer.txt","rb") as f: printed = f.read()
    samples = struct.unpack("<%dh" % (len(sound) // 2),sound)
    return text,samples[0::2],samples[1::2],printed

def Loudest(samples):                                                               # The half second that is the loudest
    parts = [ samples[i:i + 24000] for i in range(0,len(samples) - 24000,12000) ]
    return max(parts,key = lambda p: sum(abs(p[i] - p[i - 20]) for i in range(20,len(p),7)))

def Frequency(samples):                                                             # Of that, by when it goes up through the middle
    part = Loudest(samples)
    middle = (max(part) + min(part)) / 2
    ups = [ i for i in range(len(part) - 1) if part[i] < middle <= part[i + 1] ]
    return 0 if len(ups) < 100 else (len(ups) - 1) * 48000 / (ups[-1] - ups[0])

for model in ("16k","48k","128k","plus2","plus2a","plus3"):
    text = Run("-model",model,"-type","p6*7\\n" if model in OLD else "\\d\\nPRINT 6*7\\n","-frames","700")[0]
    Check("PRINT 6*7 on a " + model,"42" in text,text)

for model in ("128k","plus2","plus2a","plus3"):
    text = Run("-model",model,"-type","\\d\\d\\n6*7\\n+8\\n","-frames","900")[0]
    Check("The menu's Calculator on a " + model,"42+8" in text and "\n50 " in text,text)
for model in ("128k","plus2"):                                                      # (The +3's is tried by disk.py.)
    text = Run("-model",model,"-frames","2500","-type",
               '\\d\\n10 PRINT "RAM DISK"\\nSAVE !"one"\\nNEW\\n\\p\\p\\d\\n\\p\\pLOAD !"one"\\nRUN\\n')[0]
    Check("The RAM disk on a " + model,text.startswith("RAM DISK") and "0 OK, 10:1" in text,text)

for model,typed,wanted in (("128k","\\d\\nBEEP 2,9\\n",446),("plus3","\\d\\nBEEP 2,9\\n",446)): # (Their clock is 1.3% faster, but the ROM is the same.)
    text,left,right,printed = Run("-model",model,"-type",typed,"-frames","900")
    Check("BEEP 2,9 is {0}Hz on a {1}".format(wanted,model),abs(Frequency(left) - wanted) < 3,"{0:.1f} {1}".format(Frequency(left),text.strip()))
#       (A 48K can't be told BEEP by -type, so it is on a tape.)
def Block(flag,data):
    check = flag
    for b in data: check ^= b
    return struct.pack("<H",len(data) + 2) + bytes([ flag ]) + data + bytes([ check ])
BEEP = b"\xD7" + b"2\x0E\0\0\2\0\0,9\x0E\0\0\x09\0\0\r"
BEEP = b"\0\x0A" + struct.pack("<H",len(BEEP)) + BEEP
with tempfile.TemporaryDirectory() as directory:
    with open(directory + "/beep.tap","wb") as f: f.write(Block(0,b"\0beep      " + struct.pack("<HHH",len(BEEP),10,len(BEEP))) + Block(255,BEEP))
    left = Run("-model","48k","-load",directory + "/beep.tap","-frames","900")[1]
heard = [ Frequency(left[i:i + 24001]) for i in range(0,len(left) - 24001,24000) ]   # Each half second, as the tape is louder
Check("BEEP 2,9 is 440Hz on a 48k",sum(1 for f in heard if abs(f - 440) < 3) >= 2,heard)
for model in ("128k","plus3"):
    for how,what in (("mono",(1,1)),("abc",(1,0))):
        text,left,right,printed = Run("-model",model,"-stereo",how,"-type",'\\d\\nPLAY "O5N9a"\\n',"-frames","900")
        sizes = [ max(p) - min(p) for p in (Loudest(left),Loudest(right)) ]
        Check("PLAY an A is 440Hz on a {0}, {1}".format(model,how),abs(Frequency(left) - 440) < 5 and (sizes[0] == sizes[1]) == (how == "mono"),(Frequency(left),sizes))
text,left,right,printed = Run("-model","plus3","-type",'\\d\\nLPRINT "Hello printer"\\n',"-frames","900")
Check("LPRINT on a +3",b"Hello printer" in printed,printed)

#
#       A program that keeps the eight rows of the keyboard, and the Kempston port, at $9000
#
KEYS = bytes.fromhex("F3 21 00 90 01 FE FE ED 78 E6 1F 77 23 CB 00 38 F6 DB 1F 77 18 EB".replace(" ",""))
USB = { "A":4,"1":0x1E,"0":0x27,"\n":0x28," ":0x2C,"shift":0xE1,"ctrl":0xE0 }
for i in range(26): USB[chr(65 + i)] = 4 + i
for i in range(9): USB[chr(49 + i)] = 0x1E + i
ROWS = [ [ "shift","Z","X","C","V" ],list("ASDFG"),list("QWERT"),list("12345"),list("09876"),list("POIUY"),[ "\n","L","K","J","H" ],[ " ","ctrl","M","N","B" ] ]

class Machine:                                                                      # A 48K that runs that program
    count = 0
    def __init__(self,card,*args):
        port = 18060 + (os.getpid() + Machine.count) % 20
        Machine.count += 1
        self.process = subprocess.Popen([ PROGRAM,"-storage",card,"-headless","-model","48k","-speed","0","-control",str(port) ] + list(args),
                                        stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = ENVIRONMENT)
        for i in range(50):
            try:
                self.link = control.Link("tcp:localhost:{0}".format(port))
                break
            except control.ControlError: time.sleep(0.1)
        self.link.Command("PAUSE")
        self.link.Command("POKE","8000",KEYS.hex())
        self.link.Command("SETREG","PC","8000")
        self.Frames(5)
    def Frames(self,n):
        self.link.Command("RUN","{0:X}".format(n))
        while int(self.link.Command("STATUS").split()[1],16): time.sleep(0.002)
    def Read(self): return bytes.fromhex(self.link.Command("PEEK","9000","9"))
    def Close(self):
        self.process.terminate()
        self.process.wait()

STICKS = { "sinclair 1":"67980","sinclair 2":"12435","cursor":"58760" }              # Left, right, up, down, fire
with tempfile.TemporaryDirectory() as card:
    m = Machine(card)
    link,Frames,Read = m.link,m.Frames,m.Read
    wrong = [] if Read() == b"\x1F" * 8 + b"\0" else [ "none" ]
    for r,row in enumerate(ROWS):
        for b,key in enumerate(row):
            if key == "shift": link.Command("KEYS","2")
            elif key == "ctrl": link.Command("KEYS","1")
            else: link.Command("KEYS","0","{0:02X}".format(USB[key]))
            Frames(3)
            expected = bytearray(b"\x1F" * 8 + b"\0")
            expected[r] ^= 1 << b
            if Read() != bytes(expected): wrong.append(key + " " + Read().hex())
    link.Command("KEYS","0")
    Check("All 40 keys",not wrong,wrong)
    wrong = []
    for bit,seen in ((1,8),(2,4),(4,2),(8,1),(16,16)):                              # control.py's bits, and the Kempston's
        link.Command("JOYSTICK","{0:X}".format(bit))
        Frames(3)
        if Read()[8] != seen: wrong.append((bit,Read()[8]))
    Check("The Kempston joystick",not wrong,wrong)
    m.Close()
    for name,keys in STICKS.items():
        m = Machine(card,"-joystick",name)
        wrong = []
        for bit,key in zip((4,8,1,2,16),keys):
            m.link.Command("JOYSTICK","{0:X}".format(bit))
            m.Frames(3)
            expected = bytearray(b"\x1F" * 8)
            for r,row in enumerate(ROWS):
                if key in row: expected[r] ^= 1 << row.index(key)
            if m.Read()[:8] != bytes(expected): wrong.append((key,m.Read().hex()))
        Check("The " + name + " joystick",not wrong,wrong)
        m.Close()
#       The emulator's own keys, each down and up again within one frame, so that nobody sees it held.
with tempfile.TemporaryDirectory() as card:
    m = Machine(card)
    link = m.link
    def Tap(*codes,modifiers = 0):                                                  # All sent at once
        words = [ word for code in codes for word in ("KEYS {0:X} {1:02X}".format(modifiers,code),"KEYS 0") ]
        link._Send(("\n".join(words) + "\n").encode())
        for word in words: link._ReadLine(5)
    def Count(): return int(link.Command("STATUS").split()[2],16)
    def IsStopped():
        time.sleep(0.05)
        before = Count()
        time.sleep(0.1)
        return Count() == before
    def PC(): return int(link.Command("REGS").split()[7],16)
    SCROLL,F11,ESCAPE,F5,F7,F12,M = 0x47,0x44,0x29,0x3E,0x40,0x45,0x10
    link.Command("SPEED","1");link.Command("RESUME")
    wrong = [] if not IsStopped() else [ "at the start" ]
    for i in range(10):
        time.sleep(0.007 * i)
        Tap(SCROLL)
        if not IsStopped(): wrong.append("stop {0}".format(i))
        Tap((SCROLL,F5,ESCAPE)[i % 3])
        if IsStopped(): wrong.append("run {0}".format(i));Tap(F5)
    Check("Quick taps of Scroll Lock stop it, and run it",not wrong,wrong)
    def Watch(seconds):                                                             # Is it stopped ? Each time that it changes, in this long
        end,now,states = time.time() + seconds,Count(),[]
        while time.time() < end:
            time.sleep(0.08)
            before,now = now,Count()
            if not states or states[-1] != (now == before): states.append(now == before)
        return states
    wrong = []
    for name,seconds in ("30ms",0.03),("300ms",0.3),("3 seconds",3):
        for stops in (True,False):                                                  # It stops when the key goes down, and runs when it comes up
            link.Command("KEYS","0","{0:02X}".format(SCROLL))
            if seconds < 1: time.sleep(seconds)
            else:
                time.sleep(0.05)
                during = Watch(seconds)
                if during != [ True ]: wrong.append((name,"held",stops,during))
            link.Command("KEYS","0")
            time.sleep(0.1)
            after = Watch(5)
            if after != [ stops ]: wrong.append((name,"let go",stops,after))
    Check("Scroll Lock does one thing however long it is held, and nothing in the 5 seconds after",not wrong,wrong)
    Tap(M);Tap(SCROLL);time.sleep(0.05)
    link.Command("POKE","C000","F3" + "00" * 20);link.Command("SETREG","PC","C000")
    Tap(*[ F7 ] * 9);time.sleep(0.3)
    Check("Nine quick taps of F7 are nine steps",PC() == 0xC009,hex(PC()))
    link.Command("SETREG","PC","8000")
    Tap(F5)
    Tap(F11,modifiers = 1)
    isOpen = IsStopped()
    Tap(SCROLL);Tap(F11,modifiers = 1)
    Check("A quick tap of Ctrl-F11 opens the menu and another closes it, and Scroll Lock in it does nothing",isOpen and not IsStopped())
    Tap(F12,modifiers = 1);time.sleep(0.05)
    isTurbo = link.Command("TURBO")
    Tap(F12,modifiers = 1);time.sleep(0.05)
    Check("Quick taps of Ctrl-F12",(int(isTurbo),int(link.Command("TURBO"))) == (1,0),isTurbo)
    Tap(ESCAPE,modifiers = 1);time.sleep(0.05)
    Check("A quick tap of Ctrl-Escape restarts it",PC() < 0x4000,hex(PC()))
    m.Close()
sys.exit(failed != 0)
