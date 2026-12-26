; Hanging glass bauble, spring suspension, rows sampled around the pivot.
glass:
    mov bx,ax
    and bx,127
    shl bx,1
    shl bx,1
    shl bx,1
    xor bh,bh
    mov al,[sine+bx]
    cbw
    mov cl,2
    sar ax,cl
    shl ax,1
    add ax,36


    mov [center],ax
    mov dx,36
    sub dx,ax
    mov [glass_shift],dx
    again glass_pan
glass_pan:
    long_blank
.pan:
    mov ax,[glass_shift]
    sar ax,1
    and ax,03fffh
    mov dx,3d4h
    mov al,12
    out dx,ax
    mov ah,[glass_shift]
    shr ah,1
    test byte [glass_shift+1],80h
    jz .low
    or ah,80h
.low:
    mov al,13
    out dx,ax
    again glass_erase
glass_erase:
    mov bx,[glass_count]
    mov cx,8
    mov ds,[slots+4]
.next:
    or bx,bx
    jz .clean
    sub bx,2
    mov di,[cs:last_glints+bx]
    xor ax,ax
    cmp di,16000
    jae .put
    mov ax,[di]
.put:
    call beam_word
    loop .next
    push cs
    pop ds
    mov [glass_count],bx
    again glass_erase
.clean:
    push cs
    pop ds
    mov word [glass_count],0
    mov word [glass_edge],0
    again glass_string
glass_mark:
    push di
    add di,[glass_shift]
    and di,3ffeh
    push bx
    mov bx,[glass_count]
    mov [last_glints+bx],di
    add word [glass_count],2
    pop bx
    call beam_word
    pop di
    ret
glass_string:
    mov si,[glass_edge]
    mov cx,5
.loop:
    mov ax,si
    mov bx,[center]
    sub bx,36
    imul bl
    sar ax,1
    sar ax,1
    sar ax,1
    sar ax,1
    and al,0feh
    mov di,ax
    mov ax,160
    mul si
    add di,ax
    add di,78
    mov ax,0e020h
    call glass_mark
    inc si
    loop .loop
    mov [glass_edge],si
    cmp si,15
    je .ready
    again glass_string
.ready:
    again glass_facet
glass_facet:
    mov bx,[v_local]
    shl bx,1
    shl bx,1
    xor bh,bh
    mov al,[sine+bx]
    cbw
    sar ax,1
    and al,0feh
    mov di,[center]
    add di,ax
    add di,35*160+36
    mov ax,0fa3ah
    mov si,shine_tips
    cmp byte [lead],7
    jae .loop
    add si,8
.loop:
    push di
    add di,[si]
    call glass_mark
    pop di
    add si,2
    cmp si,shine_stop
    jb .loop
    mov ax,0f020h
    call glass_mark
    mov word [row],0
    again stars
shine_tips dw -320,320,-4,4,-2,2,-160,160
shine_stop:


stars:
    mov si,[row]
    mov cx,6
.loop:
    mov bx,si
    mov al,[sine+bx]
    mov dl,[v_local]
    add dl,[speeds+bx]
    and dl,63
    ; Radius <25 never clears the central ornament mask.
    cmp dl,25
    jb .skip
    imul dl
    push cx
    mov cl,4
    sar ax,cl
    and al,0feh
    mov di,ax
    add bl,64
    mov al,[sine+bx]
    imul dl
    inc cx
    sar ax,cl
    pop cx
    add ax,50
    cmp ax,100
    jae .skip
    mov bl,160
    mul bl
    cmp di,-50
    jle .put
    cmp di,50
    jge .put
    cmp ax,15*160
    jb .put
    cmp ax,89*160
    jb .skip
.put:
    cmp di,-78
    jl .skip
    cmp di,78
    jg .skip
    add di,80
    add di,ax
.white:
    mov ax,0f020h
    call glass_mark
.skip:
    add si,13
    and si,255
    loop .loop
    mov [row],si
    inc word [scratch]
    cmp word [scratch],20
    jb .go
    mov word [scratch],0
    jmp snow_prep
.go:
    again stars
keys:
    mov bx,[row]
    sub bx,82*80
    mov ax,bx
    xor dx,dx
    mov cx,80
    div cx
    shl ax,1
    mov bx,ax
    mov si,[ivory_photo+bx]
    mov di,[row]
    mov cx,40
    rep movsw
    mov [row],di
    cmp di,8000
    je .done
    again keys
.done:
    mov word [row],0
    again iv_start
