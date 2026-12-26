; Encore. CS holds the score player, tables and the resumable drawing job.
; ES is B800 on every call. A carry return requests another timed slice.
%include "mode.inc"
%include "scenes.inc"
%include "assets.inc"

ART_BYTES_LOW equ ART_LENGTH & 65535
ART_BYTES_HIGH equ ART_LENGTH >> 16
v_mode db 3
v_tick dw -1
v_local dw 0
v_shown dw 1
v_frames dw 0
v_skipped dw 0
v_roll_count dw 0
v_fx_count dw 0
v_scroll_count dw 0
v_blends dw 0
vl_count dw 0
w_count dw 0
v_job dw 0
shot dw 0
row dw 0
frame dw 0
stream dw 0
bank dw 0
mask dw 0
cursor dw 0
previous dw -1
star_label db ' DUETS=$'
star_next dw star_accents
star_accents: incbin "accents.bin"
star_hits:
doubles dw 0
dma_start dw 0
star_serial db 0
slots times 9 dw 0

%macro again 1
    mov word [v_job],%1
    stc
    ret
%endmacro

visual_init:
    mov ah,0fh
    int 10h
    mov [v_mode],al
    call enable_text
    mov dx,3d8h
    mov al,12h
    out dx,al
    mov si,mode40
    call set_width
    mov bx,16
.addr:
    mov ax,[show_seg]
    add ax,[frost_photos+bx]
    mov [slots+bx],ax
    sub bx,2
    jnc .addr
    mov word [v_shown],1
    mov ds,[slots]
    xor si,si
    xor di,di
    mov cx,8000
    rep movsw
    push cs
    pop ds
    mov si,mode80
    call set_width
    mov dx,03d8h
    mov al,9
    out dx,al
    ret
visual_done:
    xor ah,ah
    mov al,[v_mode]
    int 10h
    cld
    ret

%include "blank.inc"
%include "cut.inc"
%include "lights.inc"
%include "unfold.inc"
%include "salute.inc"
%include "overlay.inc"
%include "patterns.inc"
%include "recital.inc"
%include "tunnel.inc"
%include "street.inc"
%include "polish.inc"
%include "ivory.inc"
%include "deck.inc"
%include "scope.inc"
