; One independent CGA picture. Call before PIT / audio startup.
; DS:0 block, CX packed size, ES:0 output. Caller supplies nonoverlapping
; areas. DS, ES, BX, BP preserved. AX CX DX SI DI clobbered. DF clears.
; CF clear only for exact input consumption and 16000 output bytes.
frost_photo_decode:
    push bx
    cld
    xor si,si
    xor di,di
    cmp cx,16000
    ja .bad
    jb .compressed
    mov cx,8000
    rep movsw
    pop bx
    ret                         ; CF clear from equality
.compressed:
    mov dx,cx
    mov si,382                  ; 142 cell words + 98 character bytes
.next:
    cmp di,16000
    je .done
    cmp si,dx
    jae .bad
    lodsb
    mov bl,al
    xor bh,bh
    cmp al,142
    jae .other
    shl bx,1
    mov ax,[bx]
    stosw
    jmp short .next
.done:
    cmp si,dx
    jne .bad
    pop bx
    ret
.bad:
    stc
    pop bx
    ret
.other:
    cmp si,dx
    jae .bad
    cmp al,240
    jae .copy
    lodsb
    mov ah,[bx+142]             ; token 142 selects offset 284
    xchg al,ah
    stosw
    jmp short .next
.copy:
    mov ah,al
    lodsb
    mov cl,ah
    xor ch,ch
    and cl,12
    shr cl,1
    shr cl,1
    add cl,2
    and ah,3
    inc ax
    shl ax,1
    mov bx,di
    sub bx,ax
    jc .bad
    cmp cl,5
    jne .bounds
    cmp si,dx
    jae .bad
    lodsb
    xor ah,ah
    add cx,ax
.bounds:
    mov ax,cx
    shl ax,1
    add ax,di
    cmp ax,16000
    ja .bad
    push si
    push ds
    push es
    pop ds                      ; no segment override on 8088 REP
    mov si,bx
    rep movsw
    pop ds
    pop si
    jmp short .next
