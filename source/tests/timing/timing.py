#!/usr/bin/env python3
# *******************************************************************************************
# *******************************************************************************************
#
#       Name :      timing.py
#       Purpose :   Tests how long instructions take while the ULA draws, the floating bus, and the interrupt.
#       Date :      29th December 2026
#       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
#
# *******************************************************************************************
# *******************************************************************************************
#
#       timing.py [-mame <its ROMs' directory>] [-v] [model ...]
#
#       It writes a program, which runs each of the instructions in TESTS once a frame. Each starts at 24 times, a T-state apart, when
#       the ULA is drawing the first line. After it are NOPs until the next interrupt : the address that this puts on the stack says
#       how long it took, to 4 T-states, and so where that changes says exactly.
#
#       With -mame the program is run in MAME as well, and what is different is shown. Without, the results are compared with those in
#       expected.txt, which -keep writes. It needs z80asm, and build/spectrum.
#
# *******************************************************************************************
# *******************************************************************************************

import os,subprocess,sys,tempfile,time

HERE = os.path.dirname(os.path.abspath(__file__))
PROGRAM = os.path.join(HERE,"..","..","..","build","spectrum")
EXPECTED = os.path.join(HERE,"expected.txt")
MODELS = { "48k":("spectrum",69888,14335,224),"128k":("spec128",70908,14361,228),"plus2":("specpls2",70908,14361,228),"plus3":("specpls3",70908,14361,228) }
STARTS = 24
RESULTS = 0xA000                                                                    # In bank 2, that nothing holds up
PREPARE = 70                                                                        # T-states before what is timed, to get ready in
FRAMES = 7500

#
#       Name, what is done before (it isn't timed), what is timed, and is A the result ?
#
TESTS = [
    ("LD A,(nn)","","ld a,($5E00)",False),
    ("LD (nn),A","","ld ($5E00),a",False),
    ("LD A,(nn), at the end of a line","","ld a,($5E00)",False),
    ("Four NOPs in it","","call $5E80",False),
    ("INC (HL)","ld hl,$5E00","inc (hl)",False),
    ("LDIR","ld hl,$5E00\nld de,$5E10\nld bc,3","ldir",False),
    ("LDIR, to it","ld hl,$9F00\nld de,$5E10\nld bc,3","ldir",False),
    ("PUSH","ld sp,$5E10","push hl",False),
    ("EX (SP),HL","ld sp,$5E10","ex (sp),hl",False),
    ("CPI","ld hl,$5E00","cpi",False),
    ("RLD","ld hl,$5E00","rld",False),
    ("BIT 0,(IX+1)","ld ix,$5E00","bit 0,(ix+1)",False),
    ("ADD HL,BC, with I there","ld a,$5E\nld i,a","add hl,bc",False),
    ("JR in it","","call $5E90",False),
    ("DJNZ in it","ld b,2","call $5EA0",False),
    ("IN A,(FE)","ld a,$FF","in a,($FE)",False),
    ("IN 40FE","ld bc,$40FE","in e,(c)",False),
    ("IN 40FF","ld bc,$40FF","in e,(c)",False),
    ("IN C0FF","ld bc,$C0FF","in e,(c)",False),
    ("IN C0FF, with bank 1","ld bc,$7FFD\nld a,$11\nout (c),a\nld b,$C0\nld c,$FF","in e,(c)",False),
    ("OUT 40FF","ld bc,$40FF","out (c),e",False),
    ("OUT FFFE","ld bc,$FFFE","out (c),b",False),
    ("OUTI","ld hl,$5E00\nld bc,$41FF","outi",False),
    ("Floating bus","ld a,$FF","in a,($FF)",True),
    ("Floating bus at 0FFD","ld bc,$0FFD","in a,(c)",True),
]
for bank in range(8):
    TESTS.append(("Bank {0}".format(bank),"ld bc,$7FFD\nld a,${0:02X}\nout (c),a".format(0x10 + bank),"ld a,($C000)",False))

