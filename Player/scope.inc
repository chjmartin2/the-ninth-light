; Fill from the old top upward. On release erase from the old top down.
; Never leave a detached block while the mixer owns the CPU.
    mov [height],al
    mov ax,6
    mul bl
    and ax,0fffeh
    add ax,94*80+6
    cmp bx,9
    jb .left
    add ax,4
.left:
    mov [foot],ax
    mov al,[peaks+bx]
    mov [old_peak],al
.peak:
    mov al,[height]
    cmp al,[peaks+bx]
    jb .hold
    mov [peaks+bx],al
    mov byte [holds+bx],8
    jmp short .body
.hold:
    dec byte [holds+bx]
    jnz .body
    dec byte [peaks+bx]
    mov byte [holds+bx],2
.body:
    mov al,[peaks+bx]
    cmp al,[old_peak]
    je .keep
    ; Restore last peak line from the actual window, never from black.
    mov al,[old_peak]
    or al,al
    jz .keep
    xor ah,ah
    mov cx,320
    mul cx
    mov di,[foot]
    sub di,ax
    sub di,160
    mov si,di
    mov ds,[bank]
    movsw
    movsw
    push cs
    pop ds
.keep:
    mov al,[height]
    mov dl,[levels+bx]
    mov [levels+bx],al
    cmp dl,al
    jne .update
    jmp meter_done
.update:
    mov di,[foot]
    xor ax,ax
    mov al,dl
    push dx
    mov cx,320
    mul cx
    sub di,ax
    pop dx
    mov al,[height]
    sub al,dl
    jnc .grow
    neg al
    mov word [ink_bar],20h
    ; The CRT scans downwards. Pace a falling edge just behind the
    ; display scan, so it can never erase a row ahead of an old top.
    add di,80
    mov [cursor],di
    mov cl,4
    mul cl
    mov [remain_bar],ax
    again meter_fall
.grow:
    mov word [step_bar],-84
    mov si,bx
    shl si,1
    mov dx,[palette_bar+si]
    mov [ink_bar],dx
.paint:
    mov cl,4
    mul cl
    mov [remain_bar],ax
    mov [cursor],di
    again meter_draw
step_bar dw 0
ink_bar dw 0
remain_bar dw 0
height db 0
foot: dw 0
palette_bar dw 9 dup (0a020h),2 dup (02020h)
meter_fall:
    mov bp,18
    mov di,[cursor]
    mov dx,[remain_bar]
    mov ds,[bank]
.line:
    mov si,di
    movsw
    movsw
    dec dx
    jz .out
    add di,76
    dec bp
    jnz .line
    push cs
    pop ds
    mov [cursor],di
    mov [remain_bar],dx
    again meter_fall
.out:
    push cs
    pop ds
    jmp meter_done
meter_draw:
    mov di,[cursor]
    mov bp,24
    mov ax,[ink_bar]
    mov bx,[step_bar]
    mov dx,[remain_bar]
.loop:
    stosw
    stosw
    add di,bx
    dec dx
    jz meter_done
    dec bp
    jnz .loop
    mov [cursor],di
    mov [remain_bar],dx
    again meter_draw
meter_done:
    mov bx,[row]
    mov al,[peaks+bx]
    cmp al,[old_peak]
    je .advance
    or al,al
    jz .advance
    xor ah,ah
    mov cx,320
    mul cx
    mov di,[foot]
    sub di,ax
    sub di,160
    mov ax,0f020h
    stosw
    stosw
.advance:
    inc word [row]
    cmp word [row],11
    jae .end
    again meter_next
.end:
    jmp done

old_peak db 0
