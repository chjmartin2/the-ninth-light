bell_label db 13,10,'BELL_FIELDS=$'
rescue_label db ' SHORT=$'
bell_fields dw 0
bell_rescue dw 0

; Every transition writes the final photo into B800 in bounded pieces.
; The source address and progress survive music and sample interrupts.
draw_step:
    cmp word [v_job],0
    je .tick
    jmp word [v_job]
.tick:
    cmp ax,[v_tick]
    jne .new
    clc
    ret
.new:
    mov dx,ax
    sub dx,[v_tick]
    dec dx
    add [v_skipped],dx
    mov [v_tick],ax
    inc word [v_frames]
    mov bx,[shot]
    cmp bx,last_shot
    jae .same
    cmp ax,[starts+bx+2]
    jb .same
    add bx,2
    mov [shot],bx
    mov byte [grant_late],0
    mov word [grant_wait],0
    mov byte [act_valid],0
    inc word [v_shown]
    inc word [v_blends]
    mov word [previous],-1
    mov word [phase],0
    mov word [points],0
    mov word [cursor],0
    mov word [scratch],0
.ready:
    push ax
    call beam_init
    pop ax
    mov word [opened],0
    mov word [row],0
    mov word [flare],0

    mov word [first_view],1
    mov si,[plates+bx]
    xor dx,dx
    or si,si
    js .blank
    mov dx,[slots+si]
.blank:
    mov [bank],dx
    cmp bx,24
    jne .prepared
    mov dx,[slots+4]
    mov [bank],dx
.prepared:
    mov word [reveal],1
.same:
    inc word [counts+bx]
    sub ax,[starts+bx]
    mov [v_local],ax
    mov word [row],0
    inc word [v_fx_count]
    mov si,[eventptr+bx]
    add si,ax
    mov dl,[si]
    mov dh,dl
    and dl,15
    mov cl,4
    shr dh,cl
    mov [beat],dx
    cmp word [reveal],0
    je .run
    again enter
.run:
    cmp word [wide_page],0
    je .animate
    inc word [wide_work+bx]
.animate:
    jmp word [handlers+bx]
done:
    mov word [v_job],0
    clc
    ret

scratch dw 0
first_view dw 1
phase dw 0
points dw 0
angle dw 0
center dw 0
reveal dw 0
opened dw 0
beat db 0
lead db 0
flare dw 0
opl_ref dw opl
section .bss
erase_list resw 512
section .text
; Keep vertical timing fixed at 262 lines. Change horizontal
; timing and clock together at vertical retrace. New and Old CGA both
; keep color burst. During reload use low bandwidth with video off.
mode40 db 56,40,45,10
mode80 db 113,80,90,0
set_width:
    mov dx,03d4h
    xor ax,ax
    mov cx,4
.loop:
    out dx,al
    mov ah,al
    lodsb
    inc dx
    out dx,al
    dec dx
    mov al,ah
    inc al
    loop .loop
    mov ax,12
    out dx,ax
    inc ax
    out dx,ax
    ret
; Carillon uses the same fixed 40x100 mode as the string scopes.
wide_list db 0,1,0,1,1,0,1,0,1,0,1,0,0,0,1,0,0,0,0
wide_page dw 0
page_size dw 0
enter:
    long_blank
    mov dx,3d8h
    cmp word [shot],34
    jne .normal
    ; Disabled 320 graphics displays color zero during the hidden load.
    ; It inherits the 40-character clock and 262 lines of the spiral.
    mov al,2
    out dx,al
    inc dx
    mov al,15
    out dx,al
    mov byte [fade_color],15
    mov ax,[sample_pit]
    mov [fade_time],ax
    cmp word [gilt_ready],16000
    jne .skip
    mov ax,[slots+8]
    mov [bank],ax
    jmp short .width
.skip:
    mov word [lit_row],85
    jmp short .width
.normal:
    mov al,12h
    out dx,al
    inc dx
    xor al,al
    out dx,al
.width:
    mov si,mode40
    call set_width
    sti
    mov bx,[shot]
    shr bx,1
    xor ax,ax
    mov al,[wide_list+bx]
    mov [wide_page],ax
    mov cx,16384
    or ax,ax
    jz .regular
    mov cx,8000
.regular:
    mov [page_size],cx
    mov word [opened],0
    again transfer
transfer:
    mov di,[opened]
    mov cx,[page_size]
    sub cx,di
    shr cx,1
    cmp cx,128
    jbe .limit
    mov cx,128
.limit:
    cmp word [bank],0
    je .clear
    cmp di,16000
    jae .clear
    cmp di,15872
    jb .copy
    mov cx,64
.copy:
    mov si,di
    mov ds,[bank]
    rep movsw
    push cs
    pop ds
    jmp short .step
.clear:
    xor ax,ax
    rep stosw
.step:
    mov [opened],di
    ; Let the white core decay to gold during the load. No extra waits.
    cmp word [shot],34
    jne .progress
    cmp di,4096
    jb .progress
    call beam_claim
    jc .progress
    call fade_next
    sti
.progress:
    cmp di,[page_size]
    jb .more
    again light_up
.more:
    again transfer
fade_time dw 0
fade_color db 15
fade_next:
    mov ax,[fade_time]
    sub ax,[sample_pit]
    cmp ax,9500
    jb .wait
    mov al,14
    cmp byte [fade_color],15
    je .emit
    cmp di,10240
    jb .wait
    cmp byte [fade_color],6
    je .wait
    mov al,6
.emit:
    mov dx,03d9h
    out dx,al
    mov [fade_color],al
    mov ax,[sample_pit]
    mov [fade_time],ax
.wait:
    ret
light_up:
    long_blank
    cmp word [bank],0
    je show_text.bitmap
    cmp word [wide_page],0
    jne show_text.text40
    cmp word [shot],34
    jne .arm
    cmp byte [fade_color],6
    jne .finish_fade
    mov ax,[fade_time]
    sub ax,[sample_pit]
    cmp ax,9500
    jae .ready_fade
.finish_fade:
    mov di,16384
    call fade_next
    again light_up
.ready_fade:
    ; Change both dot clock and horizontal total within the same line.
    mov dx,03d4h
    mov ax,7100h
    out dx,ax
    mov dx,03d8h
    mov al,9
    out dx,al
    mov dx,03d4h
    mov ax,5001h
    out dx,ax
    mov ax,5a02h
    out dx,ax
    mov ax,0003h
    out dx,ax
    mov dx,03d9h
    xor al,al
    out dx,al
    mov al,9
    jmp short show_text.show
.arm:
    mov si,mode80
    call set_width
    mov dx,03d8h
    mov al,1
    out dx,al
    again show_text
show_text:
    long_blank
    mov al,9
    jmp short .show
.text40:
    cmp word [shot],8
    jne .wide
    mov word [bell_rescue],1
.wide:
    mov al,8
    jmp short .show
.bitmap:
    mov dx,03d9h
    mov al,15
    out dx,al
    mov al,1ah
.show:
    mov dx,03d8h
    out dx,al
    mov word [reveal],0
    mov byte [grant_late],0
    mov word [grant_wait],0
    cmp word [shot],18
    jne .ready
    ; The loaded moon plate already contains the complete first pose.
    mov word [previous],0
    mov word [poses_seen],1
.ready:
    jmp done
