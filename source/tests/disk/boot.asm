; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      boot.asm
;       Purpose :   A +3 boot sector, that tests the memory's modes.
;       Date :      29th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       The +3 loads this at $FE00, with banks 4,7,6,3 there, and jumps to $FE10. It writes each bank's number in it, then looks at what
;       each of the four modes has where. Bank 0 at $0100 on is what it saw : 4 of them for each mode, 16 in all, then $AA. The border
;       is green at the end.
;
        org $FE00
        db 0,0,40,9,2,1,3,2,$2A,$52,0,0,0,0,0,0 ; A +3's own disk, as FORMAT writes
start:  di
        ld sp,$FE00
        ld hl,$FE00                             ; Bank 7 is at the top in one of them, so this has to be in that too. It is at $4000 now.
        ld de,$7E00
        ld bc,512
        ldir
        ld bc,$1FFD
        ld a,4                                  ; Write their numbers, 8K into each bank : 4,7,6,3
        ld ($2000),a
        ld a,7
        ld ($6000),a
        dec a
        ld ($A000),a
        ld a,3
        ld ($E000),a
        out (c),a                               ; 4,5,6,7
        ld a,5
        ld ($6000),a
        ld a,1
        out (c),a                               ; 0,1,2,3
        ld ($6000),a
        inc a
        ld ($A000),a
        xor a
        ld ($2000),a
        ld iy,$0100
        ld a,1
modes:  ld ($FFF0),a                            ; (It is needed again with this bank at the top.)
        out (c),a
        ld a,($2000)
        ld h,a
        ld a,($6000)
        ld l,a
        ld a,($A000)
        ld d,a
        ld a,($E000)
        ld e,a
        ld a,1
        out (c),a
        ld (iy+0),h
        ld (iy+1),l
        ld (iy+2),d
        ld (iy+3),e
        ld de,4
        add iy,de
        ld a,($FFF0)
        add a,2
        cp 9
        jr nz,modes
        ld (iy+0),$AA
        ld a,4
        out ($FE),a
stop:   jr stop
        ds $10000 - $
