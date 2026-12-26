beam_miss dw 0
beam_bulk dw 0
beam_fallback dw 0
beam_text db 13,10,'POLL_TIMEOUT=$'
bulk_text db ' BURSTS=$'
fallback_text db ' NO_LOCK=$'
%macro long_blank 0
    call beam_claim
    jnc %%ok
    jmp background
%%ok:
%endmacro
; Short probe group per music slice. Keep drawing bounded if the bit
; cannot be sampled on this board. Recheck on every burst to recover.
grant_wait dw 0
grant_late db 0
late_by_shot times 19 dw 0
wide_work times 19 dw 0
late_heading db 13,10,'Unsynced jobs by scene (hex)',13,10,'$'
work_heading db 13,10,'Live 40-column updates by scene (hex)',13,10,'$'
; Normal video geometry throughout. All deadlines and phase deltas are
; in PIT2 counts. The music scheduler is never disciplined by video.
probe_flags dw 0
sync_ok dw 0
edge_ok dw 0
clock_ok dw 0
free_live dw 0
renewals dw 0
burst_cap dw 36
clock_phase dw 0
anchored db 0
anchor_tick dw -80
hold_count dw 0
sample_pit dw 0
active_pit dw 0
candidate db 0
pending_phase dw 0
pending_tick dw 0
act_group dw 0
act_valid db 0
wait_tick dw 0
sampling db 0
low_pit dw 0
low_group dw 0
low_valid db 0
blocked db 0
rate dw 0
rate_fraction db 0
rate_accum db 0
fit_start dw 0
fit_error dw 0
fit_high dw 0
fit_next dw 0
rate_fits dw 0
max_age dw 0
cut_count dw 0
dropped dw 0
relocks dw 0
rate_label db ' RATE=$'
age_label db ' AGE=$'
cut_label db ' SAFE=$'
drop_label db ' SKIPFX=$'
relock_label db ' BACK=$'
pen_text db 13,10,'REF=$'
sync_text db ' VSYNC=$'
edge_text db ' EDGE=$'
raw_text db ' CAP=$'
probe_text db ' SIGNALS=$'
free_text db ' FREE=$'
clock_text db ' PIT=$'
hold_text db ' HLD=$'

; Main probes and idle probes share observation state only. An idle
; probe always returns CF set with IF enabled. Preserve BX,CX,SI,DI.
beam_claim:
    cli
    call pit_read
    mov [sample_pit],ax
    sub ax,[deadline]
    neg ax
    add ax,[clock_phase]
    jns .phase
    add ax,19912
    jns .phase
    add ax,19912
.phase:
    mov dx,[twentieths]
    sub dx,[anchor_tick]
    cmp byte [sampling],0
    jne .sample
    cmp dx,6
    jae .sample
    cmp ax,760
    jb .sample
    cmp ax,2144              ; 2600 - six scanlines of 76 PIT counts
    jb .fresh
    cmp ax,2600
    jae .sample
    ; A CRTC-only pan can use the old window. Exclude pending VRAM.
    cmp word [v_job],glass_pan
    jne .sample
    cmp word [put_ptr],patches
    jne .sample
.fresh:
    inc word [clock_ok]
    jmp .ok
.sample:
    push bx
    mov bx,ax
    mov dx,03dah
    in al,dx
    cmp al,0ffh
    je .test
    test al,8
    jz .normal
    ; A high can only use the most recent real low. Consume that
    ; observation once. Stuck high cannot grant a stream of jobs.
    cmp byte [low_valid],0
    je .deny
    mov byte [low_valid],0
    mov ax,[sb_group]
    sub ax,[low_group]
    cmp ax,1
    ja .deny
    mov ax,[low_pit]
    sub ax,[sample_pit]
    cmp ax,1350
    jae .deny
    in al,dx
    cmp al,0ffh
    je .deny
    test al,8
    jz .deny
    or byte [probe_flags],8
    mov byte [act_valid],0
    pop bx
    cmp byte [sampling],0
    jne .later
    inc word [sync_ok]
    jmp .ok
.normal:
    or byte [probe_flags],4
    mov byte [low_valid],1
    test al,1
    mov ax,[sample_pit]
    mov [low_pit],ax
    mov ax,[sb_group]
    mov [low_group],ax
    jnz .test
    in al,dx
    test al,1
    jnz .test
    in al,dx
    test al,1
    jnz .test
    mov ax,[sample_pit]
    mov [active_pit],ax
    mov ax,[sb_group]
    mov [act_group],ax
    mov byte [act_valid],1
    or byte [probe_flags],16
    jmp .deny
