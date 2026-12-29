#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      tape.py
#       Purpose :   Tests tapes : each kind of file and block, a loader of a tape's own, and saving.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       tape.py [-real] [model]
#
#       A BASIC program that puts two numbers in memory is loaded, by the ROM's own LOAD, from files that say the same thing in each
#       kind of block. With -real, at the tape's own speed : flat out, but no part of it is skipped. It needs z80asm, and build/spectrum.
#
# *******************************************************************************************
# *******************************************************************************************

import concurrent.futures,os,struct,subprocess,sys,tempfile,zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM_FILE = os.path.join(HERE,"..","..","..","build","spectrum")
ADDRESS = 50000 - 0xC000                                                            # In bank 0, which is first in the dump

def Block(flag,data):                                                               # With its flag and check byte
    body = bytes([flag]) + data
    check = 0
    for b in body: check ^= b
    return body + bytes([check])

def Number(n): return str(n).encode() + bytes([14,0,0,n & 255,n >> 8,0])
def Line(n,data): return struct.pack(">H",n) + struct.pack("<H",len(data) + 1) + data + b"\r"

#       10 BORDER 2 : POKE 50000,123 : POKE 50001,45 : PAUSE 0      (and some length, so it takes a while)
PROGRAM = Line(10,b"\xE7" + Number(2) + b":\xF4" + Number(50000) + b"," + Number(123) + b":\xF4" + Number(50001) + b"," + Number(45)) \
        + Line(20,b"\xEA" + b"tape " * 100) + Line(30,b"\xF2" + Number(0))
HEADER = Block(0,b"\0" + b"test      " + struct.pack("<HHH",len(PROGRAM),10,len(PROGRAM)))
DATA = Block(255,PROGRAM)
BLOCKS = (HEADER,DATA)

def Bits(block): return [(b >> (7 - i)) & 1 for b in block for i in range(8)]
def Leader(block): return 8063 if block[0] < 128 else 3223
def Three(n): return struct.pack("<I",n)[:3]
def Waves(block):                                                                   # Every half wave
    return [2168] * Leader(block) + [667,735] + [n for b in Bits(block) for n in [1710 if b else 855] * 2] + [945]
def Tzx(*blocks): return b"ZXTape!\x1A\x01\x14" + b"".join(blocks)
def Turbo(block,zero,one): return b"\x11" + struct.pack("<HHHHHHBH",2168,667,735,zero,one,Leader(block),8,1000) + Three(len(block)) + block
def Pulses(waves): return b"".join(b"\x13" + bytes([len(waves[i:i + 255])]) + struct.pack("<%dH" % len(waves[i:i + 255]),*waves[i:i + 255]) for i in range(0,len(waves),255))
def Samples(block):                                                                 # At 79 cycles each
    bits,level,at,done = [],0,0,0
    for w in Waves(block):
        level ^= 1;at += w
        while done * 79 < at: bits.append(level);done += 1
    while len(bits) % 8: bits.append(level)
    data = bytes(int("".join(map(str,bits[i:i + 8])),2) for i in range(0,len(bits),8))
    return b"\x15" + struct.pack("<HHB",79,1000,8) + Three(len(data)) + data
def Runs(block):                                                                    # 44100 a second
    data,at,done = b"",0,0
    for w in Waves(block):
        at += w;n = round(at * 44100 / 3500000) - done;done += n
        data += bytes([n]) if 0 < n < 256 else b"\0" + struct.pack("<I",n)
    return b"\x18" + struct.pack("<IH",len(data) + 10,1000) + Three(44100) + b"\x01" + struct.pack("<I",len(Waves(block))) + data
def General(block):                                                                 # Its own symbols for the leader and the bits
    data = struct.pack("<HIBBIBB",1000,2,2,2,len(block) * 8,2,2)
    data += b"\0" + struct.pack("<HH",2168,0) + b"\0" + struct.pack("<HH",667,735) + b"\0" + struct.pack("<H",Leader(block)) + b"\1" + struct.pack("<H",1)
    data += b"\0" + struct.pack("<HH",855,855) + b"\0" + struct.pack("<HH",1710,1710) + block
    return b"\x19" + struct.pack("<I",len(data)) + data
def Pieces(block): return b"\x12" + struct.pack("<HH",2168,Leader(block)) + b"\x13\x02" + struct.pack("<HH",667,735) + b"\x14" + struct.pack("<HHBH",855,1710,8,1000) + Three(len(block)) + block


