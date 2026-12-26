; Build the keyboard once. Repaint occupied lanes in place to avoid
; blanking held notes. Index every voice from the absolute musical tick.
ivory:
    cmp word [first_view],0
    je iv_start
    mov word [first_view],0
    ; The packed piano source has retired. Its bank now holds all note lanes.
    mov word [stream],voice0
    mov word [row],0
iv_decode:
    mov si,[stream]
    mov di,[row]
    mov es,[slots+6]
    xor cx,cx
    mov bp,16
.run:
    lodsb
    or al,al
    jz .next
    mov cl,al
    lodsb
    rep stosb
    dec bp
    jnz .run
    jmp short .pause
.next:
    cmp si,iv_lanes
    je .ready
.pause:
    mov [stream],si
    mov [row],di
    again iv_decode
.ready:
    mov di,7000
    xor ax,ax
    mov cx,41
    rep stosb
    mov word [row],82*80
    again keys
iv_start:
    mov word [stream],iv_lanes
    mov ax,[iv_prior]
    cmp ax,-1
    je .first
    sub ax,[v_local]
.first:
    mov [iv_delta],ax
    again iv_voice
iv_delta dw 0
iv_left dw 0
iv_voice:
    mov si,[stream]
    lodsw
    cmp ax,-1
    jne .begin
    mov ax,[v_local]
    mov [iv_prior],ax
    jmp unfold
.begin:
    mov [frame],ax
    lodsw
    add ax,[v_local]
    mov [cursor],ax
    lodsw
    mov di,ax
    lodsw
    mov [stream],si
    mov word [iv_left],41
    mov si,[cursor]
    mov bp,[iv_delta]
    mov es,[slots+6]
    xor bx,bx
    mov bl,[es:si]
    xor dx,dx
    cmp word [iv_prior],-1
    je .check
    mov dl,[es:bp+si]
.check:
    cmp bl,dl
    je .go
    mov dx,0b800h
    mov es,dx
    or bl,bl
    jz .key
    mov ax,[iv_paint+bx]
.key:
    mov cx,5
.cap:
    mov [es:di],ax
    add di,80
    loop .cap
.go:
    again iv_notes
; Same comparison for held bars, whole spans at once. Slot 3 has room
; past 35 * 195 bytes for one zero lane (for the first view).
iv_notes:
    mov si,[cursor]
    mov di,si
    add di,[iv_delta]
    cmp word [iv_prior],-1
    jne .compare
    mov di,7000+41
    sub di,[iv_left]
.compare:
    mov cx,[iv_left]
    mov bp,5
    mov ds,[slots+6]
    push ds
    pop es
.scan:
    mov bx,si
    repe cmpsb
    je .out
    sub bx,si
    inc bx
    mov ax,160
    imul bx
    ; The signed product clobbers DX, so keep the row in CS.
    add ax,[cs:frame]
    mov bx,ax
    sub ax,160
    mov [cs:frame],ax
    push di
    mov di,bx
    xor bx,bx
    mov bl,[si-1]
    or bl,bl
    jz .restore
    mov ax,[cs:iv_paint+bx]
    call roll_ink
    jmp short .resume
.restore:
    push ds
    mov ds,[cs:slots]
    call roll_clear
    pop ds
.resume:
    pop di
    jcxz .out
    dec bp
    jnz .scan
    push cs
    pop ds
    mov [cursor],si
    mov [iv_left],cx
    again iv_notes
.out:
    push cs
    pop ds
    again iv_voice

roll_ink:
    push es
    push dx
    mov dx,0b800h
    mov es,dx
    mov [es:di],ax
    mov [es:di+80],ax
    pop dx
    pop es
    ret
roll_clear:
    push es
    push si
    mov ax,0b800h
    mov es,ax
    mov si,di
    movsw
    add si,78
    add di,78
    movsw
    pop si
    pop es
    ret
