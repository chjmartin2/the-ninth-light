; Four independently sampled, expanding loops around a black center.
; Store only the normalized shape at birth, then scale both axes in fixed point.
tunnel:
    cmp word [first_view],0
    je .start
    mov word [first_view],0
    again ring_init
.start:
    jmp rings
ring_init:
    push cs
    pop es
    mov di,erase_list
    mov ax,-1
    mov cx,320
    rep stosw
rings:
    mov word [points],0
    mov word [row],0
    again ring
ring_ink dw 09999h,0ddddh,04444h,0ffffh
radius db 4,6,8,10,12,14,16,18,20,22,24,26,28,30,33,36,39,42,46,51
ring:
    ; Rotate the identity only when a ring leaves the screen. Motion is
    ; locked to the 124 BPM kick so every fourth arrival is a downbeat.
    mov bx,[v_local]
    mov al,[ring_age+bx]
    xor ah,ah
    mov bx,[row]
    add ax,bx
    shl bx,1
    shl bx,1
    add ax,bx
    mov cx,20
    xor dx,dx
    div cx
    mov [phase],dx
    add ax,[row]
    and ax,3
    mov bx,ax
    shl bx,1
    mov ax,[ring_ink+bx]
    mov [ink],ax
    mov ax,bx
    mov cx,80
    mul cx
    add ax,loop0
    mov [stream],ax
    mov bx,[phase]
    mov al,[radius+bx]
    mov [zoom],al
    mov word [frame],10
    again ripple
zoom db 0
ripple:
    mov bx,[points]
    mov si,[stream]
    mov cx,8
    mov dl,[zoom]
.loop:
    ; Replace one point at a time. Other rings survive the scanout.
    mov di,[erase_list+bx]
    cmp di,8000
    jae .clear
    xor ax,ax
    mov [es:di],ax
    mov [es:di+8192],ax
.clear:
    mov word [erase_list+bx],-1
    lodsb
    imul dl
    sar ax,1
    sar ax,1
    sar ax,1
    sar ax,1
    sar ax,1
    sar ax,1
    mov di,ax
    lodsb
    imul dl
    sar ax,1
    sar ax,1
    sar ax,1
    sar ax,1
    sar ax,1
    sar ax,1
    add ax,50
    cmp ax,100
    jae .next
    cmp di,38
    jg .next
    cmp di,-40
    jl .next
    mov dh,80
    mul dh
    add di,ax
    add di,40
    mov ax,[ink]
    mov [erase_list+bx],di
    mov [es:di],ax
    mov [es:di+8192],ax
.next:
    add bx,2
    loop .loop
    mov [stream],si
    mov [points],bx
    dec word [frame]
    jz .done
    again ripple
.done:
    inc word [row]
    cmp word [row],4
    je .end
    again ring
.end:
    jmp done