def Assemble(name):
    with tempfile.TemporaryDirectory() as d:
        subprocess.run([ "z80asm","-o",d + "/l.bin",HERE + "/" + name ],check = True)
        with open(d + "/l.bin","rb") as f: return f.read()

CLEAR,LOAD,CODE,RANDOMIZE,USR = b"\xFD",b"\xEF",b"\xAF",b"\xF9",b"\xC0"
STARTER = Line(10,CLEAR + Number(39999) + b":" + LOAD + b"\"\"" + CODE + b":" + RANDOMIZE + USR + Number(40000))
def Starts(program):                                                                # BASIC that loads it, and it
    return [ Block(0,b"\0" + b"starter   " + struct.pack("<HHH",len(STARTER),10,len(STARTER))),Block(255,STARTER),
             Block(0,b"\3" + b"program   " + struct.pack("<HHH",len(program),40000,32768)),Block(255,program) ]
OWN = Starts(Assemble("loader.asm"))
WAVES = Starts(Assemble("waves.asm"))
PHASE = Starts(Assemble("phase.asm"))
SECRET = bytes((i * 7 + (i >> 4)) & 255 for i in range(1024))
CHECK = 0
for value in SECRET: CHECK ^= value
SECRET += bytes([CHECK])

def Usual(block,pause = 1000): return b"\x10" + struct.pack("<HH",pause,len(block)) + block
def Own(leader,zero,one,pause = 1000): return b"\x11" + struct.pack("<HHHHHHBH",leader,600,650,zero,one,2000,8,pause) + Three(len(SECRET)) + SECRET

def Wave(rate):                                                                     # Both blocks, as how many samples each half wave is
    runs,at,done = [],0,0
    for block in BLOCKS:
        for w in Waves(block) + [3500000]:
            at += w
            n = round(at * rate / 3500000) - done
            done += n
            runs.append(n)
    return runs
def RLE(runs): return b"".join(bytes([n]) if n < 256 else b"\0" + struct.pack("<I",n) for n in runs)
def Csw1(): return b"Compressed Square Wave\x1A\x01\x01" + struct.pack("<HBB",44100,1,0) + b"\0\0\0" + RLE(Wave(44100))
def Csw2(packed):
    runs = Wave(44100)
    data = RLE(runs)
    return b"Compressed Square Wave\x1A\x02\x00" + struct.pack("<IIBBB",44100,len(runs),2 if packed else 1,0,0) + b"\0" * 16 + (zlib.compress(data) if packed else data)
def Wav(bits,channels):
    level,data = 0,bytearray()
    for n in Wave(22050):
        level = not level
        one = bytes([200 if level else 50]) if bits == 8 else struct.pack("<h",12000 if level else -12000)
        data += one * channels * n
    step = bits // 8 * channels
    form = b"fmt " + struct.pack("<IHHIIHH",16,1,channels,22050,22050 * step,step,bits)
    return b"RIFF" + struct.pack("<I",len(data) + 36) + b"WAVE" + form + b"data" + struct.pack("<I",len(data)) + bytes(data)

