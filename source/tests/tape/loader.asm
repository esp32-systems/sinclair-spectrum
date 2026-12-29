; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      loader.asm
;       Purpose :   A loader of a tape's own : its own timing, and it reads the tape itself.
;       Date :      29th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       It loads 1024 bytes to $C000 : a leader of 1000 half waves or so, one of less than half as long, then bits, the longer a 1. The
;       last byte is what the others come to, by XOR. 50000 is then 123, and 50001 is 45. If not the border is red.
;
        org 40000
        di
        ld ix,$C000
        ld de,1025
        ld h,0                                  ; The XOR so far
        in a,($FE)
        and $40
        ld c,a
leader: ld b,0                                  ; 200 half waves of the leader, all long
        ld l,200
more:   call edge
        jr nc,leader
        cp 40
        jr c,leader
        dec l
        jr nz,more
sync:   call edge
        jr nc,leader
        cp 24
        jr nc,sync
        call edge                               ; And the other half
byte:   ld l,1
bit:    call edge
        jr nc,failed
        ld b,a
        push bc
        call edge
        pop bc
        jr nc,failed
        add a,b
        cp 42                                   ; Both halves of a 0 are about 28, and of a 1 about 56
        ccf
        rl l
        jr nc,bit
        ld a,l
        ld (ix+0),a
        xor h
        ld h,a
        inc ix
        dec de
        ld a,d
        or e
        jr nz,byte
        ld a,h
        or a
        jr nz,failed
        ld a,123
        ld (50000),a
        ld a,45
        ld (50001),a
        ld a,4
        out ($FE),a
stop:   jr stop
failed: ld a,2
        out ($FE),a
        jr stop
;
;       Wait for the level to change. A is how long, 41 T-states each, and the carry is clear if it was too long.
;
edge:   ld b,0
again:  inc b                                   ; 4
        ret z                                   ; 5
        in a,($FE)                              ; 11
        xor c                                   ; 4
        and $40                                 ; 7
        jr z,again                              ; 12, and 43 in all
        ld a,c
        xor $40
        ld c,a
        and 7
        out ($FE),a
        ld a,b
        scf
        ret