.test:
    cmp byte [act_valid],0
    je .deny
    mov ax,[sb_group]
    sub ax,[act_group]
    cmp ax,1
    ja .invalid
    mov ax,[active_pit]
    sub ax,[sample_pit]
    cmp ax,1360
    jae .invalid
    push cx
    mov cx,4
.triple:
    in al,dx
    and al,1
    mov ah,al
    in al,dx
    and al,1
    add ah,al
    in al,dx
    and al,1
    add ah,al
    cmp ah,2
    jb .brief
    loop .triple
    pop cx
    mov byte [act_valid],0
    ; Signed discrepancy between the predicted and measured start of
    ; blank. Comparing two candidates never alters the running clock.
    mov ax,[active_pit]
    sub ax,[sample_pit]
    shr ax,1
    sub bx,ax
    cmp bx,9956
    jl .signed
    sub bx,19912
.signed:
    mov dx,[twentieths]
    sub dx,[anchor_tick]
    cmp dx,12
    ja .stale
    mov ax,bx
    add ax,880
    cmp ax,1760
    ja .invalid
    jmp short .commit
.stale:
    cmp byte [candidate],0
    je .propose
    mov ax,[twentieths]
    sub ax,[pending_tick]
    ; Allow a second clean bracket across a complete 126 ms dropout
    ; and the next busy music group. Still require phase agreement.
    cmp ax,12
    ja .propose
    mov ax,bx
    sub ax,[pending_phase]
    add ax,1000
    cmp ax,2000
    jbe .restart
    sub ax,19912
    cmp ax,2000
    jbe .restart
    add ax,39824
    cmp ax,2000
    jbe .restart
.propose:
    mov byte [candidate],1
    mov [pending_phase],bx
    mov ax,[twentieths]
    mov [pending_tick],ax
    pop bx
    jmp .later
.restart:
    cmp byte [anchored],0
    je .first
    inc word [relocks]
.restart_fit:
    cmp dx,28
    jbe .commit
.first:
    mov ax,[twentieths]
    mov [fit_start],ax
    mov [fit_next],ax
    mov [fit_error],bx
    mov word [fit_high],0
    test bx,bx
    jns .commit
    dec word [fit_high]
.commit:
    mov ax,[twentieths]
    mov [anchor_tick],ax
    mov byte [anchored],1
    mov byte [candidate],0
    inc word [renewals]
    mov byte [cal_kind],0
    or byte [probe_flags],32
    ; Apply the measured offset once, including on a background probe.
    sub [clock_phase],bx
    jns .positive
    add word [clock_phase],19912
.positive:
    cmp word [clock_phase],19912
    jb .fit
    sub word [clock_phase],19912
.fit:
    ; Integrate actual phase movement (predicted plus residual) from
    ; the first bracket. Only a longer outage discards the fit history.
    sub [fit_error],bx
    sbb word [fit_high],0
    test bx,bx
    jns .time
    inc word [fit_high]
.time:
    sub ax,[fit_next]
    cmp ax,256
    jb .record
    mov ax,[twentieths]
    mov [fit_next],ax
    sub ax,[fit_start]
    mov bx,ax
    ; Signed 24-bit sum shifted left eight. Clamp implausible rates
    ; before IDIV, including any run of spurious status transitions.
    mov dx,[fit_error+1]
    mov ax,dx
    add ax,1024
    cmp ax,2048
    ja .reset
    push dx
    shl dx,1
    jns .mag
    neg dx
.mag:
    ; Include the possible carry from doubling the low half of DX:AX.
    ; For example +32896 * 256 / 257 would trap on an 8088.
    inc dx
    cmp dx,bx
    pop dx
    jae .reset
    mov ah,[fit_error]
    xor al,al
    idiv bx
    ; Mode changes can bias a short estimate by a fraction of a line.
    ; For rates close to the observed Vendex offset (8.56 lines/sec),
    ; use the measured 32.53 PIT counts per tick. Support either sign.
    ; A shared oscillator likewise needs no fractional correction.
    cmp ax,-512
    jl .minus
    cmp ax,512
    jg .plus
    xor ax,ax
    jmp short .store