TAPES = {
    "a .tap" : ("t.tap",b"".join(struct.pack("<H",len(b)) + b for b in BLOCKS)),
    "$10, the Spectrum's own" : ("t.tzx",Tzx(*[ Usual(b) for b in BLOCKS ])),
    "$11, data at any speed" : ("t.tzx",Tzx(*[ Turbo(b,780,1560) for b in BLOCKS ])),
    "$12, $13 and $14, in pieces" : ("t.tzx",Tzx(*[ Pieces(b) for b in BLOCKS ])),
    "$13, only lengths" : ("t.tzx",Tzx(*[ Pulses(Waves(b)) + b"\x20" + struct.pack("<H",1000) for b in BLOCKS ])),
    "$15, samples" : ("t.tzx",Tzx(*[ Samples(b) for b in BLOCKS ])),
    "$18, runs of samples" : ("t.tzx",Tzx(*[ Runs(b) for b in BLOCKS ])),
    "$19, generalized" : ("t.tzx",Tzx(*[ General(b) for b in BLOCKS ])),
    "text, a group, a loop, a stop in 48K mode only" : ("t.tzx",Tzx(b"\x30\x05hello",b"\x32\x03\x00\x01\x00\x00",b"\x21\x01g",b"\x24\x02\x00\x20\x10\x00\x25",
        Turbo(HEADER,855,1710),b"\x22",b"\x35" + b"x" * 16 + struct.pack("<I",3) + b"abc",Turbo(DATA,855,1710),b"\x2A\0\0\0\0",b"\x20\0\0")),
    "a jump, and calls" : ("t.tzx",Tzx(b"\x23\x03\x00",Usual(DATA),b"\x20\x01\x00",b"\x26\x02\x00\x03\x00\x05\x00",b"\x20\0\0",b"\x20\x01\x00",Usual(HEADER),b"\x27",
        Usual(DATA),b"\x27")),
    "code first, which needs LOAD \"\"CODE" : ("t.tzx",Tzx(Usual(Block(0,b"\3" + b"code      " + struct.pack("<HHH",1000,50000,32768))),
        Usual(Block(255,bytes([ 123,45 ] * 500))))),
    "a program with no line to start at, which needs RUN" : ("t.tzx",Tzx(Usual(Block(0,b"\0unstarted " + struct.pack("<HHH",len(STARTER),32768,len(STARTER)))),
        *[ Usual(b) for b in OWN[1:] ],Own(2168,560,1120))),
    "a loader of its own" : ("t.tzx",Tzx(*[ Usual(b) for b in OWN ],Own(2168,560,1120))),
    "a loader of its own, slower" : ("t.tzx",Tzx(*[ Usual(b) for b in OWN ],b"\x20\x01\x00",Own(2300,600,1200))),
    "a tape that ends with its last bit" : ("t.tzx",Tzx(Usual(HEADER),Usual(DATA,0))),
    "a loader of its own, and the tape ends with its last bit" : ("t.tzx",Tzx(*[ Usual(b) for b in OWN ],Own(2168,560,1120,0))),
    "which way up it is, and how long 10 seconds are" : ("t.tzx",Tzx(*[ Usual(b) for b in WAVES ],Pulses([ 30000,40000 ]),
        b"\x20" + struct.pack("<H",10000),Pulses([ 10000,40000,10000,10000 ]))),
    "a .csw, version 1" : ("t.csw",Csw1()),
    "a .csw, version 2" : ("t.csw",Csw2(False)),
    "a .csw, version 2, packed" : ("t.csw",Csw2(True)),
    "a .wav" : ("t.wav",Wav(8,1)),
    "a .wav, 16 bit stereo" : ("t.wav",Wav(16,2))
}

#
#       A program can tell where in a frame it is when a block has ended, so "Fast" has to be where "Real" is. A count is 25 T-states.
#
IN_STEP = "interrupts come at the same place after a block, however it is loaded"
TAPES[IN_STEP] = ("t.tzx",Tzx(*[ Usual(b) for b in PHASE ],*[ Usual(Block(255,bytes([ n ] * 700)),300) for n in (0,85,255) ]))
FRAME,NEAR = 69888 // 25,40

def Counts(memory): return struct.unpack("<3H",memory[ADDRESS + 2:ADDRESS + 8])
def InStep(memory,other): return all(min((a - b) % FRAME,(b - a) % FRAME) <= NEAR for a,b in zip(Counts(memory),Counts(other)))

def Try(item):
    what,(name,data) = item
    with tempfile.TemporaryDirectory() as d:
        with open(d + "/" + name,"wb") as f: f.write(data)
        def Run(options):
            command = [ PROGRAM_FILE,"-storage",d,"-headless","-speed","0","-model",MODEL,"-load",d + "/" + name,"-frames","3000","-dump",d + "/m" ] + options
            subprocess.run(command,env = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy"),capture_output = True,timeout = 100)
            try:
                with open(d + "/m","rb") as f: memory = f.read()
                os.remove(d + "/m")
            except FileNotFoundError: memory = b""
            return memory if memory[ADDRESS:ADDRESS + 2] == bytes([ 123,45 ]) else None
        memory = Run(REAL)
        if memory is None or what != IN_STEP: return what,memory is not None
        other = Run([ "-real" ])
        if "-v" in sys.argv and other: print(Counts(memory),Counts(other))
        return what,other is not None and InStep(memory,other)

MODEL = ([ a for a in sys.argv[1:] if a[0] != "-" ] + [ "48k" ])[0]
REAL = [ "-real" ] if "-real" in sys.argv else []
failed = 0
with concurrent.futures.ThreadPoolExecutor(4) as pool:
    for what,ok in pool.map(Try,TAPES.items()):
        print(("ok      " if ok else "FAILED  ") + what)
        failed += not ok
sys.exit(failed != 0)
