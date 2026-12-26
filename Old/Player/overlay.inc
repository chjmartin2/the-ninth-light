; Eleven scored traces. Render 11 samples per lane, alternating groups,
; using a two-scanline character. Blit changed points and restore the actual
; paired background from conventional memory. No live reads from B800.
overlay:
    inc word [v_roll_count]
    mov word [cursor],0
    mov bx,[shot]
    cmp bx,4
    je .ordinary
    cmp bx,16
    ja .ordinary
    mov ax,[v_local]
    mov cx,9
    mul cx
    add ax,scope_id
    add ax,[scope_offsets+bx]
    mov [stream],ax
    mov word [points],0
    cmp word [first_view],0
    jne .all
    xor word [scope_slot],2
    mov ax,[scope_slot]
    mov [row],ax
    mov cl,11
    mul cl
    mov [points],ax
.all:
    again untrace
.ordinary:
    again clear_sky
scope_slot dw 0
saved_trace times 11 dw 0
trace_si dw 0
trace_di dw 0
trace_left dw 0
trace_ink dw 0
text_lane dw 13*80+2,13*80+28,13*80+54,37*80+2,37*80+28,37*80+54
          dw 61*80+2,61*80+28,61*80+54,85*80+16,85*80+42
untrace:
    mov bx,[row]
    mov di,[text_lane+bx]
    mov si,[stream]
    mov cx,[scope_bits+bx]
    xor ax,ax
    mov al,cl
    add si,ax
    mov cl,ch
    lodsw
    shr ax,cl
    and al,63
    mov ah,22
    mul ah
    add ax,shape
    cmp word [first_view],0
    jne .update
    cmp ax,[saved_trace+bx]
    jne .update
    mov bx,[points]
    add bx,22
    jmp ensemble.line
.update:
    mov [saved_trace+bx],ax
    mov [trace_si],ax
    mov [trace_di],di
    mov dx,0a020h
    cmp bx,18
    jb .ink
    mov dx,02020h
.ink:
    mov [trace_ink],dx
    mov word [trace_left],11
ensemble:
    mov bx,[points]
    mov si,[trace_si]
    mov cx,6
    mov dx,[trace_ink]
    mov ds,[bank]
.loop:
    cs lodsw
    add al,ah
    sar al,1
    cbw
    shl ax,1
    mov bp,ax
    mov ax,[cs:wide_y+14+bp]
    mov dx,[cs:trace_ink]
    mov di,[cs:trace_di]
    add di,ax
    mov bp,[cs:erase_list+bx]
    mov [cs:erase_list+bx],di
    cmp word [cs:first_view],0
    jne .draw
    cmp bp,di
    je .next
    mov ax,[ds:bp]
    mov [es:bp],ax
.draw:
    mov [es:di],dx
.next:
    add word [cs:trace_di],2
    add bx,2
    dec word [cs:trace_left]
    jz .row
    loop .loop
    push cs
    pop ds
    mov [points],bx
    mov [trace_si],si
    again ensemble
.row:
    push cs
    pop ds
.line:
    mov [points],bx
    cmp word [first_view],0
    jne .first
    add word [row],2
    add word [points],22
.first:
    add word [row],2
    cmp word [row],22
    jae .end
    again untrace
.end:
    mov word [first_view],0
    jmp unfold

layers:
    mov bx,[shot]
    cmp bx,river_shot
    je .rockets
    mov word [row],0
    again snowfall
.rockets:
    mov word [rocket],pyro
    again launch
; AX = ink, DI = address, BX = byte count in the restore list.
dot:
    cmp di,16000
    jae .out
    mov [erase_list+bx],di
    add bx,2
    call beam_word
.out:
    ret


; Three trajectories, with independent depth, flutter and velocity.
snowfall:
    mov bx,[points]
    mov si,[row]
    mov cx,4
.loop:
    mov ax,si
    mov dl,43
    mul dl
    mov bp,ax
    mov ax,[v_local]
    cmp si,28
    jb .far

    cmp si,48
    jb .mid

    shl ax,1
    jmp short .mid
.far:
    shr ax,1
.mid:
    add ax,bp
    mov dl,100
    div dl
    mov al,ah
    mov dl,160
    mul dl
    mov di,ax
    mov ax,bp
    add ax,[v_local]
    and ax,0ffh
    mov bp,ax
    mov al,[sine+bp]
    cbw
    sar ax,1
    sar ax,1
    sar ax,1
    add ax,si
    mov bp,si
    shl bp,1
    shl bp,1
    shl bp,1
    shl bp,1
    add ax,bp
    add ax,80
    mov dh,80
    div dh
    mov al,ah
    xor ah,ah
    add di,ax
    add di,ax
    mov ax,08020h
    cmp si,28
    jb .draw
    mov ax,07020h
    cmp si,48
    jb .draw
    mov ax,0f020h
.draw:
    cmp word [shot],4
    jne .ok
    cmp di,4800
    jb .ok
    ; Keep falling flakes outdoors, away from the candle and profile.
    mov bp,di
    push ax
    mov ax,di
    mov dl,160
    div dl
    cmp ah,70
    pop ax
    ja .skip
.ok:
    call mark_wet
    call dot
.skip:
    inc si
    dec cx
    jz .save
    jmp .loop
.save:
    mov [points],bx
    mov [row],si
    cmp si,60
    jae .end
    again snowfall
.end:
    cmp word [shot],4
    jne .other
    mov word [center],15*160+42
    mov word [row],0
    again bethlehem
.other:
    cmp word [shot],22
    jne .done
    jmp snow_prep
.done:
    jmp done

bethlehem:
    mov bx,[points]
    mov di,[center]
    mov si,[row]
    mov dx,[cs:ray+si]
    mov cx,4
    test si,2
    jnz .diag
    add cx,4
    cmp si,8
    jne .diag
    add cx,4
.diag:
    cmp word [shot],4
    jne .star
    cmp byte [lead],8
    jb .star
    add cx,2
.star:
    mov ax,0f020h
.next:
    cmp cx,4
    ja .ok
    mov ax,0feb0h
.ok:
    ; Keep a fixed bright core in place while only the tips scintillate.
    cmp word [shot],4
    jne .tip
    cmp byte [lead],8
    jb .keep
    cmp cx,2
    ja .keep
.tip:
    call dot
    jmp short .move
.keep:
    call beam_word
.move:
    add di,dx
    loop .next
    mov [points],bx
    add word [row],2
    cmp word [row],16
    je .end
    again bethlehem
.end:
    cmp word [shot],4
    je .beam
    jmp done
.beam:
    jmp unfold
ray dw -160,-158,2,162,160,158,-2,-162


wide_y dw -560,-480,-400,-320,-240,-160,-80,0,80,160,240,320,400,480,560