.minus:
    cmp ax,-30*256
    jg .store
    cmp ax,-35*256
    jl .store
    mov ax,-8328
    jmp short .store
.plus:
    cmp ax,30*256
    jl .store
    cmp ax,35*256
    jg .store
    mov ax,8328
.store:
    cmp ax,45*256
    jg .reset
    cmp ax,-45*256
    jl .reset
    mov [rate_fraction],al
    mov al,ah
    cbw
    mov [rate],ax
    inc word [rate_fits]
    jmp short .record
.reset:
    mov ax,[twentieths]
    mov [fit_start],ax
    mov word [fit_error],0
    mov word [fit_high],0
    mov word [rate_fits],0
.record:
    pop bx
    mov byte [grant_late],0
    mov word [grant_wait],0
    cmp byte [sampling],0
    jne .later
    inc word [edge_ok]
    jmp .ok
.brief:
    pop cx
.invalid:
    mov byte [act_valid],0
.deny:
    mov ax,bx
    pop bx
    cmp byte [sampling],0
    jne .later
    cmp byte [anchored],0
    je .timeout
    mov dx,[twentieths]
    sub dx,[anchor_tick]
    cmp dx,[max_age]
    jbe .age
    mov [max_age],dx
.age:
    cmp dx,12
    ja .old
    sub ax,925
    cmp ax,2144-925
    jae .later
    jmp short .timer
.old:
    ; Continue sampling during every holdover. When calibration is
    ; missing, cap the interval at one second. Never run free.
    cmp dx,20
    jbe .narrow
    cmp word [rate_fits],0
    je .timeout
    cmp dx,3250
    ja .timeout
.narrow:
    ; A long sequence of width changes can move the start of display
    ; even at matched oscillator rates. Keep more room at both ends.
    sub ax,1060
    cmp dx,1400
    jb .small
    sub ax,1760-1060
    cmp ax,950
    jmp short .test_window
.small:
    cmp dx,60
    ja .extended
    cmp ax,2144-1060
    jmp short .test_window
.extended:
    ; During sustained loss keep enough time for a full piano delta.
    cmp ax,2510-1060
.test_window:
    jae .later
    inc word [hold_count]
.timer:
    inc word [clock_ok]
    jmp short .ok
.later:
    sti
    stc
    ret
.timeout:
    ; A live job stays pending until timing returns or its cue ends.
    ; Only mode controls may time out. enter blanks before transfer.
    cmp word [reveal],0
    je .pause
    cmp byte [grant_late],0
    jne .cut
    cmp word [grant_wait],0
    jne .waiting
    mov dx,[twentieths]
    mov [wait_tick],dx
.waiting:
    inc word [grant_wait]
    mov dx,[twentieths]
    sub dx,[wait_tick]
    cmp dx,2
    jb .later
    mov byte [grant_late],1
    inc word [beam_miss]
.cut:
    inc word [cut_count]
    jmp short .count
.pause:
    mov byte [blocked],1
    jmp short .later
.ok:
    mov byte [grant_late],0
    mov byte [blocked],0
.count:
    mov word [grant_wait],0
    inc word [beam_bulk]
    clc
    ret

vendex_report:
    mov dx,work_heading
    mov si,wide_work
    call .column
    mov dx,late_heading
    mov si,late_by_shot
.column:
    mov ah,9
    int 21h
    mov cx,19
.next:
    push cx
    lodsw
    push si
    call hex_word
    mov dl,' '
    mov ah,2
    int 21h
    pop si
    pop cx
    cmp cx,10
    jne .carry
    push cx
    mov dl,13
    mov ah,2
    int 21h
    mov dl,10
    int 21h
    pop cx
.carry:
    loop .next
    ret

; Decode an eligible plate while the display bus is busy. Keep the visual
; continuation separate from the decoder's bounded, resumable token slice.
background:
    cmp byte [blocked],0
    je .photos
    call cal_slice
    cmp byte [blocked],0
    je .out
    cmp word [shot],22
    jb .photos
    cmp word [shot],24
    ja .photos
    cmp word [prepared],32000
    jae .photos
    push word [v_job]
    mov word [quota],2
    call precompute
    jmp short .restore