def Delay(n):                                                                       # Code that takes this long : at least 12
    code = ""
    while n % 4:
        for time,what in ((9,"ld a,i"),(6,"inc de"),(7,"ld e,0")):
            if n % 4 == time % 4:
                code += what + "\n"
                n -= time
                break
    if n < 0: raise ValueError("too short a wait")
    return code + "nop\n" * (n // 4)

def LongDelay(n):                                                                   # Any longer one. It uses A, BC and DE
    loops = (n - 37 - 12) // 24
    return "ld bc,{0}\ncall wait\n".format(loops) + Delay(n - 37 - loops * 24)

def Time(before):                                                                   # What these take
    times = { "ld hl":10,"ld de":10,"ld bc":10,"ld sp":10,"ld ix":14,"ld a,":7,"ld i,":9,"ld b,":7,"ld c,":7,"out (":12 }
    return sum(times[line[:5]] for line in before.split("\n") if line)

def Tests(model):
    if model == "48k": return [ t for t in TESTS if "ank" not in t[0] ]
    if model == "plus3": return TESTS
    return [ t for t in TESTS if "0FFD" not in t[0] ]                               # (Reading that port writes to 7FFD, on these.)

def Source(model):
    first = MODELS[model][2]
    out = [ """
        org $8000
        di
        ld sp,$BFF0
        ld bc,$7FFD
        ld a,$10
        out (c),a
        ld a,7
        out ($FE),a
        ld hl,$4000
fill:   ld a,l
        xor h
        and $7E
        or 1                                    ; (On a +3 bit 0 is always 1.)
        ld (hl),a
        inc hl
        ld a,h
        cp $5B
        jr nz,fill
        ld hl,$BE00
        ld de,$BE01
        ld bc,256
        ld (hl),$BD
        ldir
        ld a,$C3
        ld ($BDBD),a
        ld hl,taken
        ld ($BDBE),hl
        ld hl,routines
        ld de,$5E80
        ld bc,48
        ldir
        ld iy,tests
        ld ix,starts
        jp next
;
;       IY is at the test's address, and IX at that of the wait before it.
;
next:   ld sp,$BFF0
        ld a,$BE
        ld i,a
        im 2
        ld ix,(start)
        ld l,(ix+0)
        ld h,(ix+1)
        inc ix
        inc ix
        ld a,h
        or l
        jp nz,go
        ld ix,starts                            ; Now the next test
        ld (start),ix
        inc iy
        inc iy
        jp next
go:     ld (start),ix
        ld (test),hl
        ld l,(iy+0)
        ld h,(iy+1)
        ld (body+1),hl
        ld a,h
        or l
        jp z,finished
;
;       Make the interrupt come exactly as an instruction ends. From one to the NOPs is a frame less one T-state, and some NOPs, so each
;       is seen a T-state nearer to when it came, until it is a NOP later. Then it is 3 T-states late.
;
        ld hl,0
        ld (last),hl
        ld ix,sync
        ei
        halt
sync:   ld de,(last)                            ; 47 T-states since it was taken
        ld (last),hl
        or a
        sbc hl,de
        ld a,l
        cp 1
        jp z,ready
        ld bc,2498                              ; 10 + 17 + 24 n + 10 + 4 + 7 + 4 + 28 : a multiple of 4
        call wait
        nop
        ld a,0
        nop
        ld ix,sync
        ei
        jp nops
ready:  ld bc,2498                              ; 47 + 76 + 37 + 24 n + 7 + 20 + 14 : 1 more than a multiple of 4
        call wait
        ld a,0
        ld ix,(test)
        ei
        jp nops
finished:
        ld a,$AA
        ld ($A7FF),a
forever: jr forever
;
;       An interrupt : go to IX, with HL where it was. This is 47 T-states after it was taken.
;
taken:  pop hl
        jp (ix)
wait:   dec bc                                  ; 24 each, and 10
        ld a,b
        or c
        jp nz,wait
        ret
;
;       After a test : wait for most of the frame, then the NOPs, and see where they were interrupted.
;
rest:   ld bc,2050
        call wait
        ld ix,rested
        ei
        jp nops
rested: jp store
store:  ex de,hl
        ld hl,(at)
        ld (hl),e
        inc hl
        ld (hl),d
        inc hl
        ld (at),hl
        jp next
restvalue:
        ld l,a
        ld h,0
        jp store
body:   jp 0
last:   dw 0
start:  dw starts
test:   dw 0
at:     dw $A000
;
;       These are copied to 5E80.
;
routines:
        nop
        nop
        nop
        nop
        ret
        ds 11
        jr there
there:  ret
        ds 13
again:  djnz again
        ret
        ds 13
""" ]
    tests = Tests(model)
    for n,(title,before,code,isValue) in enumerate(tests):
        wait = PREPARE - Time(before) + (116 if "end of a line" in title else 0)
        out.append("t{0}:\n{1}{2}{3}\n".format(n,Delay(wait),before + "\n",code) + ("jp restvalue\n" if isValue else "ld sp,$BFF0\nld a,$BE\nld i,a\njp rest\n"))
    for d in range(STARTS): out.append("d{0}:\n{1}jp body\n".format(d,LongDelay(first - 20 + d - 47 - 20 - PREPARE)))
    return "\n".join(out) + "\ntests:\n" + "".join("dw t{0}\n".format(n) for n in range(len(tests))) + "dw 0\nstarts:\n" + \
           "".join("dw d{0}\n".format(d) for d in range(STARTS)) + "dw 0\nds ($100 - ($ & $FF)) & $FF\nnops: ds 3000\nend:\n"

# *******************************************************************************************
#
#                                        Running it
#
# *******************************************************************************************

def Run(model,code,frames,what):                                                   # Run it in this emulator, and return what(link)
    sys.path.insert(0,os.path.join(HERE,"..","..","scripts"))
    import control
    port = 18000 + (os.getpid() * 4 + list(MODELS).index(model)) % 40               # (So that two at once are apart)
    environment = dict(os.environ,SDL_VIDEODRIVER = "dummy",SDL_AUDIODRIVER = "dummy")
    with tempfile.TemporaryDirectory() as card:
        p = subprocess.Popen([ PROGRAM,"-storage",card,"-headless","-model",model,"-speed","0","-control",str(port) ],
                             stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,env = environment)
        try:
            for i in range(50):
                try:
                    link = control.Link("tcp:localhost:{0}".format(port))
                    break
                except control.ControlError: time.sleep(0.1)
            link.Command("PAUSE")
            for i in range(0,len(code),2048): link.Command("POKE","{0:X}".format(0x8000 + i),code[i:i + 2048].hex())
            link.Command("SETREG","PC","8000")
            link.Command("RUN","{0:X}".format(frames))
            while int(link.Command("STATUS").split()[1],16): time.sleep(0.05)
            return what(link)
        finally:
            p.terminate()
            p.wait()

def Picture(link):                                                                  # What is on the display
    from PIL import Image
    data = b""
    line = b""
    for y in range(720):
        runs = link.Command("LINE","{0:X}".format(y))
        if runs != "=": line = b"".join(bytes.fromhex(runs[i + 3:i + 9]) * int(runs[i:i + 3],16) for i in range(0,len(runs),9))
        data += line
    return Image.frombytes("RGB",(1280,720),data)

def Here(model,code):                                                               # In this emulator : its results
    return Run(model,code,FRAMES,lambda link: b"".join(bytes.fromhex(link.Command("PEEK","{0:X}".format(RESULTS + i),"400")) for i in (0,0x400)))

MAME = """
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
        local f = io.open("{2}","wb")
        for a = {3},{3} + 0x7FF do f:write(string.char(space:read_u8(a))) end
        f:close()
        manager.machine:exit()
    end
end)
"""

def Mame(model,code,roms):
    with tempfile.TemporaryDirectory() as directory:
        name = lambda n: os.path.join(directory,n)
        with open(name("code.bin"),"wb") as f: f.write(code)
        with open(name("run.lua"),"w") as f: f.write(MAME.format(name("code.bin"),FRAMES + 5,name("results.bin"),RESULTS))
        subprocess.run([ "mame",MODELS[model][0],"-rompath",roms,"-video","none","-sound","none","-nothrottle","-skip_gameinfo","-cfg_directory",directory,
                         "-nvram_directory",directory,"-autoboot_script",name("run.lua"),"-autoboot_delay","0" ],cwd = directory,
                       stdout = subprocess.DEVNULL,stderr = subprocess.DEVNULL,timeout = 600)
        with open(name("results.bin"),"rb") as f: return f.read()

def Assemble(model):
    with tempfile.TemporaryDirectory() as directory:
        with open(os.path.join(directory,"t.asm"),"w") as f: f.write(Source(model))
        subprocess.run([ "z80asm","-o",os.path.join(directory,"t.bin"),os.path.join(directory,"t.asm") ],check = True)
        with open(os.path.join(directory,"t.bin"),"rb") as f: code = f.read()
    if len(code) > RESULTS - 0x8000: raise ValueError("The program is too big : {0}".format(len(code)))
    return code

def Rows(model,results):                                                            # For each test, what each start gives, less the first's
    if results[0x7FF] != 0xAA: raise ValueError(model + " : it hasn't finished")
    rows = {}
    for n,(title,before,code,isValue) in enumerate(Tests(model)):
        row = [ results[i] | (results[i + 1] << 8) for i in range(n * STARTS * 2,(n + 1) * STARTS * 2,2) ]
        rows[title] = " ".join("{0:02X}".format(v) if isValue else "{0:3d}".format(v & 0xFFF) for v in row)
    return rows

def main():
    args = sys.argv[1:]
    roms = args[args.index("-mame") + 1] if "-mame" in args else None
    expected = {}
    if os.path.exists(EXPECTED):
        with open(EXPECTED) as f:
            for line in f:
                model,title,row = line.rstrip("\n").split("|")
                expected[model,title] = row
    failed = 0
    lines = []
    for model in [ a for a in args if a in MODELS ] or MODELS:
        code = Assemble(model)
        here = Rows(model,Here(model,code))
        there = Rows(model,Mame(model,code,roms)) if roms else None
        wrong = 0
        for title,row in here.items():
            lines.append("|".join([ model,title,row ]))
            other = there[title] if there else expected.get((model,title),row)
            if other != row or "-v" in args: print("{0:6}{1:34}{2}\n{3:40}{4}".format(model,title,row,"",other))
            wrong += other != row
        print("{0:6}{1} tests, {2} different".format(model,len(here),wrong))
        failed += wrong
    if "-keep" in args:
        with open(EXPECTED,"w") as f: f.write("\n".join(lines) + "\n")
    return failed != 0

if __name__ == "__main__": sys.exit(main())
