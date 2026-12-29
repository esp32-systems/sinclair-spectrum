; *******************************************************************************************
; *******************************************************************************************
;
;       Name :      waves.asm
;       Purpose :   Looks at which way up the tape's level is, and how fast the tape goes.
;       Date :      29th December 2026
;       Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
;
; *******************************************************************************************
; *******************************************************************************************
;
;       The tape has a high half wave, 10 seconds of silence, which is low, then one that is high for four times as long as the low one
;       after it. 10 seconds is 500 frames on the 48K, and 494 on the later ones (limits.md). If it is all so 50000 is then 123, and 50001 is
;       45. If not the border is red, and 50002 has how many frames it was.
;
        org 40000
        ei
        call high
        call low
        ld hl,(23672)                           ; FRAMES
        push hl
        call high
        ld hl,(23672)
        pop de
        and a
        sbc hl,de
        ld (50002),hl
        ld de,491
        and a
        sbc hl,de
        jr c,failed
        ld de,14                                ; 491 to 504
        and a
        sbc hl,de
        jr nc,failed
        di
        call low                                ; How long it was high,
        push de
        call high                               ; and then low
        pop hl
        and a
        sbc hl,de
        jr c,failed
        sbc hl,de
        jr c,failed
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
;       Wait for it to be high, or low. DE is how many times it looked.
;
high:   ld de,0
high2:  inc de
        in a,($FE)
        and $40
        jr z,high2
        ret
low:    ld de,0
low2:   inc de
        in a,($FE)
        and $40
        jr nz,low2
        ret