.photos:
    cmp word [v_job],expand_slice
    je .out
    mov bx,[unfold_job]
    cmp bx,90
    jae .out
    mov ax,[shot]
    cmp ax,[load_list+bx]
    jb .out
    push word [v_job]
    cmp word [u_read],0
    jne .more
    call unfold
    jmp short .restore
.more:
    mov word [u_steps],1
    call expand_slice
.restore:
    pop word [v_job]
.out:
    stc
    ret

; Sparse changes are assembled in normal RAM. Keep offsets paired with
; their values (including old-pixel restores). No display memory reads.
section .bss
patches resw 2*448
section .text
put_ptr dw patches
get_ptr dw patches
beam_word:
    push bx
    mov bx,[cs:put_ptr]
    mov [cs:bx],di
    mov [cs:bx+2],ax
    add bx,4
    mov [cs:put_ptr],bx
    pop bx
    ret
beam_stos:
    call beam_word
    add di,2
    ret
beam_move:
    push ax
    lodsw
    call beam_stos
    pop ax
    ret
beam_copy:
    call beam_move
    loop beam_copy
    ret
beam_fill:
    call beam_stos
    loop beam_fill
    ret

visual_step:
    mov bx,[shot]
    cmp bx,river_shot
    je .test_cut
    cmp byte [blocked],0
    je .ordinary
    cmp bx,last_shot
    jae .ordinary
    cmp word [reveal],0
    jne .ordinary
.test_cut:
    cmp ax,[starts+bx+2]
    jb .ordinary
    cmp byte [blocked],0
    je .retire
    inc word [dropped]
.retire:
    mov byte [blocked],0
    mov word [v_job],0
    mov word [get_ptr],patches
    mov word [put_ptr],patches
.ordinary:
    mov si,[get_ptr]
    cmp si,[put_ptr]
    je .render
    cmp word [put_ptr],patches+4*384
    jae drain
    cmp word [v_job],0
    je drain
    ; Bulk jobs require an empty queue. Otherwise fill while the beam
    ; is active, draining early if a retrace is already available.
    mov dx,[v_job]
    cmp dx,meter_fall
    je drain
    cmp dx,meter_draw
    je drain
    mov dx,03dah
    push ax
    in al,dx
    cmp al,0ffh
    je .ignore
    and al,9
    cmp al,9
    pop ax
    je drain
    jmp short .render
.ignore:
    pop ax
.render:
    call draw_step
    sti
    jc .ret
    cmp word [put_ptr],patches
    je .ret
    stc
.ret:
    ret
drain:
    mov cx,[put_ptr]
    sub cx,si
    shr cx,1
    shr cx,1
    cmp cx,[burst_cap]
    jbe .ready
    mov cx,[burst_cap]
.ready:
    mov bx,48                 ; table length, NOT the burst limit
    sub bx,cx
    mov ax,bx
    shl bx,1
    add bx,ax
    add bx,.stores
    long_blank
    jmp bx
.stores:
%rep 48
    lodsw
    xchg di,ax
    movsw
%endrep
%if ($-.stores) != 3*48
    %error "scatter stride"
%endif
.complete:
    sti
    mov [get_ptr],si
    cmp si,[put_ptr]
    jb .more
    mov word [get_ptr],patches
    mov word [put_ptr],patches
.more:
    stc
    ret

last_tile equ erase_list
last_glints equ bal_lut
last_window times 8 db 255
last_wave times 19 db 127
iv_prior dw -1
last_phase dw -1
tile_pos dw 0
tile_base dw 0
glass_count dw 0
glass_old dw 0
glass_edge dw 0
glass_full dw 0
glass_shift dw 0
; Explicit deadlines for all banks reused by the real-time player.
ready_at dw 0,0,0,10,30,0,40,0,50,60,70,0,80,0,70,0,0,0,90
stale dw 0
cache_late dw 0
stale_text db 13,10,'PHOTO_LATE=$'
cache_text db ' ICE_LATE=$'
poses_seen dw 0
pose_text db ' POSES=$'
counts times 19 dw 0
frames_text db 13,10,'Animation updates by shot (hex)',13,10,'$'
show_counts:
    mov dx,frames_text
    mov si,counts
    jmp vendex_report.column
beam_init:
    mov ax,[unfold_job]
    cmp ax,[ready_at+bx]
    jb .late
    cmp ax,90
    jbe .ok
