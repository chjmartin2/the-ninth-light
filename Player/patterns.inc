; 200 independent scanlines. The rescue renderer walks every second
; source row, using a palette measured on both glyph lines.
bell_paths equ bell_cut+800
bell_ramps equ bell_paths+174*4
bell_last equ erase_list
bell_next equ erase_list+200
bell_step dw 1
bell_ink dw bell_ramps
metal:
    inc word [v_roll_count]
    push es
    push cs
    pop es
    xor ax,ax
    mov di,bell_next
    mov cx,100
    cmp word [first_view],0
    je .clear
    mov word [first_view],0
    mov di,bell_last
    mov cx,200
    cmp word [bell_rescue],0
    je .clear
    mov word [bell_step],2
    mov word [bell_ink],bell_ramps+176
.clear:
    rep stosw
    pop es
    mov si,[v_local]
    shl si,1
    shl si,1
    add si,bell_paths
    mov word [stream],si
    mov word [phase],1
    again bell_layout
bell_layout:
    mov si,[stream]
    xor ax,ax
    lodsb
    mov [stream],si
    mov bx,ax
    mov ax,[phase]
    mov cx,22
.height:
    mov [bell_next+bx],al
    inc bx
    inc ax
    loop .height
    mov [phase],ax
    cmp al,89
    jb .more
    mov word [stream],0
    again bell_draw
.more:
    again bell_layout

; Bound each slice to four changed lines or sixteen unchanged lines.
; Source is always RAM. The renderer never reads CGA memory.
bell_draw:
    mov bx,[row]
    mov di,[stream]
    mov bp,16
.next:
    mov al,[bell_next+bx]
    cmp al,[bell_last+bx]
    je .advance
    mov [bell_last+bx],al
    xor ah,ah
    mov si,ax
    shl si,1
    add si,[bell_ink]
    xor dx,dx
    or ax,ax
    jz .restore
    mov dx,[si-2]
.restore:
    mov si,bx
    shl si,1
    shl si,1
    push di
    mov ax,[bell_cut+si]
    call bell_span
    pop di
    push di
    mov ax,[bell_cut+si+2]
    call bell_span
    pop di
    sub bp,3
.advance:
    add di,80
    add bx,[bell_step]
    cmp bx,200
    jae .end
    dec bp
    jg .next
    mov [row],bx
    mov [stream],di
    again bell_draw
.end:
    jmp unfold
bell_span:
    mov cl,ah
    xor ch,ch
    xor ah,ah
    add di,ax
    or dx,dx
    jz .photo
    mov ax,dx
    rep stosw
    ret
.photo:
    push si
    mov si,di
    mov ds,[bank]
    rep movsw
    push cs
    pop ds
    pop si
    ret

; Pre-expand both radial animations into retired photo storage. Every
; source cell has a horizontal and vertical mirror and covers two rows.
; Each motion step takes just 1000 word loads, with no palette lookup.
prepared dw 0
quota dw 0
cache dw 0
snow_prep:
    cmp word [prepared],32000
    jb .start
    jmp unfold
.start:
    mov word [quota],7
    again precompute
precompute:
    mov di,[prepared]
    mov es,[slots+8]
    cmp di,16000
    jb .page
    sub di,16000
    mov es,[slots+6]
.page:
    mov si,[prepared]
    shr si,1
    shr si,1
    add si,crystal0
    mov cl,4
    mov ch,20
    xor bx,bx
.expand:
    lodsb
    mov dl,al
    and al,15
    mov bl,al
    shl bx,1
    mov ax,[ice+bx]
    stosw
    mov bl,dl
    shr bl,cl
    shl bx,1
    mov ax,[ice+bx]
    stosw
    dec ch
    jz .save
    cmp di,16000
    jb .expand
.save:
    cmp word [prepared],16000
    jb .low
    add di,16000
.low:
    mov [prepared],di
    cmp di,32000
    je .done
    dec word [quota]
    jz .done
    again precompute
.done:
    jmp unfold

jewel:
    inc word [w_count]
    mov bx,[v_local]
    cmp word [shot],10
    je .flower
    mov al,[snow_at+bx]
    xor ah,ah
    mov bx,[slots+8]
    cmp al,8
    jb .at
    mov bx,[slots+6]
.at:
    mov [cache],bx
    and ax,7
    mov cx,2000
    mul cx
    mov [stream],ax
    mov bx,[v_local]
    mov al,[snow_at+bx]
    xor ah,ah
    jmp short .go
.flower:
    mov bl,[rose_at+bx]
    xor bh,bh
    shl bx,1
    mov [angle],bx
    mov word [stream],polar
    mov ax,bx
.go:
    cmp ax,[last_phase]
    jne .update
    mov word [row],8000
    mov ax,1000
    cmp word [shot],10
    je .skip
    shl ax,1
.skip:
    add [stream],ax
    jmp done
; 640 x 200, direct CGA banks. Keep the original timings, polar map
; and 16 hand-shaped crystal phases. Bits 7..4 repeat in the low nibble
; to give a stable chroma phase at every byte boundary.
.update:
    mov [last_phase],ax
    mov word [row],0
    again prism
prism:
    mov si,[stream]
    cmp word [shot],10
    je .flower
    mov ds,[cache]
    jmp rose_flush.print
.flower:
    mov dx,[angle]
    xor bx,bx
    mov ds,[slots+16]
    push cs
    pop es
    mov di,rose_line
    mov cx,40
.color:
    lodsb
    add al,dl
    mov bl,al
    mov ax,[cs:rose+bx]
    stosw
    loop .color
    push cs
    pop ds
    mov [stream],si
    mov si,rose_line
    again rose_flush
rose_flush:
    mov si,rose_line
.print:
    mov bx,[cs:row]
    mov bp,99*80
    sub bp,bx
    add bx,40
    add bp,40
    xor di,di
    mov cx,20
.run:
    lodsb
    inc si
    mov ah,[si]
    add si,2
    mov [es:bx+di],ax
    mov [es:bx+di+80],ax
    mov [es:bx+di+8192],ax
    mov [es:bx+di+8272],ax
    mov [es:bp+di],ax
    mov [es:bp+di-80],ax
    mov [es:bp+di+8192],ax
    mov [es:bp+di+8112],ax
    neg di
    xchg al,ah
    mov [es:bx+di-2],ax
    mov [es:bx+di+78],ax
    mov [es:bx+di+8190],ax
    mov [es:bx+di+8270],ax
    mov [es:bp+di-2],ax
    mov [es:bp+di-82],ax
    mov [es:bp+di+8190],ax
    mov [es:bp+di+8110],ax
    neg di
    add di,2
    loop .run
    push cs
    pop ds
    cmp word [shot],10
    je .step
    mov [stream],si
.step:
    add word [row],160
    cmp word [row],4000
    je .done
    again prism
.done:
    jmp done
rose_line times 40 dw 0
