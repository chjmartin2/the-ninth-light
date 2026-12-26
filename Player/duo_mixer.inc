; Electric Duo, DOS .COM, DS = CS, 8086, SB base 220h. Uses sb_out.
; Call duo_mix_open once after DSP reset returns AAh and before enabling
; playback. Call duo_mix_close at finish, including error and Esc paths.
; All registers and IF preserved. CF set only if restoration failed.
; Creative Hardware Programming Guide ch. 4, figs. 4-2 and 4-3, DSP E1h.
; Match digital voice and onboard FM ("MIDI") gain. On Pro cards also
; select mono PCM (0Eh bit 1) to avoid splitting adjacent mono bytes.
; No master, input, filter, speaker gain, routing or reset writes.

duo_dsp_label db ' DSP_VERSION=$'
duo_mix_label db ' MIX_STATE=$'
duo_dsp_word:
duo_dsp_minor db 0
duo_dsp_major db 0
duo_mix_word:
duo_mix_state db 0       ; 0 bypass, 1 verified live, 2 verified restored,
                         ; 3 install rejected and rolled back, 4 restore
                         ; mismatch, 5 DSP version query timed out
duo_mix_kind  db 0       ; 0 no mixer access, 3 CT1345, 4 CT1745
duo_mix_saved times 4 db 0
duo_mix_pro   db 04h,26h,0eh
duo_mix_16    db 32h,33h,34h,35h

duo_mix_open:
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    mov byte [duo_mix_state],5
    mov al,0e1h
    call sb_out
    jc duo_mix_return
    call duo_dsp_byte
    jc duo_mix_return
    mov ah,al
    call duo_dsp_byte
    jc duo_mix_return
    mov [duo_dsp_word],ax
    mov byte [duo_mix_state],0
    cmp ah,3
    je .supported
    cmp ah,4
    jne duo_mix_return
.supported:
    mov [duo_mix_kind],ah
    pushf
    cli
    cld
    ; Snapshot all fields before changing any. The mixer index is write-only.
    call duo_mix_plan
.save:
    lodsb
    call duo_mix_read
    mov [di],al
    inc di
    loop .save
    mov byte [duo_mix_state],1
    call duo_mix_set
    jz .done
    mov byte [duo_mix_state],3
    call duo_mix_restore
.done:
    popf
    jmp short duo_mix_return

duo_mix_close:
    push ax
    push bx
    push cx
    push dx
    push si
    push di
    cmp byte [duo_mix_state],1
    jne duo_mix_return
    pushf
    cli
    cld
    mov byte [duo_mix_state],2
    call duo_mix_restore
    popf
duo_mix_return:
    pop di
    pop si
    pop dx
    pop cx
    pop bx
    pop ax
    cmp byte [duo_mix_state],4
    clc
    jne .ok
    stc
.ok:
    ret

duo_dsp_byte:
    mov dx,[xt_ack]
    mov cx,2048
.poll:
    in al,dx
    test al,80h
    jnz .ready
    loop .poll
    stc
    ret
.ready:
    mov dx,[xt_input]
    in al,dx
    clc
    ret

duo_mix_plan:
    mov di,duo_mix_saved
    mov si,duo_mix_pro
    mov cx,3
    mov bx,0cceeh         ; Pro L/R 6 of 7, preserve bits 4 and 0
    cmp byte [duo_mix_kind],3
    je .done
    mov si,duo_mix_16
    mov cl,4
    mov bx,0e8f8h         ; SB16 29 of 31 (-4 dB), preserve bits 2..0
.done:
    ret

duo_mix_read:
    mov dx,[xt_mix]
    out dx,al
    inc dx
    push cx
    mov cx,6
    call pit_delay
    pop cx
    in al,dx
    ret

duo_mix_target:
    lodsb
    cmp al,0eh
    jne .gain
    mov bx,0002h         ; Last Pro field, clear only stereo bit
.gain:
    call duo_mix_read
    cmp byte [duo_mix_state],1
    je .live
    mov bh,[di]
.live:
    inc di
    ret

duo_mix_restore:
    call duo_mix_set
    jz .ok
    mov byte [duo_mix_state],4
.ok:
    ret

duo_mix_set:
    call duo_mix_plan
.write:
    call duo_mix_target
    ; Replace only the defined bits, retaining reserved bits just read.
    xor al,bh
    not bl
    and al,bl
    not bl
    xor al,bh
    out dx,al
    loop .write
    ; Read back after the entire set, including every restore. ZF = success.
    call duo_mix_plan
.check:
    call duo_mix_target
    xor al,bh
    test al,bl
    loopz .check
    ret