.late:
    inc word [stale]
.ok:
    cmp bx,26
    jne .start
    cmp word [prepared],32000
    je .start
    inc word [cache_late]
.start:
    mov word [last_phase],-1
    mov word [iv_prior],-1
    mov word [glass_count],0
    mov word [glass_full],1
    push es
    push cs
    pop es
    mov di,last_wave
    mov al,127
    mov cx,19
    rep stosb
    pop es
    ret

; V8 CAL. No deadline exists during calibration. Once playing, each
; retry is a single bounded call in spare time, never a wait for sync.
boot_text db ' BOOT=$'
fix_text db ' FIX=$'
latch_text db ' LP=$'
seen_text db ' RAW=$'
boot_ok dw 0
cal_fixed dw 0
cal_pen dw 0
cal_raw dw 0
cal_seen db 0
cal_active dw 0
cal_low dw 0
cal_arm db 0
cal_last dw 0
cal_tick dw 0
cal_kind db 0
cal_guess dw 0
cal_group dw 0
cal_width db 0
cal_start:
    mov bp,6
.round:
    call pit_read
    mov di,ax
    mov si,1800
.again:
    ; Break a fixed relationship between the polling loop and HBLANK.
    test si,3
    jnz .poll
    nop
    nop
    nop
.poll:
    call cal_probe
    jnc .retry
    ; AX = PIT2 count at the beginning of the lower border. Demand a
    ; second independent measurement a field later from the same source.
    cmp [cal_kind],bl
    jne .save
    mov cx,[cal_last]
    sub cx,ax
    sub cx,19912-320
    cmp cx,640
    jbe .found
.save:
    cmp bl,3
    jne .use
    ; A latch observation in this same blank must not replace a
    ; more accurate status timestamp waiting for its second field.
    cmp byte [cal_kind],0
    je .use
    mov cx,[cal_last]
    sub cx,ax
    add cx,1300
    cmp cx,2600
    jbe .retry
.use:
    mov [cal_last],ax
    mov [cal_kind],bl
.retry:
    call pit_read
    mov cx,di
    sub cx,ax
    cmp cx,48000
    jae .next
    dec si
    jnz .again
.next:
    dec bp
    jnz .round
    mov byte [cal_kind],0
    mov byte [cal_arm],0
    mov byte [cal_seen],0
    call pit_read
    mov [deadline],ax
    ret
.found:
    inc word [boot_ok]
    mov [cal_guess],ax
    call pit_read
    mov [deadline],ax
    jmp cal_install

; Skip a probe if the next score group is due. Both the visual
; scheduler and a denied queue can give us a slice. Discard partial
; observations spanning a gap, even when PIT2 has wrapped.
cal_slice:
    call pit_read
    sub ax,[deadline]
    cmp ax,IDLE
    jl .end
    mov ax,[sb_group]
    xchg ax,[cal_group]
    cmp ax,[sb_group]
    je .measure
    mov byte [cal_seen],0
    mov byte [cal_arm],0
.measure:
    call cal_probe
    jc cal_recover_entry
.end:
    ret
cal_recover_entry:
    jmp cal_recover

; Called only in time reserved for a visual slice. Preserve SI,DI,BP.
; Return CF with AX = estimated down-counter at scanline 200.
; Record raw evidence even if all qualified measurements fail.
cal_probe:
    call pit_read
    mov cx,ax
    mov dx,03dah
    in al,dx
    or [cal_raw],al
    test al,1
    jnz .high
    test al,8
    jnz .sync
    in al,dx
    test al,9
    jnz .pen
    mov [cal_active],cx
    mov byte [cal_seen],1
    jmp short .pen
.sync:
    mov bl,2
    mov bh,8
    jmp short .qualify
.high:
    mov bl,1
    mov bh,1
.qualify:
    cmp byte [cal_seen],0
    je .pen
    mov ax,[cal_active]
    sub ax,cx
    cmp ax,780
    jbe .fresh
    mov byte [cal_seen],0
    jmp short .pen
.fresh:
    ; Reject horizontal pulses. Test separated pairs over several lines.
    push cx
    mov cx,9
.sustain:
    in al,dx
    mov ah,al
    in al,dx
    or al,ah
    test al,bh
    jz .short
    loop .sustain
    pop cx
    mov ax,[cal_active]
    sub ax,cx
    shr ax,1
    add ax,cx
    mov byte [cal_arm],0
    cmp bl,2
    jne .edge
    add ax,24*76
