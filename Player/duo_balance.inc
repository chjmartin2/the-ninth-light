; Electric Duo, 8088. All gain changes happen once before the music clock.
; DOS command tail supports /C, /T, /K, +0..+6 and -0..-6.
bal_index db 6
bal_mode db 0                   ; 0 play, T two test pairs, C interactive
bal_keep db 0
bal_video db 0
bal_gain dw 128,144,162,181,203,228,256,287,322,362,406,455,511
bal_help db 13,10,'SOLSTICE [/C or /T] [/K] [+0..+6 or -0..-6]',13,10
         db '/C adjust and play   /T test only   /K keep card mixer',13,10
         db '+ or - changes sample gain in dB. Master stays unchanged.',13,10,'$'
bal_prompt db 13,10,'Match the two tones.  -/+ samples   R repeat   Enter play   Esc stop',13,10
           db 'For the next run type SOLSTICE followed by the trim, e.g. SOLSTICE -2.',13,10,'$'
bal_level db 13,10,'Sample trim '
bal_sign db '+'
bal_digit db '0 dB     $'
bal_fm db 'FM    $'
bal_pcm db 'Sample    $'
bal_fail db 13,10,'Check FM and Voice levels. Card mixer setup or restore failed.',13,10,'$'
bal_unchanged db 13,10,'Using existing card balance and the in-memory sample trim.',13,10,'$'
bal_live db 13,10,'FM and Voice levels set and verified. Master unchanged.',13,10,'$'
bal_tone dw 0,0,5999
bal_sine db 128,131,134,137,139,140,141,141,140,138,136,133,130
         db 126,123,120,118,116,115,115,116,117,119,122,125
; A4, TL 7. Matched to 13-count PCM at the SB1 reference mixer settings.
bal_patch dw 0120h,2123h,3f40h,0743h,0f063h,0f83h,00c0h,44a0h,32b0h
bal_repeat db 0

bal_parse:
    xor cx,cx
    mov cl,[80h]
    mov si,81h
.space:
    jcxz .done
    lodsb
    dec cx
    cmp al,' '
    je .space
    cmp al,9
    je .space
    mov ah,al
    jcxz .bad
    lodsb
    dec cx
    cmp ah,'/'
    jne .trim
    and al,0dfh
    cmp al,'K'
    jne .mode
    mov [bal_keep],al
    jmp short .end
.mode:
    cmp al,'C'
    je .set
    cmp al,'T'
    jne .bad
.set:
    mov [bal_mode],al
    jmp short .end
.trim:
    sub al,'0'
    cmp al,6
    ja .bad
    cmp ah,'+'
    je .save
    cmp ah,'-'
    jne .bad
    neg al
.save:
    add al,6
    mov [bal_index],al
.end:
    jcxz .done
    cmp byte [si],' '
    je .space
    cmp byte [si],9
    je .space
.bad:
    mov dx,bal_help
    call bal_print
    mov ax,4c08h
    int 21h
.done:
    ret

bal_print:
    mov ah,9
    int 21h
    ret

bal_show:
    mov al,[bal_index]
    mov byte [bal_sign],'+'
    sub al,6
    jnc .positive
    neg al
    mov byte [bal_sign],'-'
.positive:
    add al,'0'
    mov [bal_digit],al
    mov dx,bal_level
    jmp short bal_print

bal_notice:
    mov dx,bal_live
    cmp byte [duo_mix_state],1
    je .print
    mov dx,bal_unchanged
    cmp byte [duo_mix_state],0
    je .print
    mov dx,bal_fail
.print:
    jmp short bal_print

; Build one signed-magnitude transfer curve around unsigned PCM silence.
; Round to the nearest DAC value and saturate safely for either polarity.
bal_curve:
    xor bx,bx
    mov bl,[bal_index]
    shl bx,1
    mov di,[bal_gain+bx]
    xor bx,bx
.next:
    mov al,bl
    sub al,128
    jnc .magnitude
    neg al
.magnitude:
    xor ah,ah
    mul di
    add ax,128
    mov al,ah
    cmp bl,128
    jb .negative
    add al,128
    jnc .save
    mov al,255
    jmp short .save
.negative:
    neg al
    add al,128
    jc .save
    xor al,al
.save:
    mov [bal_lut+bx],al
    inc bl
    jnz .next
    ret

bal_bank:
    mov ax,[frost_a]
    mov es,ax
    xor di,di
    ret

bal_apply:
    cmp byte [bal_index],6
    je .done
    call bal_curve
    call bal_bank
    mov bx,bal_lut
    mov cx,AXZ_BANK
.next:
    mov al,[es:di]
    xlat
    stosb
    loop .next
    mov ax,[frost_b]
    mov es,ax
    xor di,di
    mov cx,GP_SIZE_B
.extra:
    mov al,[es:di]
    xlat
    stosb
    loop .extra
    mov es,[frost_c]
    xor di,di
    mov cx,FROST_SIZE_C
.third:
    mov al,[es:di]
    xlat
    stosb
    loop .third
.done:
    ret

; Approximately 25 ms per iteration, with a running BIOS clock and IRQs.
bal_delay:
    mov cx,30000
    call pit_delay
    dec bl
    jnz bal_delay
    ret

bal_pair:
    call bal_show
    call bal_curve
    call bal_bank
    mov si,bal_sine
    mov bx,bal_lut
    mov cx,25
.copy:
    lodsb
    xlat
    stosb
    loop .copy
    push ds
    push es
    pop ds
    xor si,si
    mov cx,5975
    rep movsb
    mov byte [es:5999],128
    pop ds
    mov dx,bal_fm
    call bal_print
    mov si,bal_patch
    mov cx,9
.fm:
    lodsw
    call opl_write
    loop .fm
    mov bl,22
    call bal_delay
    mov ax,12b0h
    call opl_write
    mov bl,7
    call bal_delay
    mov dx,bal_pcm
    call bal_print
    mov bx,bal_tone
    call sb_start
    jc .error
    mov bl,30
    call bal_delay
    cmp word [sb_done],1
    jne .error
    mov word [sb_next],sb_table
    mov word [sb_done],0
    mov word [sb_count],0
    clc
    ret
.error:
    stc
    ret

; Test tones borrow the start of the already page-safe DMA bank. Keep the
; original bytes in BSS and restore them before applying any song gain.
bal_check:
    call bal_notice
    cmp byte [bal_mode],'C'
    jne .setup
    mov dx,bal_prompt
    call bal_print
.setup:
    mov ax,[sb_table+2]
    mov [bal_tone+2],ax
    call bal_save_pcm
    mov byte [bal_repeat],2
.play:
    call bal_pair
    jc .error
    cmp byte [bal_mode],'C'
    je .key
    dec byte [bal_repeat]
    jnz .play
    jmp short .done
.key:
    xor ah,ah
    int 16h
    cmp al,13
    je .done
    cmp al,27
    je .stop
    cmp al,'-'
    je .less
    cmp al,'+'
    je .more
    cmp al,'='
    jne .play
.more:
    cmp byte [bal_index],12
    jae .play
    inc byte [bal_index]
    jmp short .play
.less:
    cmp byte [bal_index],0
    je .play
    dec byte [bal_index]
    jmp short .play
.stop:
    mov byte [status],2
    jmp short .done
.error:
    mov byte [status],7
    ret
.done:
    call bal_restore_pcm
    call reset_opl
    ret

bal_lut equ erase_list
bal_backup equ patches

; The four DMA mix buffers are unused until after the calibration completes.
; Save the last 5120 of the 6000 bytes here, keeping 880 in the COM.
; The earlier AXV decode needs 512 bytes in bal_backup and has already ended.
bal_save_pcm:
    call bal_bank
    push ds
    push es
    pop ds
    xor si,si
    push cs
    pop es
    mov di,bal_backup
    mov cx,440
    rep movsw
    push ds
    pop es
    mov di,AXZ_BANK
    mov cx,2560
    rep movsw
    pop ds
    ret
bal_restore_pcm:
    call bal_bank
    mov si,bal_backup
    mov cx,440
    rep movsw
    push ds
    push es
    pop ds
    mov si,AXZ_BANK
    mov cx,2560
    rep movsw
    pop ds
    ret
