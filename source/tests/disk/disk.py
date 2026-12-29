#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      disk.py
#       Purpose :   Tests the +3's disks : the ROM's FORMAT, SAVE, CAT, LOAD and COPY, both kinds of .dsk, and starting from one.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       disk.py [-real]                        It needs z80asm, and build/spectrum
#
# *******************************************************************************************
# *******************************************************************************************

import os,struct,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"..","..","scripts"))
import control

REAL = [ "-real" ] if "-real" in sys.argv else []
ORDER = [ 1,6,2,7,3,8,4,9,5 ]
failed = 0

def Disk(sectors,isExtended = False,tracks = 40):                                   # sectors : { (track,sector) : data }
    size = 256 + 9 * 512
    if isExtended:
        header = b"EXTENDED CPC DSK File\r\nDisk-Info\r\n".ljust(0x30,b"\0") + bytes([ tracks,1,0,0 ]) + bytes([ size >> 8 ]) * tracks
    else: header = b"MV - CPCEMU Disk-File\r\nDisk-Info\r\n".ljust(0x30,b"\0") + bytes([ tracks,1 ]) + struct.pack("<H",size)
    out = header.ljust(256,b"\0")
    for t in range(tracks):
        info = b"Track-Info\r\n".ljust(16,b"\0") + bytes([ t,0,0,0,2,9,0x4E,0xE5 ])
        for s in ORDER: info += bytes([ t,0,s,2,0,0 ]) + (struct.pack("<H",512) if isExtended else b"\0\0")
        out += info.ljust(256,b"\0") + b"".join(sectors.get((t,s),b"\xE5" * 512) for s in ORDER)
    return out

class Machine:
    count = 0
    def __init__(self,card,*args):
        port = 18080 + os.getpid() % 12 + Machine.count
        Machine.count += 1
        environment = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
        self.process = subprocess.Popen([ PROGRAM,"-storage",card,"-headless","-model","plus3","-speed","0","-control",str(port) ] + REAL + list(args),
                                        stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = environment)
        for i in range(50):
            try:
                self.link = control.Link("tcp:localhost:{0}".format(port))
                break
            except control.ControlError: time.sleep(0.1)
        self.link.Command("PAUSE")
    def Run(self,frames):
        self.link.Command("RUN","{0:X}".format(frames))
        while int(self.link.Command("STATUS").split()[1],16): time.sleep(0.02)
    def Text(self): return bytes.fromhex(self.link.Command("SCREEN")).decode("latin-1")
    def Peek(self,address): return int(self.link.Command("PEEK","{0:X}".format(address),"1"),16)
    def Type(self,text,wanted,most = 6000):                                         # Type it, and wait for this on the screen
        self.link.Command("TYPE",text.encode().hex())
        for i in range(most // 50):
            self.Run(50)
            if wanted in self.Text(): return True
        print(self.Text())
        return False
    def Close(self):
        self.process.terminate()
        self.process.wait()

PROGRAM = os.path.join(HERE,"..","..","..","build","spectrum")

def Check(what,ok):
    global failed
    print(("ok      " if ok else "FAILED  ") + what)
    failed += not ok

with tempfile.TemporaryDirectory() as card:
    name = lambda n: os.path.join(card,n)
    with open(name("a.dsk"),"wb") as f: f.write(Disk({}))
    with open(name("b.dsk"),"wb") as f: f.write(Disk({},True))
    m = Machine(card,"-0","/a.dsk","-1","/b.dsk")
    m.Run(230)
    Check("+3 BASIC",m.Type("\x0c\n","+3 BASIC  "))
    Check("FORMAT a disk",m.Type('FORMAT "a:"\n',"other key") and m.Type("x","0 OK"))
    Check("SAVE a program",m.Type('10 POKE 40000,123\n',"10 POKE") and m.Type('SAVE "a:prog" LINE 10\n',"0 OK"))
    Check("SAVE the screen",m.Type('SAVE "a:scr" CODE 16384,6912\n',"0 OK"))
    Check("CAT",m.Type('CAT "a:"\n',"PROG") and "SCR" in m.Text())
    Check("COPY it to B:, an extended .dsk",m.Type('COPY "a:prog" TO "b:prog"\n',"0 OK"))
    Check("COPY it to M:, in RAM",m.Type('COPY "a:prog" TO "m:"\n',"0 OK"))
    Check("CAT that",m.Type('CAT "m:"\n',"PROG"))
    m.Run(200)
    m.Close()
    for drive,file in (("a","/a.dsk"),("b","/b.dsk")):
        m = Machine(card,"-0",file)
        m.Run(230)
        m.Type("\x0c\n","+3 BASIC  ")
        Check("LOAD from " + file[1:] + ", as it was saved",m.Type('LOAD "a:prog"\n',"0 OK") and m.Peek(40000) == 123)
        m.Close()
    subprocess.run([ "z80asm","-o",name("boot.bin"),os.path.join(HERE,"boot.asm") ],check = True)
    with open(name("boot.bin"),"rb") as f: boot = bytearray(f.read())
    boot[15] = (3 - sum(boot)) & 255                                                # A sector to start from adds up to 3
    for isExtended in (False,True):
        with open(name("boot.dsk"),"wb") as f: f.write(Disk({ (0,1):bytes(boot) },isExtended))
        m = Machine(card,"-load",name("boot.dsk"))
        m.Run(700)
        seen = bytes.fromhex(m.link.Command("PEEK","100","11"))
        Check("Start from {0} .dsk, and its RAM modes".format("an extended" if isExtended else "a standard"),seen == bytes([ 0,1,2,3,4,5,6,7,4,5,6,3,4,7,6,3,0xAA ]))
        m.Close()
sys.exit(failed != 0)
