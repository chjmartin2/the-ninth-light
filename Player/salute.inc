; Reuse the unlit spiral list to restore every affected sky pixel.
; Each slice is shorter than one mixer window. The schedule is based
; on absolute time so a late frame cannot delay the next shell.
salute:

    mov word [cursor],0
    again clear_sky
clear_sky:
    mov bx,[cursor]
    mov bp,9
    mov dx,[points]
    mov ds,[bank]
.next:
    cmp bx,dx
    jae .start
    mov di,[cs:erase_list+bx]
    call mark_wet
    mov si,di
    call beam_move
    add bx,2
    dec bp
    jnz .next
    push cs
    pop ds
    mov [cursor],bx
    again clear_sky
.start:
    push cs
    pop ds
    mov word [points],0
    again layers
rocket dw 0
fuse dw 0
origin_xy dw 0
ink dw 0
streak dw 0
launch:
    mov si,[rocket]
    mov cx,16
.scan:
    mov ax,[v_local]
    sub ax,[si]
    jc .last
    cmp ax,27
    jb .active
    add si,6
    loop .scan
    mov [rocket],si
    again launch
.last:
    jmp done
.active:
    mov [fuse],ax
    mov bx,[si+2]
    mov [origin_xy],bx
    mov bx,[si+4]
    mov [ink],bx
    add si,6
    mov [rocket],si
    mov word [streak],0
    again shower
shower:
    mov ax,[fuse]
    mov dx,[streak]
    sub ax,dx
    jc flash_ready.next
    mov cx,48
    mul cx
    mov si,ax
    add si,burst
    mov dx,[streak]
    mov bx,6
    sub bx,dx
    mov ax,[fuse]
    cmp ax,15
    jb .lit
    sub bx,2
    cmp ax,20
    jb .lit
    sub bx,2
    jns .lit
    xor bx,bx
.lit:
    add bx,[ink]
    mov dx,[powder+bx]
    cmp word [streak],0
    jne .normal
    cmp word [shot],river_shot
    jne .normal
    ; Mirror the expanding shell into the water strip. The wave phase
    ; breaks the reflected streaks up and spreads them with each shell.
    mov ax,[origin_xy]
    mov bl,160
    div bl
    mov al,ah
    xor ah,ah
    add ax,80*160
    mov di,ax
    mov bx,[fuse]
    mov si,bx
    shl bx,1
    add bx,[phase]
    mov ax,[ink]
    add ax,2
    cmp si,14
    ja .muted
    add ax,2
.muted:
    mov si,ax
    mov ax,[powder+si]
    mov cx,6
.reflect:
    push di
    mov dl,[sine+bx]
    mov dh,0
    shr dl,1
    shr dl,1
    and dx,14
    add di,dx
    sub di,8
    push bx
    mov bx,[points]
    call dot
    test cl,1
    jz .thin
    add di,4
    call dot
.thin:
    mov [points],bx
    pop bx
.short:
    pop di
    add di,320
    add bx,19
    loop .reflect
    jmp flash_reload
.normal:
    jmp flash_ready
flash_reload:
    mov ax,[fuse]
    mov cx,48
    mul cx
    mov si,ax
    add si,burst
    mov bx,[ink]
    mov dx,[powder+bx+6]
flash_ready:
    mov bx,[points]
    mov bp,[origin_xy]
    mov cx,12
    cmp word [fuse],5
    jae .circle
    mov cx,1
.circle:
    lodsw
    add ax,bp
    mov di,ax
    mov [erase_list+bx],di
    add bx,2
    mov ax,dx
    call beam_word
    add si,2
    loop .circle
    mov [points],bx
.next:
    add word [streak],2
    cmp word [streak],6
    jae .done
    again shower
.done:
    again launch
