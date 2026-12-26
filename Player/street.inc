windows:
    mov word [pane_pointer],pane0
    mov word [pane_index],0
    again beam_window
pane_pointer dw 0
pane_index dw 0
beam_window:
    mov si,[pane_pointer]
    mov bx,[pane_index]
    mov bp,2
.loop:
    lodsw
    mov di,ax
    mov al,[v_tick]
    sub al,[panes+bx]
    jc .off
    cmp al,9
    jb .lit
    cmp word [v_tick],108
    jb .off
.lit:
    mov al,1
    jmp short .test
.off:
    xor al,al
.test:
    cmp al,[last_window+bx]
    je .next
    cmp bx,4
    jne .other
    mov byte [last_window+5],255
.other:
    mov [last_window+bx],al
    push si
    or al,al
    jz .copy
    add si,6
.copy:
    mov cx,3
    call beam_copy
    pop si
.next:
    add si,12
    inc bx
    cmp bx,8
    jae .end
    dec bp
    jnz .loop
    mov [pane_pointer],si
    mov [pane_index],bx
    again beam_window
.end:
    jmp done

bridge:
    inc word [v_scroll_count]
    mov ax,[v_local]
    mov cl,21
    div cl
    mov al,ah
    xor ah,ah
    mov cx,19
    mul cx
    add ax,waves
    mov [stream],ax
    inc word [phase]
    cmp word [phase],21
    jb .go
    mov word [phase],0
.go:
    ; Jump directly to the first of the interleaved rows.
    mov ax,[phase]
    neg ax
    and ax,7
    mov [wave_index],ax
    add [stream],ax
    mov dl,160
    mul dl
    add ax,79*160+18
    mov [row],ax
    again river
wave_index dw 0
river:
    mov di,[row]
    mov bx,[stream]
    mov si,[wave_index]
    ; Interleave the moving rows over eight passes.
    ; Falling flakes and rising smoke may cover any of these cells.
    ; Repaint any row with an overlay, even if its shift did not move.
    cmp byte [wet+si],0
    jne .check
    mov al,[bx]
    cmp al,[last_wave+si]
    je .no
.check:
    long_blank
    mov al,[bx]
    mov [last_wave+si],al
    mov byte [wet+si],0
    cbw
    mov si,di
    add si,ax
    mov cx,62
    mov ds,[slots+12]
    rep movsw
    push cs
    pop ds
    sub di,124
.no:
    add word [wave_index],8
    add bx,8
    add di,8*160
    cmp di,98*160
    jae .end
    mov [row],di
    mov [stream],bx
    again river
.end:
    jmp salute
wet times 19 db 0
; Record flake overlap so the next river pass matches an unconditional
; restore, including the subsequent erase-list pass.
mark_wet:
    cmp word [cs:shot],22
    jne .out
    cmp di,79*160+18
    jb .out
    cmp di,98*160
    jae .out
    push ax
    push dx
    push bx
    mov ax,di
    sub ax,79*160
    mov dl,160
    div dl
    xor ah,ah
    mov bx,ax
    mov byte [cs:wet+bx],1
    pop bx
    pop dx
    pop ax
.out:
    ret

card:
    jmp overlay
tree:
    cmp word [lit_row],85
    jae .normal
    jmp illuminate
.normal:
    ; Add lamps to the branches on actual melody accents.
    cmp byte [lead],9
    jae .light
    cmp byte [beat],8
    jb .scroll
.light:
    mov si,[v_local]
    and si,63
    shl si,1
    mov cx,9
.loop:
    mov di,[bulbs+si]
    mov ax,0ce4dh
    test si,2
    jz .red
    mov ax,0a648h
.red:
    test si,12
    jnz .paint
    mov ax,0feb1h
.paint:
    call beam_word
    add si,14
    and si,126
    loop .loop
.scroll:
    mov word [row],0
    again scroll
scroll:
    mov si,[v_local]
    mov ax,si
    shr ax,1
    shr ax,1
    shl si,1
    add si,ax
    sub si,174
    add si,[row]
    mov di,[row]
    shl di,1
    add di,93*160
    mov bp,2
.run:
    xor dl,dl
    cmp si,credit_end-credit
    jae .blank
    mov dl,[credit+si]
.blank:
    mov bx,[row]
    mov dh,[credit_last+bx]
    mov [credit_last+bx],dl
    xor dh,dl
    cmp word [first_view],0
    je .ready
    mov dh,63
.ready:
    mov cx,6
    push di
.y:
    mov ax,20h
    shr dl,1
    jnc .pixel
    mov ax,0bf48h
.pixel:
    shr dh,1
    jnc .skip
    call beam_word
.skip:
    add di,160
    loop .y
    pop di
    add di,2
    inc si
    inc word [row]
    cmp word [row],80
    je .end
    dec bp
    jnz .run
    again scroll
.end:
    mov word [first_view],0
    jmp done

credit_last times 80 db 0ffh
