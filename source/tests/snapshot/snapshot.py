#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      snapshot.py
#       Purpose :   Tests snapshots : .sna, .z80 of each version, and .szx, as they are and in a .zip.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       It makes files that say the same thing, and looks at the machine after each is loaded. It needs build/spectrum.
#
# *******************************************************************************************
# *******************************************************************************************

import io,os,struct,subprocess,sys,tempfile,time,zipfile,zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0,os.path.join(HERE,"..","..","scripts"))
import control

PROGRAM = os.path.join(HERE,"..","..","..","build","spectrum")
MODELS = [ "16k","48k","128k","plus2","plus2a","plus3" ]

#       A program at $8000 that only waits, in memory where each bank is different
AF,BC,DE,HL,AF2,BC2,DE2,HL2,IX,IY,SP,PC,I,R = 0x1234,0x2345,0x3456,0x4567,0x5678,0x6789,0x789A,0x89AB,0x9ABC,0xABCD,0xBF00,0x8000,0x3F,0x55
BORDER = 5
P7FFD = 0x13
AY = [ 0x11,0x02,0x33,0x04,0x55,0x06,0x07,0x38,0x0F,0x0E,0x0D,0x7A,0x0B,0x0C,0,0 ]

def Banks():
    banks = [ bytearray((b * 16 + (i & 15) if (i >> 6) & 1 else 0xED if (i >> 9) & 1 else 0) for i in range(16384)) for b in range(8) ]
    banks[2][:3] = b"\xF3\x18\xFE"                                                  # DI : JR to itself
    return banks
BANKS = Banks()

def Sna48():
    pushed = [ bytearray(b) for b in BANKS ]
    pushed[2][SP - 2 - 0x8000:SP - 0x8000] = struct.pack("<H",PC)
    return Header(SP - 2) + bytes(pushed[5] + pushed[2] + pushed[0])
def Header(sp): return struct.pack("<BHHHHHHHHHBBHHBB",I,HL2,DE2,BC2,AF2,HL,DE,BC,IY,IX,0,R,AF,sp,1,BORDER)
def Sna128():
    paged = P7FFD & 7
    return Header(SP) + bytes(BANKS[5] + BANKS[2] + BANKS[paged]) + struct.pack("<HBB",PC,P7FFD,0) + b"".join(bytes(BANKS[b]) for b in range(8) if b not in (5,2,paged))

def Pack(data):                                                                     # As .z80 does
    out,i = bytearray(),0
    while i < len(data):
        n = 1
        while i + n < len(data) and data[i + n] == data[i] and n < 255: n += 1
        if n >= (2 if data[i] == 0xED else 5) :
            out += bytes([ 0xED,0xED,n,data[i] ])
            i += n
        else:
            out.append(data[i])
            i += 1
            if out[-1] == 0xED and i < len(data):                                   # What is after a single ED isn't packed
                out.append(data[i])
                i += 1
    return bytes(out)
def Z80Header(pc,flags):
    return struct.pack(">BB",AF >> 8,AF & 255) + struct.pack("<HHHHBBB",BC,HL,pc,SP,I,R & 127,(R >> 7) | (BORDER << 1) | flags) + \
           struct.pack("<HHHH",DE,BC2,DE2,HL2) + struct.pack(">H",AF2) + struct.pack("<HHBBB",IY,IX,0,0,1)
def Z801(isPacked):
    data = bytes(BANKS[5] + BANKS[2] + BANKS[0])
    return Z80Header(PC,0x20 if isPacked else 0) + (Pack(data) + b"\0\xED\xED\0" if isPacked else data)
def Z80(version,hardware,is128,isPacked = True,port1FFD = 0,first = 3):
    extra = struct.pack("<HBBBBB",PC,hardware,P7FFD if is128 else 0,0,0,0) + bytes(AY)
    if version == 3: extra += bytes(31) + (bytes([ port1FFD ]) if port1FFD else b"")
    out = Z80Header(0,0) + struct.pack("<H",len(extra)) + extra
    for bank,page in ([ (b,b + first) for b in range(8) ] if is128 else [ (5,8),(2,4),(0,5) ]):
        data = Pack(BANKS[bank]) if isPacked else bytes(BANKS[bank])
        out += struct.pack("<HB",len(data) if isPacked else 0xFFFF,page) + data
    return out

