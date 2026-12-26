; Key bit, carrier attenuation and recent FM pitch changes. The two
; red meters flash on actual DMA starts, the second on pre-mixed starts.
levels times 11 db 0
pitches times 9 db 0
meter_ops db 3,4,5,11,12,13,19,20,21
pcm_old dw 0,0
peaks times 11 db 0
holds times 11 db 0
meters:
meter_next:
    mov bx,[row]
    mov al,[levels+bx]
    sub al,2
    jnc .level
    xor al,al
.level:
    cmp bx,9
    jae .pcm
    mov dl,[opl+0b0h+bx]
    test dl,32
    jz .save
    mov dl,[opl+0a0h+bx]
    xor ch,ch
    mov cl,[meter_ops+bx]
    mov si,cx
    mov dh,[opl+40h+si]
    and dh,63
    shr dh,1
    shr dh,1
    mov cl,17
    sub cl,dh
    cmp dl,[pitches+bx]
    mov [pitches+bx],dl
    jne .attack
    shr cl,1
    inc cl
.attack:
    cmp al,cl
    jae .save
    mov al,cl
    jmp short .save
.pcm:
    mov dx,[sb_count]
    cmp bx,9
    je .first
    mov dx,[doubles]
.first:
    mov si,bx
    sub si,9
    shl si,1
    cmp dx,[pcm_old+si]
    je .save
    mov [pcm_old+si],dx
    mov al,18
.save:
