; Mixed hits are synthesized in idle slices into the DMA bank after the
; immutable source bytes. The previous IRQ releases a reused destination.
; DS is CS on entry. The clocks and the original single-cycle DSP stay live.
section .text
studio_segment dw 0
studio_pending dw studio_table
studio_gate dw 0
studio_goal dw 0ffffh
studio_slot dw AXZ_BANK
studio_left dw 0
studio_a dw 0
studio_b dw 0
studio_out dw 0
studio_phase dw 0
studio_jobs dw 0
studio_misses dw 0
studio_blocks dw 0
studio_job_text db ' MIX_JOBS=$'
studio_miss_text db ' MIX_MISSES=$'
studio_block_text db ' MIX_BLOCKS=$'
studio_table: incbin "mix.bin"
studio_limit:
%if ($ - studio_table) != 12 * STUDIO_JOBS
    %error "Unexpected mixer job table length"
%endif

; Run exactly one unrolled 32-frame block. Inputs are unsigned, pre-scaled
; for headroom including the full +/-6 dB trim range. Mod-256 addition and
; toggling bit 7 yield A+B-128 when the centered sum is in range.
studio_slice:
    push ds
    push es
    push si
    push di
    push bx
    push cx
    push dx
    push bp
    mov bp,[studio_pending]       ; SS=CS on COM entry and during playback
    cmp word [studio_left],0
    jne .resume
    mov si,[bp+4]
    mov bx,[bp+6]
    mov di,[studio_slot]
    mov ax,[bp+10]
    mov [studio_left],ax
    xor dh,dh
    jmp short .prepare
.resume:
    mov si,[studio_a]
    mov bx,[studio_b]
    mov di,[studio_out]
    mov dh,[studio_phase]
.prepare:
    mov dl,[bp+8]                 ; Q8.8 fractional step
    xor ch,ch
    mov cl,[bp+9]                 ; whole frames per step
    mov ax,[studio_segment]
    mov es,ax
    test cl,0c0h
    jz .primary
    mov ax,[frost_b]
    test cl,40h
    jz .source
    mov ax,[frost_c]
.source:
    and cl,1
.primary:
    mov ds,ax
%rep 32
    es lodsb
    add al,[bx]
    xor al,80h
    stosb
    add dh,dl
    adc bx,cx
%endrep
    push cs
    pop ds
    inc word [studio_blocks]
    sub word [studio_left],32
    jz .done
    mov [studio_a],si
    mov [studio_b],bx
    mov [studio_out],di
    mov [studio_phase],dh
    jmp short .return
.done:
    inc word [studio_jobs]
    add bp,12
    mov [studio_pending],bp
    cmp bp,studio_limit
    jae .finished
    mov ax,[bp]
    mov [studio_gate],ax
    mov ax,[bp+2]
    mov [studio_goal],ax
    mov ax,[studio_slot]
    add ax,STUDIO_BYTES
    cmp ax,STUDIO_END
    jb .next
    mov ax,AXZ_BANK
.next:
    mov [studio_slot],ax
    jmp short .return
.finished:
    mov word [studio_gate],0ffffh
    mov word [studio_goal],0ffffh
.return:
    pop bp
    pop dx
    pop cx
    pop bx
    pop di
    pop si
    pop es
    pop ds
    ret
