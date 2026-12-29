; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      phase.asm
;       Purpose :   How long after each block of a tape the next interrupt is, for tape.py.
;       Date :      29th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************

        org     40000

        ld      hl,50002                            ; Where the counts go
        ld      b,3
next:   push    bc
        push    hl
        ld      ix,51000                            ; The ROM's loader, for a block of 700 bytes
        ld      de,700
        ld      a,255
        scf
        call    0x0556
        ld      bc,0
        ld      hl,0x5C78                           ; FRAMES, which the interrupt adds to
        ld      a,(hl)
wait:   inc     bc
        cp      (hl)
        jr      z,wait
        pop     hl
        ld      (hl),c
        inc     hl
        ld      (hl),b
        inc     hl
        pop     bc
        djnz    next
        ld      hl,123+45*256                       ; Done
        ld      (50000),hl
        di
        halt