.edge:
    mov byte [cal_seen],0
    stc
    ret
.short:
    pop cx
.pen:
    ; Independent position check with the actual displayed stride. R16
    ; must pass through the lower picture before reaching page 20h
    ; (10h with the 40-character clock). Ignore all hidden transfers.
    ; A floating, constant or absent light pen cannot provide a pair.
    cmp word [reveal],0
    jne .no
    mov byte [cal_width],0
    cmp word [shot],0
    je .read
    cmp word [wide_page],0
    jne .half
    cmp word [bank],0
    jne .read
.half:
    mov byte [cal_width],1
.read:
    call pit_read
    mov cx,ax
    mov dx,03dbh
    in al,dx
    inc dx
    in al,dx
    mov dl,0d4h
    mov al,16
    out dx,al
    inc dx
    in al,dx
    and al,63
    cmp byte [cal_width],0
    je .position
    shl al,1
.position:
    cmp al,32
    je .border
    sub al,22
    cmp al,7
    ja .outside
    mov [cal_low],cx
    mov byte [cal_arm],1
    jmp short .no
.outside:
    cmp al,10
    jb .no
    mov byte [cal_arm],0
.no:
    clc
    ret
.border:
    cmp byte [cal_arm],0
    je .no
    mov byte [cal_arm],0
    mov ax,[cal_low]
    sub ax,cx
    sub ax,550
    cmp ax,5300
    ja .no
    ; R16=32 covers addresses 8192..8447. Each 80 cells take
    ; two 76-count lines, with the second line repeating the first.
    mov ax,cx
    add ax,480
    mov bl,3
    cmp byte [cal_width],0
    je .ok
    add ax,204
    inc bl
.ok:
    stc
    ret

cal_recover:
    mov dx,ax
    sub dx,[deadline]
    jns .positive
    add dx,19912
    jns .positive
    add dx,19912
.positive:
    cmp dx,19912
    jb .ready
    sub dx,19912
.ready:
    ; Compare residuals against the running phase. Two distinct probes
    ; of one blank cannot be used as confirmation.
    mov cx,dx
    sub cx,[clock_phase]
    jns .residual
    add cx,19912
.residual:
    cmp [cal_kind],bl
    jne .save
    mov di,[twentieths]
    sub di,[cal_tick]
    cmp di,8
    ja .save
    cmp di,1
    ja .compare
    mov di,[cal_last]
    sub di,ax
    cmp di,16000
    jb .out
.compare:
    mov di,cx
    sub di,[cal_guess]
    add di,540
    cmp di,1080
    jbe .fix
    sub di,19912
    cmp di,1080
    jbe .fix
    add di,39824
    cmp di,1080
    jbe .fix
.save:
    mov [cal_guess],cx
    mov [cal_last],ax
    mov [cal_kind],bl
    mov ax,[twentieths]
    mov [cal_tick],ax
.out:
    ret
.fix:
    inc word [cal_fixed]
    cmp bl,3
    jb .timed
    inc word [cal_pen]
.timed:
    ; Use the same rate fitter as direct timing. Sampling mode will
    ; return without releasing a store or advancing a music deadline.
    mov bx,[clock_phase]
    sub bx,dx
    cmp bx,-9956
    jge .upper
    add bx,19912
.upper:
    cmp bx,9956
    jl .fit
    sub bx,19912
.fit:
    mov dx,[twentieths]
    sub dx,[anchor_tick]
    mov byte [sampling],1
    mov byte [blocked],0
    mov byte [act_valid],0
    mov byte [low_valid],0
    mov byte [cal_seen],0
    mov byte [cal_arm],0
    call .train
    mov byte [sampling],0
    ret
.train:
    push bx
    jmp beam_claim.restart_fit
cal_install:
    mov dx,[cal_guess]
    sub dx,ax
    cmp dx,19912
    jb .aligned
    add dx,19912
.aligned:
    mov [clock_phase],dx
    cmp bl,3
    jb .status
    inc word [cal_pen]
.status:
    mov byte [cal_kind],0
    mov byte [cal_seen],0
    mov byte [cal_arm],0
    mov word [anchor_tick],0
    mov byte [anchored],1
    inc word [renewals]
    ret
