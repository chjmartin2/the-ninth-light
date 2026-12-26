; Masked deltas of the user's 12 full poses. Transition i replaces just
; the cells which differ from i-1. The first pose is on the moon plate.
; Never apply an out-of-order delta when a note or sample consumes time.
pose_left dw 0
pose_bank dw 0
pose_total dw 0
pose_label db ' MOTION=$'
recital:
    inc word [v_roll_count]
    mov bx,[v_local]
    xor ax,ax
    mov al,[pose_at+bx]
    cmp ax,[previous]
    jne .step
    jmp unfold
.step:
    mov ax,[previous]
    inc ax
    cmp ax,12
    jb .keep
    xor ax,ax
.keep:
    mov [previous],ax
    shl ax,1
    mov bx,ax
    mov si,[delta_slot+bx]
    mov ax,[slots+si]
    mov [pose_bank],ax
    mov ax,[delta_start+bx]
    mov [stream],ax
    mov ax,[delta_length+bx]
    mov [pose_left],ax
    again pose_draw
pose_draw:
    mov cx,[pose_left]
    cmp cx,[burst_cap]
    jbe .tail
    mov cx,[burst_cap]
.tail:
    mov bx,48
    sub bx,cx
    mov ax,bx
    shl bx,1
    add bx,ax
    add bx,pose_ready.stores
    mov [pose_jump],bx
    mov [pose_words],cx
    mov word [v_job],pose_wait
    jmp short pose_ready
pose_jump dw 0
pose_words dw 0
pose_wait:
    mov bx,[pose_jump]
    mov cx,[pose_words]
pose_ready:
    long_blank
    mov si,[stream]
.sync:
    mov ds,[pose_bank]
    jmp bx
.stores:
%rep 48
    lodsw
    xchg di,ax
    movsw
%endrep
%if ($-.stores) != 3*48
    %error "pianist patch stride"
%endif
.complete:
    sti
    push cs
    pop ds
    mov [stream],si
    sub [pose_left],cx
    jz .finish
    again pose_draw
.finish:
    inc word [pose_total]
    mov cx,[previous]
    mov ax,1
    shl ax,cl
    or [poses_seen],ax
    jmp unfold
