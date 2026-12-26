; Restore packed photos into retired banks between musical events.
; Each call consumes at most ten tokens. Copies can overlap and are
; bounded by 260 cells. A bad token stops the job before any overrun.
%define LOAD_ENTRY 10
%ifdef NEW_CGA
%define SLICE_TOKENS 6
%define SLICES 76
%else
%define SLICE_TOKENS 6
%define SLICES 76
%endif
unfold_job dw 0
u_base dw 0
u_src dw 0
u_dst dw 0
u_read dw 0
u_end dw 0
u_write dw 0
u_steps dw 0
u_failed dw 0
unfold:
    mov bx,[unfold_job]
    cmp bx,9*LOAD_ENTRY
    jae .out
    mov ax,[shot]
    cmp ax,[load_list+bx]
    jb .out
    cmp word [u_read],0
    jne .more
    mov si,[load_list+bx+2]
    mov ax,cs
    or si,si
    js .local
    mov ax,[slots+si]
.local:
    mov [u_src],ax
    mov si,[load_list+bx+4]
    cmp bx,2*LOAD_ENTRY
    jne .destination
    mov si,2              ; Carillon short plate and pipe restore source
.destination:
    mov ax,[slots+si]
    mov [u_dst],ax
    mov ax,[load_list+bx+6]
    mov [u_base],ax
    mov dx,[load_list+bx+8]
    add dx,ax
    mov [u_end],dx
    add ax,382
    mov [u_read],ax
    mov word [u_write],0
.more:
    mov word [u_steps],SLICES
    again expand_slice
.out:
    jmp done
expand_slice:
    mov di,[u_write]
    mov si,[u_read]
    mov bp,[u_base]
    mov dx,[u_end]
    mov es,[u_dst]
    mov ds,[u_src]
    mov cx,SLICE_TOKENS
.next:
    cmp di,16000
    je .finish
    cmp si,dx
    jae .bad
    lodsb
    mov bl,al
    xor bh,bh
    cmp al,142
    jae .other
    shl bx,1
    add bx,bp
    mov ax,[bx]
    stosw
    loop .next
.suspend:
    push cs
    pop ds
    mov [u_write],di
    mov [u_read],si
    dec word [u_steps]
    jz .out
    again expand_slice
.finish:
    cmp si,dx
    jne .bad
    push cs
    pop ds
    mov word [u_read],0
    add word [unfold_job],LOAD_ENTRY
.out:
    jmp done
.bad:
    push cs
    pop ds
    mov word [u_failed],1
    mov word [unfold_job],-1
    jmp done
.other:
    cmp si,dx
    jae .bad
    cmp al,240
    jae .match
    lodsb
    add bx,bp
    mov ah,[bx+142]
    xchg al,ah
    stosw
    dec cx
    jnz .next
    jmp .suspend
.match:
    push cx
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
    jc .pop_bad
    cmp cl,5
    jne .bounds
    cmp si,dx
    jae .pop_bad
    lodsb
    xor ah,ah
    add cx,ax
.bounds:
    mov ax,cx
    shl ax,1
    add ax,di
    cmp ax,16000
    ja .pop_bad
    cmp cx,14
    jb .short
    pop ax
    mov ax,1
    push ax
.short:
    push si
    push ds
    push es
    pop ds
    mov si,bx
    rep movsw
    pop ds
    pop si
    pop cx
    ; Long overlapping runs consume the rest of this slice.
    dec cx
    jz .pause
    jmp .next
.pause:
    jmp .suspend
.pop_bad:
    pop cx
    jmp .bad
