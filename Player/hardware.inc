; Copied hardware primitives from preserved dos_player; PIT-based OPL delays.
pit_read:
    pushf
    cli
    mov al,80h
    out 43h,al
    in al,42h
    mov ah,al
    in al,42h
    xchg al,ah
    popf
    ret

; Delay CX PIT clocks, below one counter wrap. Preserves all GPRs.
pit_delay:
    push ax
    push bx
    push dx
    call pit_read
    mov bx,ax
.wait:
    call pit_read
    mov dx,bx
    sub dx,ax
    cmp dx,cx
    jb .wait
    pop dx
    pop bx
    pop ax
    ret


opl_write:
    push ax
    push bx
    push cx
    push dx
    mov bx,ax
    mov dx,388h
    out dx,al
    mov cx,5
    call pit_delay
    inc dx
    mov al,bh
    out dx,al
    mov cx,28
    call pit_delay
    pop dx
    pop cx
    pop bx
    pop ax
    ret

detect_opl:
    push ax
    push bx
    push cx
    push dx
    mov ax,6004h
    call opl_write
    mov ax,8004h
    call opl_write
    mov dx,388h
    in al,dx
    and al,0e0h
    mov bl,al
    mov ax,0ff02h
    call opl_write
    mov ax,2104h
    call opl_write
    mov cx,120                ; >80us timer1 detection wait
    call pit_delay
    in al,dx
    and al,0e0h
    mov bh,al
    mov ax,6004h
    call opl_write
    mov ax,8004h
    call opl_write
    cmp bl,0
    jne .failed
    cmp bh,0c0h
    jne .failed
    clc
    jmp .return
.failed:
    stc
.return:
    pop dx
    pop cx
    pop bx
    pop ax
    ret

silence_opl:
    push ax
    push bx
    mov ax,0008h              ; CSM off before any other changes
    call opl_write
    mov ax,6004h              ; timers stopped/masked
    call opl_write
    mov ax,8004h              ; timer flags reset
    call opl_write
    mov ax,00bdh              ; rhythm/gates off
    call opl_write
    mov bx,0b0h
.keys:
    mov ax,bx
    call opl_write
    inc bx
    cmp bx,0b9h
    jb .keys
    mov bx,40h
.levels:
    mov al,bl
    mov ah,3fh                ; mute all operators, holes ignored by OPL2
    call opl_write
    add al,40h
    mov ah,0fh                ; fastest release for settling
    call opl_write
    inc bx
    cmp bx,56h
    jb .levels
    pop bx
    pop ax
    ret

hex_word:
    push ax
    push bx
    push cx
    push dx
    mov bx,ax
    mov cx,4
.digit:
    rol bx,1
    rol bx,1
    rol bx,1
    rol bx,1
    mov dl,bl
    and dl,15
    add dl,'0'
    cmp dl,'9'
    jbe .emit
    add dl,7
.emit:
    mov ah,2
    int 21h
    loop .digit
    pop dx
    pop cx
    pop bx
    pop ax
    ret

