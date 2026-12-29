; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      stripes.asm
;       Purpose :   Test the picture : the border changed at each T-state of a line, and attributes changed as they are drawn.
;       Date :      29th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       Defined outside : LINE, the T-states in a line, and START, how long to wait after the interrupt.
;
        org $8000
        di
        ld sp,$BFF0
        ld hl,$4000                             ; A pattern
pixels: ld a,h
        rrca
        xor l
        ld (hl),a
        inc hl
        ld a,h
        cp $58
        jr nz,pixels
attributes:
        ld a,l
        and $7F
        ld (hl),a
        inc hl
        ld a,h
        cp $5B
        jr nz,attributes
        ld hl,$BE00
        ld de,$BE01
        ld bc,256
        ld (hl),$BD
        ldir
        ld a,$C3
        ld ($BDBD),a
        ld hl,frame
        ld ($BDBE),hl
        ld a,$BE
        ld i,a
        im 2
        ei
forever:
        halt
        jr forever
;
;       Each frame : lines of coloured border, a T-state later each line, then an attribute that is written on every line.
;
frame:  ld bc,START / 26
wait:   dec bc
        ld a,b
        or c
        jp nz,wait
        ld b,60
stripes:
        ld a,b                                  ; 4
        and 7                                   ; 7
        out ($FE),a                             ; 11
        xor 7                                   ; 7
        out ($FE),a                             ; 11
        ld hl,(0)                               ; 16
        ld hl,(0)
        ld hl,(0)
        ld hl,(0)
        ld hl,(0)
        ld hl,(0)
        ds (LINE + 1 - 149) / 4                 ; 4 each
        djnz stripes                            ; 13
        ld b,120
        ld hl,$5900
colours:
        ld (hl),b
        inc hl
        ld (hl),b
        inc hl
        ld (hl),b
        dec hl
        dec hl
        ld a,b
        out ($FE),a
        ds 25
        djnz colours
        ei
        ret