def Szx(machine,isPacked):
    part = lambda name,data: name + struct.pack("<I",len(data)) + data
    out = b"ZXST" + bytes([ 1,4,machine,0 ])
    out += part(b"Z80R",struct.pack("<HHHHHHHHHHHHBBBBBIBBH",AF,BC,DE,HL,AF2,BC2,DE2,HL2,IX,IY,SP,PC,I,R,0,0,1,1000,0,0,0))
    out += part(b"SPCR",bytes([ BORDER,P7FFD if machine > 1 else 0,0,BORDER ]) + bytes(4))
    if machine > 1: out += part(b"AY\0\0",bytes([ 0,0 ]) + bytes(AY))
    for b in (range(8) if machine > 1 else (5,2,0)):
        out += part(b"RAMP",struct.pack("<HB",1 if isPacked else 0,b) + (zlib.compress(bytes(BANKS[b])) if isPacked else bytes(BANKS[b])))
    return out

def Zip(name,data):
    out = io.BytesIO()
    with zipfile.ZipFile(out,"w",zipfile.ZIP_DEFLATED) as z:
        z.writestr("readme.txt","Nothing to load")
        z.writestr(name,data)
    return out.getvalue()

FILES = [                                                                           # Name, data, the model it asks for, is there an AY in it ?
    ("a.sna",Sna48(),"48k",False),
    ("a.sna",Sna128(),"128k",False),
    ("a.z80",Z801(False),"48k",False),
    ("a.z80",Z801(True),"48k",False),
    ("a.z80",Z80(2,0,False),"48k",False),
    ("a.z80",Z80(2,3,True),"128k",True),
    ("a.z80",Z80(3,4,True),"128k",True),
    ("a.z80",Z80(3,0,False,False),"48k",False),
    ("a.z80",Z80(3,7,True,True,4),"plus3",True),
    ("a.z80",Z80(3,12,True),"plus2",True),
    ("a.z80",Z80(3,13,True,True,4),"plus2a",True),
    ("a.z80",Z80(3,10,True,True,0,0),"128k",True),                                  # A Scorpion's, with the banks' own numbers
    ("a.szx",Szx(1,True),"48k",False),
    ("a.szx",Szx(2,True),"128k",True),
    ("a.szx",Szx(3,False),"plus2",True),
    ("a.szx",Szx(5,True),"plus3",True),
    ("a.zip",Zip("a.z80",Z80(3,4,True)),"128k",True),
    ("a.zip",Zip("a.sna",Sna48()),"48k",False)
]
failed = 0
for number,(name,data,wanted,hasAY) in enumerate(FILES):
    with tempfile.TemporaryDirectory() as card:
        path = os.path.join(card,name)
        with open(path,"wb") as f: f.write(data)
        port = 18040 + (os.getpid() + number) % 20
        process = subprocess.Popen([ PROGRAM,"-storage",card,"-headless","-model","48k" if wanted != "48k" else "16k","-load",path,"-control",str(port) ],
                                   stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy"))
        for i in range(50):
            try:
                link = control.Link("tcp:localhost:{0}".format(port))
                break
            except control.ControlError: time.sleep(0.1)
        link.Command("PAUSE")
        ports = [ int(x,16) for x in link.Command("PORTS").split() ]
        registers = [ int(x,16) for x in link.Command("REGS").split() ]
        memory = lambda a: bytes.fromhex(link.Command("PEEK","{0:X}".format(a),"100"))
        wrong = []
        if MODELS[ports[0]] != wanted: wrong.append("it is a " + MODELS[ports[0]])
        if ports[1] & 7 != BORDER: wrong.append("the border is {0}".format(ports[1] & 7))
        if wanted != "48k" and ports[2] != P7FFD: wrong.append("7FFD is {0:02X}".format(ports[2]))
        if hasAY and ports[6:6 + 14] != AY[:14]: wrong.append("the AY")
        if registers[:7] != [ AF,BC,DE,HL,IX,IY,SP ]: wrong.append("the registers")
        if registers[7] != PC + 1: wrong.append("PC is {0:04X}".format(registers[7]))
        if registers[8:12] != [ AF2,BC2,DE2,HL2 ]: wrong.append("the other registers")
        if registers[12] != I or registers[14] != 1: wrong.append("I or IM")
        for address,bank in ((0x4000,5),(0x8100,2),(0xC000,P7FFD & 7 if wanted != "48k" else 0),(0xFE00,P7FFD & 7 if wanted != "48k" else 0)):
            if memory(address) != bytes(BANKS[bank][address & 0x3FFF:(address & 0x3FFF) + 256]): wrong.append("what is at {0:04X}".format(address))
        print(("FAILED  " if wrong else "ok      ") + "{0:6} {1:7} {2}".format(name,wanted,", ".join(wrong)))
        failed += len(wrong) != 0
        process.terminate()
        process.wait()
sys.exit(failed != 0)
