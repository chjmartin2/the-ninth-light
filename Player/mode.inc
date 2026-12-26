; Native CGA composite text, 80x100 cells of 8 dots x 2 raster lines.
; This is a static CRTC setup. No scanline ISR or miniature frames.
; Enter and return DS=CS. Return ES=B800h, DF=0. Clobber AX,CX,DX,SI.
enable_text:
    mov ax,0003h
    int 10h
    push cs
    pop ds
    cld
    mov dx,03d8h
    mov al,01h                ; 80 columns, blank while changing CRTC
    out dx,al
    inc dx
    xor al,al                 ; black overscan
    out dx,al
    mov dx,03d4h
    mov si,.setup
    mov cx,(.end-.setup)/2
.apply:
    lodsb
    out dx,al
    inc dx
    lodsb
    out dx,al
    dec dx
    loop .apply
    mov ax,0b800h
    mov es,ax
    mov dx,03d8h
    mov al,09h                ; enable video and burst, bit 7 of attr = bright BG
    out dx,al
    ret
.setup:
    db 3,0                    ; full-width horizontal sync (16 clocks)
    db 4,127, 5,6             ; 128 * 2 + 6 = 262 scanlines
    db 6,100, 7,112           ; 200 active lines, sync at line 224
    db 9,1, 10,20h            ; use glyph rows 0 and 1. Hide cursor.
.end:
