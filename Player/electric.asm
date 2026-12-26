; The Ninth Light  /  Solstice
; NASM flat binary. DOS 2+, 8088, CGA and original AdLib.
; AXC1 layout as in gp_xt/compact/README.md. All disk I/O ends before
; the music starts. The COM keeps the DOS allocation with a private stack.
bits 16
cpu 8086
org 100h

%define WINDOW 32768
%define LEAD 298295             ; quarter second at 3579545 / 3 Hz
%define FRAME 59659
%define FILE_MAX (180 * 1024)
%define IDLE 1610               ; mixer still has first claim on idle gaps

    mov sp,62144
    cld
    xor ax,ax
    mov [v_shown],ax
    mov [v_frames],ax
    mov dx,title
    mov ah,9
    int 21h
    call bal_parse
    call xt_setup
    call preload
    cmp byte [status],0
    jne report_exit

    ; Keep the keyboard, Sound Blaster and BIOS clock running. The
    ; speaker's channel times music.
    cld
    in al,61h
    mov [saved],al
    and al,0fch
    out 61h,al
    mov al,0b4h
    out 43h,al
    xor al,al
    out 42h,al
    out 42h,al
    mov al,[saved]
    and al,0fdh
    or al,1
    out 61h,al
    call detect_opl
    jc chip_error
    call reset_opl
    call sb_open
    jc sb_error
    cmp byte [bal_mode],0
    je .regular
    call bal_check
    cmp byte [status],0
    jne finish
    cmp byte [bal_mode],'T'
    je finish
    jmp short .begin
.regular:
    call bal_notice
.begin:
    call bal_apply
    mov ax,0b800h
    mov es,ax
    call visual_init
    ; A short 8088 LOOP test, before the first sample and music deadline.
    ; Extra wait states bias towards smaller patches.
    cli
    call pit_read
    mov bx,ax
    mov cx,256
.trial:
    loop .trial
    call pit_read
    sti
    sub bx,ax
    cmp bx,930
    jae .measured
    mov word [burst_cap],48
.measured:
    mov byte [bal_video],1
    cld

    mov es,[music_seg]
    mov si,132                  ; skip magic and 64-entry dictionary
    xor di,di                   ; next implicit carrier channel
    call pit_read
    mov [deadline],ax

.group:
    ; Advance ES by 32 KiB when needed. SI then has at least 32 KiB
    ; of contiguous address space, even for a group crossing a window.
    cmp si,WINDOW
    jb .in_window
    sub si,WINDOW
    mov ax,es
    add ax,WINDOW/16
    mov es,ax
.in_window:
    cmp word [left+2],0
    jne .header
    cmp word [left],3
    jb io_error
.header:
    mov bp,si
    es lodsw
    cmp ax,25000
    ja io_error
    sub [deadline],ax
    add [clock_phase],ax
    cmp word [clock_phase],19912
    jb .clock_done
    sub word [clock_phase],19912
    cmp word [clock_phase],19912
    jb .clock_done
    sub word [clock_phase],19912
.clock_done:
    ; Clock from the upcoming AXC1 group. The first frame begins at the
    ; end of the setup lead. 3579545 / 3 / 20 = 59659 + 1/12 PIT ticks.
    ; Each group is <1/20 s, so it can only cross one frame boundary.
    sub [next_frame],ax
    sbb word [next_frame+2],0
    jnc .count
    add word [next_frame],FRAME
    adc word [next_frame+2],0
    inc word [twentieths]
    ; Only the display estimate is adjusted. The score stays on PIT2.
    mov dx,[rate]
    mov bl,[rate_fraction]
    add [rate_accum],bl
    adc dx,0
    add [fit_error],dx
    adc word [fit_high],0
    or dx,dx
    jns .forward
    dec word [fit_high]
.forward:
    add [clock_phase],dx
    jns .positive
    add word [clock_phase],19912
.positive:
    cmp word [clock_phase],19912
    jb .fitted
    sub word [clock_phase],19912
.fitted:
    inc byte [fraction]
    cmp byte [fraction],12
    jb .count
    mov byte [fraction],0
    add word [next_frame],1
    adc word [next_frame+2],0
.count:
    es lodsb
    cmp al,32
    ja io_error
    xor ah,ah
    mov cx,ax
    call pit_read
    sub ax,[deadline]
    cmp ax,IDLE
    jl .wait_start
    ; One visual job in each usable gap. CF=1 requests another slice
    ; of at most 550 instructions. Re-read PIT 2 before every repeat.
    ; DS=CS, ES=B800, AX=elapsed twentieths. The callback owns the GPRs
    ; and ES. It returns with DS=CS, DF clear and interrupts enabled.
    push es
    push si
    push di
    push bp
    push cx
.slice:
    mov ax,[sb_done]
    cmp ax,[studio_gate]
    jae .keys
    add word [visits],1
    adc word [visits+2],0
    mov ax,0b800h
    mov es,ax
    mov ax,[twentieths]
    call visual_step
    jnc .idle
    ; Rendering the spiral can consume almost every spare music gap.
    ; Keep the phase fresh even if there are no fully idle frames.
    cmp word [shot],32
    jne .more
    cmp word [v_local],116
    jb .more
    mov ax,[twentieths]
    sub ax,[anchor_tick]
    cmp ax,4
    jae .stale
    jmp short .more
.idle:
    mov ax,[twentieths]
    sub ax,[anchor_tick]
    cmp ax,4
    jb .keys
.stale:
    cmp ax,12
    ja .check
    cmp word [cal_pen],0
    je .listen
.check:
    test byte [visits],1
    jz .listen
    call cal_slice
    jmp short .more
.listen:
    call pit_read
    sub ax,[deadline]
    cmp ax,IDLE
    jl .keys
    mov byte [sampling],1
    call beam_claim
    mov byte [sampling],0
    sti
    ; While the reference is old, use the entire free part of the
    ; gap. One horizontal blank must not end probing for that gap.
    ; Returning to .slice rechecks the deadline and mixer priority.
.more:
    call pit_read
    sub ax,[deadline]
    cmp ax,IDLE
    jge .slice
.keys:
    ; Poll by usable music groups rather than number of slices, which
    ; can vary dramatically depending on the scene being drawn.
    inc byte [poll]
    test byte [poll],7
    jnz .resume
    mov ah,1
    int 16h
    jz .resume
    xor ah,ah
    int 16h
    cmp al,27
    jne .resume
    mov byte [status],2
.resume:
    pop cx
    pop bp
    pop di
    pop si
    pop es
    cmp byte [status],0
    jne finish
.wait_start:
    mov bx,[deadline]
.wait:
    call pit_read
    sub ax,bx
    test ax,ax
    jle .time_up
    cmp ax,1600
    jl .wait
    mov ax,[sb_done]
    cmp ax,[studio_gate]
    jb .wait
    call studio_slice
    jmp short .wait
.time_up:
    neg ax
    cmp ax,[worst]
    jbe .start
    mov [worst],ax
    cmp ax,8192
    ja late_error
.start:
    mov bx,[sb_next]
    inc word [sb_group]
    mov ax,[sb_group]
%ifdef ELECTRIC_FULL
    ; As melodies change lanes, the accent table follows actual
    ; note-on groups, including those in the exposed piano passage.
    push bx
    mov bx,[star_next]
    cmp ax,[bx]
    jne .plain
    inc byte [star_serial]
    add word [star_next],2
.plain:
    pop bx
%endif
    cmp [bx],ax
    jne .no_sample
    call sb_start
    jc sb_error
.no_sample:
    or cx,cx
    jz .empty
    add [writes],cx
    adc word [writes+2],0
    mov dx,388h
    xor bx,bx
    jmp short .write
.bad:
    jmp io_error
.write:
    ; BH is zero across iterations. Each token path takes 13 instructions
    ; including the mirror for the live graphics. Dictionary and explicit
    ; tokens do not advance the implicit carrier index.
    es lodsb
    cmp al,64
    jb .carrier
    mov bl,al
    cmp al,128
    jb .mapped
    cmp al,249
    jae .bad
    mov ah,[raw-128+bx]
    es lodsb
    xchg al,ah
.emit:
    mov bl,al
    mov [opl+bx],ah
    out dx,al
    times 6 in al,dx
    inc dx
    mov al,ah
    out dx,al
    dec dx

    ; AXC1 fast player recovery. Latch PIT 2 twice. A low-byte difference
    ; of at least 28 guarantees >=28 elapsed ticks, even across wraps.
    cli
    mov al,80h
    out 43h,al
    in al,42h
    mov ah,al
    in al,42h
.recover:
    mov al,80h
    out 43h,al
    in al,42h
    mov bl,ah
    sub bl,al
    in al,42h
    cmp bl,28
    jb .recover
    sti
    loop .write
    jmp short .end_writes
.carrier:
    mov ah,al
    mov al,[carriers+di]
    inc di
    cmp di,9
    sbb bx,bx
    and di,bx
    xor bx,bx
    jmp short .emit
.mapped:
    shl bx,1
    mov ax,[dictionary-128+bx]
    times 2 nop
    jmp short .emit
.end_writes:
%ifdef STAR_VOICE
%ifndef ELECTRIC_FULL
    ; Observe key transitions after a complete OPL group. Keep the actual
    ; register write and chip recovery loop untouched. Multiple groups can
    ; arrive between two 20 Hz animation callbacks.
    mov al,[opl+0b0h+STAR_VOICE]
    and al,20h
    cmp al,[star_key]
    je .observed
    mov [star_key],al
    or al,al
    jz .observed
    inc byte [star_serial]
.observed:
%endif
%endif
    mov ax,si
    sub ax,bp
    sub [left],ax
    sbb word [left+2],0
    jc io_error
    cmp byte [setup_done],0
    jne .group
    ; Initial four register writes precede the music clock.
    inc byte [setup_done]
    push si
    push di
    call cal_start
    pop di
    pop si
    jmp .group
.empty:
    sub word [left],3
    sbb word [left+2],0
    mov ax,[left]
    or ax,[left+2]
    jnz .group
    jmp finish

sb_error:
    mov byte [status],7
    jmp finish
chip_error:
    mov byte [status],5
    jmp short restore
late_error:
    mov byte [status],4
    jmp finish
io_error:
    mov byte [status],1
finish:
    call sb_close
    call silence_opl
    call duo_mix_close
    jnc restore
    mov byte [status],7
    mov dx,bal_fail
    call bal_print
restore:
    in al,61h
    and al,0fch
    out 61h,al
    mov al,0b6h
    out 43h,al
    xor al,al
    out 42h,al
    out 42h,al
    mov al,[saved]
    out 61h,al
    mov ax,0b800h
    mov es,ax
    cmp byte [bal_video],0
    je report_exit
    call visual_done
report_exit:
    mov dx,report
    mov ah,9
    int 21h
    mov ax,[writes+2]
    call hex_word
    mov ax,[writes]
    call hex_word
%macro field 2
    mov dx,%1
    mov ah,9
    int 21h
    mov ax,[%2]
    call hex_word
%endmacro
    field lateness,worst
    field code,status
    field visual_count,visits+2
    mov ax,[visits]
    call hex_word
    field scene_count,v_shown
    field frame_count,v_frames
    field fx_count,v_fx_count
    field roll_count,v_roll_count
    field slow_count,v_skipped
    field sc_count,v_scroll_count
    field vl_label,vl_count
    field w_label,w_count
    field blend_count,v_blends
    field studio_job_text,studio_jobs
    field studio_miss_text,studio_misses
    field studio_block_text,studio_blocks
    field beam_text,beam_miss
    field bulk_text,beam_bulk
    field fallback_text,beam_fallback
    field boot_text,boot_ok
    field fix_text,cal_fixed
    field latch_text,cal_pen
    field seen_text,cal_raw
    field stale_text,stale
    field cache_text,cache_late
    field pose_text,poses_seen
    field pose_label,pose_total
    field bell_label,bell_fields
    field rescue_label,bell_rescue
    field rate_label,rate
    field age_label,max_age
    field cut_label,cut_count
    field drop_label,dropped
    field relock_label,relocks
    field pen_text,renewals
    field sync_text,sync_ok
    field edge_text,edge_ok
    field raw_text,burst_cap
    field probe_text,probe_flags
    field free_text,free_live
    field clock_text,clock_ok
    field hold_text,hold_count
    call vendex_report
    call show_counts
    field sb_label,sb_count
    field sb_irq_label,sb_done
    field duo_dsp_label,duo_dsp_word
    field duo_mix_label,duo_mix_word
    call bal_show
%ifdef STAR_VOICE
    field star_label,star_hits
%endif
    call xt_report
    mov bx,[status]
    shl bx,1
    mov dx,[messages+bx]
    mov ah,9
    int 21h
    mov ax,[status]
    mov ah,4ch
    int 21h

%define AXZ_MUSIC 177952
%define AXZ_PACKED 112647
%define AXZ_PHOTO 144016
%define STUDIO_PACKED_BYTES 43948
%define AXZ_BANK 55088
%define AXZ_STAGE AXZ_PACKED
%define STUDIO_END 60208
%define STUDIO_BYTES 1280
%define STUDIO_JOBS 395
preload:
    ; The packed file temporarily occupies the future art area.
    mov byte [status],3
    call axz_allocate
    jc .return
    mov byte [status],1
    mov si,[show_seg]
    mov dx,filename
    mov di,left
    call read_into
    jc .return
    call axz_expand
    jc .return
    ; SI:AX points to the first byte after the actual music data.
    mov es,si
    mov di,ax
    mov cx,67
    xor ax,ax
    rep stosb
    sub word [left],132
    sbb word [left+2],0
    jc .return
    cmp word [left+2],0
    jne .magic
    cmp word [left],14          ; setup and final empty group
    jb .return
.magic:
    mov es,[music_seg]
    cmp word [es:0],5841h
    jne .return
    cmp word [es:2],3143h
    jne .return
    mov si,4
    mov di,dictionary
    mov cx,64
.copy:
    es lodsw
    mov [di],ax
    add di,2
    loop .copy
    mov di,setup_bytes
    mov cx,11
.check:
    es lodsb
    cmp al,[di]
    jne .return
    inc di
    loop .check

    mov byte [status],6
    call frost_show
    jc .return
    mov byte [status],0
.return:
    ret

read_into:
    ; DS:DX path, DS:DI dword result length, SI destination segment.
    ; Check the exact file length before reading. Reads never straddle
    ; a DOS segment. On success SI:AX names the end of the loaded file.
    mov ax,3d00h
    int 21h
    jc .return
    mov bx,ax
    xor cx,cx
    xor dx,dx
    mov ax,4202h
    int 21h
    jc .bad
    cmp dx,AXZ_STAGE >> 16
    ja .bad
    jb .fits
    cmp ax,AXZ_STAGE & 0ffffh
    ja .bad
.fits:
    mov [di],ax
    mov [di+2],dx
    mov [remain],ax
    mov [remain+2],dx
    xor cx,cx
    xor dx,dx
    mov ax,4200h
    int 21h
    jc .bad
.read:
    mov cx,WINDOW
    cmp word [remain+2],0
    jne .chunk
    cmp [remain],cx
    jae .chunk
    mov cx,[remain]
.chunk:
    push ds
    mov ds,si
    xor dx,dx
    mov ah,3fh
    int 21h
    pop ds
    jc .bad
    cmp ax,cx
    jne .bad
    sub [remain],ax
    sbb word [remain+2],0
    mov dx,[remain]
    or dx,[remain+2]
    jz .done
    add si,WINDOW/16
    jmp short .read
.done:
    push ax
    mov ah,3eh
    int 21h
    pop ax
.return:
    ret
.bad:
    mov ah,3eh
    int 21h
    stc
    ret

; AXZ1 preflight and decompression. All offsets are precomputed by NASM.
; 8088, real mode, DS=CS. No interrupt hooks or I/O in the decoder.
%define FROST_PROGRAM 62144
%define FROST_PARAS 19467
%define FROST_B_PARAS 2694
%define FROST_C_PARAS 4010
%define FROST_FILE 185310
%define FROST_PACK_C 35625
%define FROST_SIZE_C 64155
%define FROST_PREFIX_C 0
%define FROST_SCENES 0,2,4,6,8,10,12,4,6,8,10,10,14,14,14,2,16
%define FROST_SIZES 8837,5475,8606,16000,16000,16000,12023,6780,16000
%define FROST_HEADER 83,79,76,83,222,211,2,0,70,82,48,49,1,170,137,225
%define GP_FIRST 22974
%define GP_SECOND 20974
%define GP_SIZE_B 43101
%define GP_PREFIX_A 0
%define GP_PREFIX_B 0
%include "frost_loader.inc"

axz_expand:
    push ds
    cmp word [left],AXZ_PACKED & 0ffffh
    jne .bad
    cmp word [left+2],AXZ_PACKED >> 16
    jne .bad
    mov ds,[show_seg]
    cmp word [0],5841h
    jne .bad
    cmp word [2],315ah
    jne .bad
    cmp word [4],AXZ_MUSIC & 0ffffh
    jne .bad
    cmp word [6],AXZ_MUSIC >> 16
    jne .bad


    mov ax,[cs:show_seg]
    add ax,5040
    mov ds,ax
    mov si,5
    lodsw
    cmp ax,32000
    jne .bad
    mov bp,32007
    mov ax,[cs:show_seg]
    add ax,11776
    mov es,ax
    mov dx,55072
    call axz_block
    jc .bad

    mov ax,[cs:show_seg]
    add ax,2595
    mov ds,ax
    mov si,13
    lodsw
    cmp ax,39110
    jne .bad
    mov bp,39125
    mov ax,[cs:show_seg]
    add ax,7936
    mov es,ax
    mov dx,61440
    call axz_block
    jc .bad

    mov ax,[cs:show_seg]
    add ax,0
    mov ds,ax
    mov si,8
    lodsw
    cmp ax,41523
    jne .bad
    mov bp,41533
    mov ax,[cs:show_seg]
    add ax,4096
    mov es,ax
    mov dx,61440
    call axz_block
    jc .bad
    call axv_restore
    jc .bad
    pop ds
    mov word [left],AXZ_MUSIC & 0ffffh
    mov word [left+2],AXZ_MUSIC >> 16
    mov si,[music_seg]
    add si,AXZ_MUSIC/16
    mov ax,AXZ_MUSIC & 15
    clc
    ret
.bad:
    pop ds
    stc
    ret

; DS:SI input through BP exclusive, ES:0 output through DX exclusive.
; A token holds a literal length, a match length and a 16-bit source
; offset in the *current* expanded page. Forward overlap is intentional.
axz_block:
    xor di,di
.next:
    cmp si,bp
    jae .end
    lodsb
    mov bl,al
    and ax,15
    cmp al,15
    jb .literal
    mov ax,si
    add ax,2
    cmp ax,bp
    ja .bad
    lodsw
.literal:
    mov cx,ax
    jcxz .after
    add ax,si
    jc .bad
    cmp ax,bp
    ja .bad
    mov ax,cx
    add ax,di
    jc .bad
    cmp ax,dx
    ja .bad
    rep movsb
.after:
    cmp si,bp
    je .last
    mov ax,si
    add ax,2
    cmp ax,bp
    ja .bad
    lodsw
    cmp ax,di
    jae .bad
    mov bh,0
    mov cl,4
    shr bx,cl
    cmp bl,15
    je .long
    lea cx,[bx+4]
    mov bx,ax
    jmp short .copy
.long:
    mov bx,ax
    mov ax,si
    add ax,2
    cmp ax,bp
    ja .bad
    lodsw
    cmp ax,4
    jb .bad
    mov cx,ax
.copy:
    mov ax,cx
    add ax,di
    jc .bad
    cmp ax,dx
    ja .bad
    push si
    push ds
    push es
    pop ds
    mov si,bx
    rep movsb
    pop ds
    pop si
    jmp .next
.last:
    cmp bl,15
    ja .bad
.end:
    cmp di,dx
    jne .bad
    clc
    ret
.bad:
    stc
    ret



%define AXV_STAGING 4096
%define AXV_VALUES 7829
%define AXV_START 13
; AXV1: AXZ1 has filled SHOW+64K in reverse page order. Scatter the
; register columns into the reserved music area. No DMA/IRQ active yet.
; Temporary cursor pairs in the first 512 bytes of the calibration
; backup (written only after preload). DOS COM runs with SS = CS.
axv_restore:
    push cs
    pop ds
    push cs
    pop es
    mov si,axv_lengths
    mov di,bal_backup
    mov cx,128
    mov ax,AXV_START
.cursor:
    stosw
    add ax,[si]
    add si,2
    stosw
    loop .cursor
    mov ax,[cs:show_seg]
    add ax,AXV_STAGING
    mov ds,ax
    add ax,AXV_VALUES
    mov bp,ax
    cmp word [0],5841h
    jne .bad
    cmp word [2],3156h
    jne .bad
    mov es,[cs:music_seg]
    xor si,si
    xor di,di
    mov cx,66
    rep movsw
    mov byte [es:2],'C'
    xor ax,ax
    stosw
    mov al,4
    stosb
    mov ax,20f5h
    stosw
    mov ax,00f6h
    stosw
    inc ax
    stosw
    inc ax
    stosw

    mov ax,[cs:show_seg]
    add ax,AXV_STAGING+8
    mov ds,ax
    mov si,15
    mov ax,[cs:music_seg]
    add ax,8
    mov es,ax
    mov di,15
    mov dx,43729
    mov word [cs:axv_bound],60019
    call axv_group
    jc .bad

    mov ax,[cs:show_seg]
    add ax,AXV_STAGING+2741
    mov ds,ax
    mov si,1
    mov ax,[cs:music_seg]
    add ax,3759
    mov es,ax
    mov di,3
    mov dx,40516
    mov word [cs:axv_bound],60009
    call axv_group
    jc .bad

    mov ax,[cs:show_seg]
    add ax,AXV_STAGING+5273
    mov ds,ax
    mov si,4
    mov ax,[cs:music_seg]
    add ax,7509
    mov es,ax
    mov di,9
    mov dx,40909
    mov word [cs:axv_bound],57808
    call axv_group
    jc .bad

    clc
    ret
.bad:
    stc
    ret

; DS:SI..DX commands, ES:DI..[axv_bound] raw. BP segment of literals.
; A group produces at most 67 bytes. AXC1's reserved 67-byte tail after
; the last byte and 60000-byte blocks keep DI from ever wrapping.
axv_group:
    cmp di,[cs:axv_bound]
    jae .bad
    lea ax,[si+3]
    cmp ax,dx
    ja .bad
    movsw
    lodsb
    cmp al,32
    ja .bad
    stosb
    xor ah,ah
    mov cx,ax
    add ax,si
    cmp ax,dx
    ja .bad
    jcxz .done
.next:
    lodsb
    stosb
    or al,al
    jns .skip
    xor ah,ah
    mov bx,ax
    shl bx,1
    shl bx,1
    add bx,bal_backup-512
    mov ax,[ss:bx]
    cmp ax,[ss:bx+2]
    jae .bad
    inc word [ss:bx]
    mov bx,ax
    push ds
    mov ds,bp
    mov al,[bx]
    pop ds
    stosb
.skip:
    loop .next
.done:
    cmp si,dx
    jb axv_group
    cmp di,[cs:axv_bound]
    jne .bad
    clc
    ret
.bad:
    stc
    ret
axv_bound dw 0
axv_lengths:
    dw 35
    dw 27
    dw 64
    dw 91
    dw 96
    dw 166
    dw 51
    dw 122
    dw 44
    dw 89
    dw 247
    dw 369
    dw 100
    dw 261
    dw 224
    dw 153
    dw 214
    dw 164
    dw 678
    dw 1133
    dw 940
    dw 787
    dw 1314
    dw 1070
    dw 1052
    dw 1006
    dw 1060
    dw 1214
    dw 2062
    dw 1823
    dw 1002
    dw 615
    dw 738
    dw 1279
    dw 920
    dw 1010
    dw 167
    dw 262
    dw 253
    dw 45
    dw 65
    dw 106
    dw 218
    dw 246
    dw 192
    dw 75
    dw 112
    dw 108
    dw 214
    dw 267
    dw 217
    dw 100
    dw 282
    dw 176
    dw 52
    dw 75
    dw 100
    dw 139
    dw 255
    dw 200
    dw 82
    dw 106
    dw 101
    dw 197
    dw 204
    dw 180
    dw 116
    dw 145
    dw 155
    dw 185
    dw 179
    dw 152
    dw 789
    dw 2115
    dw 1668
    dw 1063
    dw 1372
    dw 1816
    dw 2520
    dw 1671
    dw 1772
    dw 641
    dw 756
    dw 1030
    dw 775
    dw 784
    dw 952
    dw 886
    dw 783
    dw 1114
    dw 100
    dw 223
    dw 176
    dw 104
    dw 151
    dw 239
    dw 170
    dw 297
    dw 177
    dw 25
    dw 33
    dw 41
    dw 3
    dw 1
    dw 3
    dw 42
    dw 59
    dw 37
    dw 1
    dw 13
    dw 3
    dw 77
    dw 130
    dw 100
    dw 5
    dw 1
    dw 9
    dw 0
    dw 0
    dw 0
    dw 0
    dw 0
    dw 0
    dw 0
    dw 0
    dw 0
    dw 0
    dw 0

reset_opl:
    ; Don't inherit feedback, waveforms or rhythm state from other programs.
    call silence_opl
    mov ax,2001h
    call opl_write
    push ds
    pop es
    mov di,opl
    mov cx,128
    xor ax,ax
    rep stosw
    mov si,raw
    mov cx,117
.reset:
    lodsb
    call opl_write
    loop .reset
    mov si,carriers
    mov cx,9
    xor bx,bx
    mov ah,3fh
.mute:
    lodsb
    mov bl,al
    mov [opl+bx],ah
    call opl_write
    loop .mute
    ret

%include "hardware.inc"
carriers db 043h,044h,045h,04bh,04ch,04dh,053h,054h,055h
raw db 020h,021h,022h,023h,024h,025h,028h,029h,02ah,02bh,02ch,02dh,030h,031h,032h,033h
    db 034h,035h,040h,041h,042h,043h,044h,045h,048h,049h,04ah,04bh,04ch,04dh,050h,051h
    db 052h,053h,054h,055h,060h,061h,062h,063h,064h,065h,068h,069h,06ah,06bh,06ch,06dh
    db 070h,071h,072h,073h,074h,075h,080h,081h,082h,083h,084h,085h,088h,089h,08ah,08bh
    db 08ch,08dh,090h,091h,092h,093h,094h,095h,0a0h,0a1h,0a2h,0a3h,0a4h,0a5h,0a6h,0a7h
    db 0a8h,0b0h,0b1h,0b2h,0b3h,0b4h,0b5h,0b6h,0b7h,0b8h,0c0h,0c1h,0c2h,0c3h,0c4h,0c5h
    db 0c6h,0c7h,0c8h,0e0h,0e1h,0e2h,0e3h,0e4h,0e5h,0e8h,0e9h,0eah,0ebh,0ech,0edh,0f0h
    db 0f1h,0f2h,0f3h,0f4h,0f5h,001h,004h,008h,0bdh
setup_bytes dw 0
            db 4,0f5h,20h,0f6h,0,0f7h,0,0f8h,0
filename db 'MUSIC.XTG',0
art_name db 'SHOW.DAT',0
title db 'THE NINTH LIGHT / V8 CAL  -  New CGA / Golden Spiral',13,10
      db 'Loading MUSIC.XTG and SHOW.DAT ...    Esc stops playback.',13,10,'$'
report db 13,10,'V8 CAL / CARILLON',13,10,'WRITES=$'
lateness db ' MAX_GROUP_LATE_PIT=$'
code db ' EXIT=$'
visual_count db ' VISITS=$'
scene_count db ' SCENES=$'
frame_count db 13,10,'FRAMES=$'
fx_count db ' EFFECTS=$'
roll_count db ' LIGHTS=$'
slow_count db ' SKIP=$'
sc_count db ' RIVER=$'
vl_label db ' FIR=$'
w_label db ' PRISM=$'
blend_count db 13,10,'CUTS=$'
messages dw normal,failed,aborted,ram,late,chip,art_error,sb_failure
sb_failure db '$'
normal db 13,10,'$'
failed db 13,10,'Cannot read MUSIC.XTG or invalid stream.',13,10,'$'
aborted db 13,10,'Playback stopped.',13,10,'$'
ram db 13,10,'Not enough free conventional memory.',13,10,'$'
late db 13,10,'Group deadline missed.',13,10,'$'
chip db 13,10,'No AdLib at 388h.',13,10,'$'
art_error db 13,10,'Cannot read SHOW.DAT or invalid SOLS header.',13,10,'$'
status dw 0
saved db 0
setup_done db 0
music_seg dw 0
show_seg dw 0
show_bytes dd 0
remain dd 0
left dd 0
deadline dw 0
worst dw 0
writes dd 0
visits dd 0
poll db 0
twentieths dw 0
fraction db 7
next_frame dd LEAD + FRAME - 1

; 8088, SB 1.x at 220h, DMA1, IRQ7. The PC must dedicate these to the player.
sb_label      db 13,10,'SB_TRIGGERS=$'
sb_irq_label  db ' SB_IRQ=$'
sb_count      dw 0
sb_done       dw 0
sb_group      dw -1             ; group zero is AXC1's setup
sb_next       dw sb_table
sb_page       db 0
sb_old_mask   db 0
sb_old_vector dd 0
sb_active     db 0

; Write AL to DSP. Bound all waits so an absent board cannot hang the player.
sb_out:
    push cx
    mov dx,[xt_output]
    mov ah,al
    mov cx,512
.busy:
    in al,dx
    test al,80h
    jz .ready
    loop .busy
    mov byte [cs:xt_dsp_busy],1
    stc
    pop cx
    ret
.ready:
    mov al,ah
    out dx,al
    pop cx
    clc
    ret

sb_open:
    push si
    push di
    push es
    ; Bank is already contiguous on a physical DMA page.
    ; Relocate once while the IRQ is still disabled.
    mov ax,[frost_a]
    mov [studio_segment],ax
    mov bx,[studio_table]
    mov [studio_gate],bx
    mov bx,[studio_table+2]
    mov [studio_goal],bx
    mov cl,12
    mov dx,ax
    shr ax,cl
    mov [sb_page],al
    mov cl,4
    shl dx,cl
    mov [dma_start],dx
    mov si,sb_table+2
    mov cx,sb_hits
.adjust:
    add [si],dx
    add si,6
    loop .adjust
    ; Reset, allow >3us high, then require the AA acknowledgement.
    mov dx,[xt_reset]
    mov al,1
    out dx,al
    mov cx,12
    call pit_delay
    xor al,al
    out dx,al
    mov dx,[cs:xt_ack]
    mov cx,2048
.poll:
    in al,dx
    test al,80h
    jnz .read
    loop .poll
.error:
    stc
    jmp short .return
.read:
    mov dx,[xt_input]
    in al,dx
    cmp al,0aah
    jne .error
    cmp byte [bal_keep],0
    jne .skip_mix
    call duo_mix_open
    jc .error
.skip_mix:
    mov al,40h
    call sb_out
    jc .error
    mov al,165
    call sb_out
    jc .error
    mov al,0d1h
    call sb_out
    jc .error
    mov al,[xt_int]
    mov ah,35h
    int 21h
    mov [sb_old_vector],bx
    mov [sb_old_vector+2],es
    mov dx,sb_irq
    mov al,[cs:xt_int]
    mov ah,25h
    int 21h
    in al,21h
    mov [sb_old_mask],al
    and al,[xt_mask]
    out 21h,al
    mov byte [sb_active],1
    clc
.return:
    pop es
    pop di
    pop si
    ret

sb_start:
    ; BX -> [group, bank offset, byte count minus one]. Reserve CX, SI, DI.
    mov ax,[sb_done]
    cmp ax,[sb_count]
    jne .error
    inc ax
    cmp ax,[studio_goal]
    jb .ready
    inc word [studio_misses]
    stc
    ret
.ready:
    pushf
    cli
    mov al,5
    out 0ah,al                  ; mask channel 1
    out 0ch,al                  ; reset byte flip-flop
    mov al,49h                  ; single transfer, RAM -> device
    out 0bh,al
    mov al,[sb_page]
    out 83h,al
    mov ax,[bx+2]
    out 02h,al
    mov al,ah
    out 02h,al
    mov ax,[bx+4]
    out 03h,al
    mov al,ah
    out 03h,al
    mov al,1
    out 0ah,al                  ; unmask channel 1
    popf
    mov al,14h                  ; 8-bit unsigned single-cycle PCM
    call sb_out
    jc .error
    mov al,[bx+4]
    call sb_out
    jc .error
    mov al,[bx+5]
    call sb_out
    jc .error
    mov ax,[bx+2]
    sub ax,[dma_start]
    cmp ax,AXZ_BANK
    jb .single
    inc word [doubles]
.single:
    inc word [sb_count]
    add word [sb_next],6
    clc
    ret
.error:
    stc
    ret

sb_irq:
    push ax
    push dx
    mov dx,[cs:xt_ack]
    in al,dx                    ; ack DSP's 8-bit interrupt
    inc word [cs:sb_done]
    mov al,20h
    out 20h,al                  ; master PIC EOI
    pop dx
    pop ax
    iret

sb_close:
    cmp byte [sb_active],0
    je .return
    mov al,0d0h                 ; pause any unfinished block on Esc
    call sb_out
    mov al,0d3h                 ; speaker off
    call sb_out
    mov al,5
    out 0ah,al
    call xt_measure
    mov dx,[cs:xt_ack]
    in al,dx
    mov al,[sb_old_mask]
    out 21h,al
    push ds
    lds dx,[sb_old_vector]
    mov al,[cs:xt_int]
    mov ah,25h
    int 21h
    pop ds
    cmp byte [status],0
    jne .return
    cmp byte [bal_mode],'T'
    je .return
    cmp word [sb_count],sb_hits
    jne .bad
    cmp word [sb_done],sb_hits
    je .return
.bad:
    mov byte [status],7
.return:
    ret

sb_hits equ 791
sb_table: incbin "hits.bin"
section .bss
dictionary resw 64
opl resb 256
section .text
%include "light_visuals.inc"

%include "studio_mix.inc"

; DS=ES. SI and DI descend from their last valid bytes. BP is the size
; of an optional uncompressed prefix. AH holds the following PCM sample.
gp_expand_bank:
    std
    mov ah,80h
    xor ch,ch
.next:
    lea dx,[si+1]
    lea bx,[di+1]
    cmp dx,bp
    ja .packet
    jb .error
    cmp bx,bp
    jne .error
    clc
    ret
.error:
    stc
    ret
.packet:
    lodsb
    mov cl,al
    and cl,63
    inc cl
    dec dx
    and al,0c0h
    jz .check
    sub dx,cx
    jc .error
    cmp dx,bp
    jb .error
.check:
    ; DX and BX become the unread and unwritten prefix lengths.
    sub bx,cx
    jc .error
    cmp al,80h
    jb .compare
    sub bx,cx
    jc .error
    cmp al,0c0h
    jb .compare
    sub bx,cx
    jc .error
    sub bx,cx
    jc .error
.compare:
    cmp bx,dx
    jb .error
    cmp al,80h
    je .pairs
    ja .quads
    or al,al
    jz .silence
    rep movsb
    mov ah,[di+1]
    jmp .next
.silence:
    mov ax,8080h
    rep stosb
    jmp .next
.pairs:
    lodsb
    mov bl,al
    and al,15
    sub al,8
    add ah,al
    mov al,ah
    stosb
    mov al,bl
%rep 4
    shr al,1
%endrep
    sub al,8
    add al,ah
    mov ah,al
    stosb
    loop .pairs
    jmp .next
.quads:
    lodsb
    mov bl,al
%rep 4
    mov al,bl
    and al,3
    sub al,2
    add ah,al
    mov al,ah
    stosb
    shr bl,1
    shr bl,1
%endrep
    loop .quads
    jmp .next

%include "xt_sound.inc"
%include "duo_mixer.inc"
%include "duo_balance.inc"
section .text
db 'SBF1', 165
dd FROST_FILE
