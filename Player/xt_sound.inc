; Vendex / XT test edition. Use the configured resources. Never probe IRQs.
; Sound Blaster manual, ch. 1 (BLASTER), ch. 6 (single-cycle 14h).
; DMA1 only. XT channel zero refreshes RAM, 2 and 3 can belong to disks.
section .text
xt_env db 'BLASTER='
xt_line db 13,10,'Sound Blaster  A2'
xt_addr db '2','0 I'
xt_irq db '7',' D1  $'
xt_default db '(default)',13,10,'$'
xt_env_yes db '(DOS BLASTER)',13,10,'$'
xt_source dw xt_default
xt_bad db 13,10,'Check SET BLASTER. This XT build needs A220 or A240, I2/3/5/7 and D1.',13,10
       db 'Use the actual card settings. Only use I2 on a true XT.',13,10,'$'
xt_mask db 7fh
xt_int db 0fh
xt_reset dw 226h
xt_output dw 22ch
xt_input dw 22ah
xt_ack dw 22eh
xt_mix dw 224h
xt_seen db 0

; Parse the DOS environment in the segment at PSP:2C. The variables end
; at a double NUL. An explicit but unsupported configuration stops before I/O.
xt_setup:
    push es
    mov ax,[2ch]
    or ax,ax
    jz .fallback
    mov es,ax
    xor di,di
.env:
    cmp di,7ff0h
    ja .invalid
    cmp byte [es:di],0
    je .fallback
    mov si,xt_env
    mov cx,8
    push di
.match:
    mov al,[es:di]
    inc di
    cmp al,'a'
    jb .cmp
    cmp al,'z'
    ja .cmp
    sub al,32
.cmp:
    cmp al,[si]
    jne .skip
    inc si
    loop .match
    pop ax
    mov word [xt_source],xt_env_yes
    jmp short .token
.skip:
    pop di
    mov cx,8000h
    sub cx,di
    xor al,al
    repne scasb
    jmp short .env
.fallback:
    jmp .print
.invalid:
    pop es
    mov dx,xt_bad
    call bal_print
    mov ax,4c08h
    int 21h
.token:
    cmp di,7ffah
    ja .invalid
    mov al,[es:di]
    or al,al
    jz .validate
    inc di
    cmp al,' '
    je .token
    cmp al,9
    je .token
    and al,0dfh
    cmp al,'A'
    je .address
    cmp al,'I'
    je .interrupt
    cmp al,'D'
    je .dma
    ; Ignore T, H, P, E and unrelated optional fields.
.other:
    cmp di,7ffah
    ja .invalid
    cmp byte [es:di],32
    jbe .endfield
    inc di
    jmp short .other
.address:
    test byte [xt_seen],1
    jnz .invalid
    or byte [xt_seen],1
    cmp byte [es:di],'2'
    jne .invalid
    mov al,[es:di+1]
    cmp al,'2'
    je .base
    cmp al,'4'
    jne .invalid
.base:
    mov [xt_addr],al
    cmp byte [es:di+2],'0'
    jne .invalid
    add di,3
    jmp short .endfield
.interrupt:
    test byte [xt_seen],2
    jnz .reject
    or byte [xt_seen],2
    mov al,[es:di]
    inc di
    cmp al,'7'
    je .line
    cmp al,'5'
    je .line
    cmp al,'3'
    je .line
    cmp al,'2'
    jne .reject
.line:
    mov [xt_irq],al
    jmp short .endfield
.dma:
    test byte [xt_seen],4
    jnz .reject
    or byte [xt_seen],4
    cmp byte [es:di],'1'
    jne .reject
    inc di
.endfield:
    mov al,[es:di]
    cmp al,9
    je .more
    cmp al,' '
    je .more
    or al,al
    jz .validate
.reject:
    jmp .invalid
.more:
    jmp .token
.validate:
    cmp byte [xt_seen],7
    jne .reject
    mov cl,[xt_irq]
    sub cl,'0'
    mov al,1
    shl al,cl
    not al
    mov [xt_mask],al
    add cl,8
    mov [xt_int],cl
    cmp byte [xt_addr],'4'
    jne .print
    add word [xt_reset],20h
    add word [xt_output],20h
    add word [xt_input],20h
    add word [xt_ack],20h
    add word [xt_mix],20h
.print:
    pop es
    jmp xt_config

xt_config:
    mov dx,xt_line
    call bal_print
    mov dx,[xt_source]
    jmp bal_print

xt_ok db 13,10,'PASS  Both digital sample interrupts received.',13,10,'$'
xt_open_fail db 'DSP initialization failed. Check the base address and card setup.',13,10,'$'
xt_write_fail db 'DSP did not accept a playback command.',13,10,'$'
xt_missing db 'PCM interrupt missing. DMA1 count (hex) $'
xt_done db '  Transfer finished. Check IRQ setting and conflicts.',13,10,'$'
xt_incomplete db '  Transfer incomplete. Check DMA1 and card setup.',13,10,'$'
xt_extra db 'Extra interrupts. Check for another device on the same IRQ.',13,10,'$'
xt_mixer db 'PCM mix was not ready for the next sample.',13,10,'$'
xt_levels db 'Sound card level restoration failed.',13,10,'$'
xt_dsp_busy db 0
xt_count dw 0
; Snapshot the single-transfer 8237 count after masking, before BIOS or
; DOS uses the controller. Reading the status port would clear other TC flags.
xt_measure:
    pushf
    cli
    out 0ch,al
    in al,03h
    mov ah,al
    in al,03h
    xchg al,ah
    mov [xt_count],ax
    popf
    ret

xt_report:
    cmp byte [status],7
    je .failure
    cmp byte [status],0
    jne .exit
    cmp byte [bal_mode],'T'
    jne .exit
    mov dx,xt_ok
    jmp bal_print
.exit:
    ret
.failure:
    call xt_config
    mov dx,xt_levels
    cmp byte [duo_mix_state],4
    je .say
    mov dx,xt_open_fail
    cmp byte [sb_active],0
    je .say
    mov dx,xt_mixer
    cmp word [studio_misses],0
    jne .say
    mov dx,xt_write_fail
    cmp byte [xt_dsp_busy],0
    jne .say
    mov ax,[sb_done]
    cmp ax,[sb_count]
    ja .extra
    jb .missing
    jmp short .say
.extra:
    mov dx,xt_extra
    jmp short .say
.missing:
    mov dx,xt_missing
    call bal_print
    mov ax,[xt_count]
    call hex_word
    mov dx,xt_done
    cmp word [xt_count],0ffffh
    je .say
    mov dx,xt_incomplete
.say:
    jmp bal_print
