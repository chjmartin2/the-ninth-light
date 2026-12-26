; Rising double helix in the night sky.
helix:
    inc word [vl_count]
    cmp word [first_view],0
    je .start
    mov word [first_view],0
.start:
    ; Once the lights lock into place, draw only new rays. Otherwise
    ; erasing the stationary strands would cut the star on active scans.
    cmp word [parked],0
    je .move
    jmp swirl_resume
.move:
    mov word [row],0
    mov ax,[v_local]
    shl ax,1
    shl ax,1
    ; Brake smoothly, then hold the last bearing for the tree.
    cmp ax,4*120
    jb .spin
    mov ax,[v_local]
    cmp ax,144
    jb .brake
    mov ax,144
.brake:
    sub ax,120
    shl ax,1
    add ax,4*120
.spin:
    mov [angle],ax
    mov ax,[v_local]
    sub ax,92
    jnc .dissolve
    xor ax,ax
.dissolve:
    shl ax,1
    shl ax,1
    mov [beads],ax
    mov ax,[v_local]
    add ax,19
    cmp ax,116
    jb .growing
    mov ax,116
.growing:
    mov bx,84
    mov cl,3
    mul cl
    shr ax,1
    shr ax,1
    sub bx,ax
    jns .ok
    xor bx,bx
.ok:
    shl bx,1
    ; Starting with the first star, retire the five crown rows.
    ; They are beneath the star, which now stays on even mid-update.
    cmp word [v_local],96
    jb .limit
    mov bx,10
.limit:
    mov [limit],bx
    mov word [points],0
    again spiral
limit dw 0
; Compute displacement outside blanking. Hold equal rows, skip the dark
; rows at the top. For each visible row queue only the spans that move.
; On the last seven rows at the tip the photographic star is repainted
; after the helix just as in Noel.
spiral:
    mov si,[row]
    mov bx,[points]
    mov di,[swirl_stop]
    or si,si
    jnz .cont
    mov di,swirl
.cont:
    mov bp,8
.loop:
    cmp si,[limit]
    jb .dark
    mov dx,bx
    mov bx,[angle]
    add word [angle],8
    xor bh,bh
    mov al,[sine+bx]
    mov bx,si
    shr bx,1
    imul bl
    mov cl,6
    sar ax,cl
    and ax,0fffeh
    mov bx,dx
    mov dx,[firlines+si]
    sub dx,2
    add dx,ax
    cmp word [previous],0
    jne .first
    cmp word [beads],0
    jne .refresh
    cmp dx,[erase_list+bx]
    je .advance
.refresh:
    mov cx,[erase_list+bx]
    mov [di],cx
    mov cx,[erase_list+bx+2]
    mov [di+2],cx
    jmp short .draw
.first:
    mov word [di],0
.draw:
    mov [di+4],dx
    mov [erase_list+bx],dx
    sub dx,ax
    sub dx,ax
    mov [di+6],dx
    mov [erase_list+bx+2],dx
    mov [di+8],si
    add di,10
    jmp short .advance
.dark:
    add word [angle],8
    mov word [erase_list+bx],0
    mov word [erase_list+bx+2],0
.advance:
    add si,2
    add bx,4
    cmp si,170
    je .queue
    dec bp
    jz .queue
    jmp .loop
.queue:
    mov [row],si
    mov [points],bx
    mov [swirl_stop],di
    cmp si,170
    je .finished
    again spiral
.finished:
    cmp di,swirl
    je .end
    mov word [swirl_head],swirl
    again swirl_emit
.end:
    jmp swirl_resume.end
; All 850 bytes fit in the unused bitmap-mode scatter queue.
swirl equ patches
swirl_stop dw 0
swirl_head dw 0
; Write both fields in graphics mode. The double braid grows from
; precisely the original path and ends on a small luminous star.
swirl_emit:
    mov bx,[swirl_head]
    mov bp,5
.loop:
    mov di,[bx]
    or di,di
    jz .past
    xor ax,ax
    xor dx,dx
    call braid
    mov di,[bx+2]
    call braid
; From the crown downwards, remove the filament between the lamps.
.past:
    mov si,[bx+8]
    mov di,[bx+4]
    cmp si,[beads]
    jae .solid
    shr si,1
    cmp byte [lamps+si],0
    je .gap
    mov ax,00d00h
    mov dx,000e8h
    test si,4
    jnz .warm
    mov ah,00fh
.warm:
    call braid
    mov di,[bx+6]
    mov ax,00f00h
    mov dx,000f8h
    test si,4
    jnz .white
    mov ah,00ch
.white:
    call braid
    jmp short .next
.gap:
    xor ax,ax
    xor dx,dx
    call braid
    mov di,[bx+6]
    call braid
    jmp short .next
.solid:
    mov ax,0ed0ch
    mov dx,0c0edh
    test si,8
    jnz .amber
    mov ah,0ffh
    mov al,08h
    mov dx,080deh
.amber:
    call braid
    mov di,[bx+6]
    mov ax,0ed01h
    mov dx,010edh
    test si,16
    jnz .champagne
    mov ax,0ff08h
    mov dx,080deh
.champagne:
    call braid
.next:
    add bx,10
    cmp bx,[swirl_stop]
    jae swirl_resume
    dec bp
    jz .slice
    jmp .loop
.slice:
    mov [swirl_head],bx
    again swirl_emit
braid:
    shr di,1
    mov [es:di],ax
    mov [es:di+2],dx
    mov [es:di+8192],ax
    mov [es:di+8194],dx
    ret

beads dw 0
gilt_ready dw 0
lit_row dw 0
ray_radius dw 0
spoke dw 0
parked dw 0
swirl_resume:
.end:
    mov word [previous],0
    cmp word [v_local],96
    jae .crown
    jmp prepare_gilt
.crown:
    ; The center is the photograph's top light at x=320, y=12.
    mov ax,[v_local]
    cmp ax,144
    jb .turn
    mov word [parked],1
.turn:
    sub ax,143
    jnc .grow
    xor ax,ax
.grow:
    mul al
    shr ax,1
    shr ax,1
    add ax,5
    cmp ax,39
    jbe .size
    mov ax,39
.size:
    mov [ray_radius],ax
    mov word [spoke],0
    again rays
rays:
    mov bx,[spoke]
    mov di,6*80+40
    mov ax,80
    mul bx
    mov bp,ax
    mov ax,0ffffh
    mov dx,0ffffh
    cmp bx,2
    jb .hot
    mov ax,0ededh
    mov dx,0dedeh
    cmp bx,10
    jb .hot
    mov ax,0acedh
    mov dx,0ded4h
.hot:
    ; Equatorial streak, two thin diagonal rays and long vertical ray.
    mov si,di
    sub di,bx
    add si,bx
    mov [es:di-1],al
    mov [es:di+8191],al
    mov [es:si],dh
    mov [es:si+8192],dh
    mov cx,bx
    add di,bp
    add si,bp
    call facets
    cmp cx,6
    ja .south
    shl bp,1
    sub si,bp
    sub di,bp
    call facets
    mov di,6*80+39
    shr bp,1
    sub di,bp
    mov ax,0e80fh
    cmp cx,3
    ja .north
    mov ax,0ffffh
.north:
    mov [es:di],ax
    mov [es:di+8192],ax
.south:
    mov di,6*80+39
    add di,bp
    mov ax,0e80dh
    cmp cx,3
    ja .tail
    mov ax,0ffffh
.tail:
    mov [es:di],ax
    mov [es:di+8192],ax
    cmp bx,2
    jae .step
    mov word [es:di-2],0ed0ch
    mov word [es:di+8190],0ed0ch
    mov word [es:di+2],0c0deh
    mov word [es:di+8194],0c0deh
.step:
    inc bx
    mov [spoke],bx
    cmp bx,[ray_radius]
    jae .end
    again rays
.end:
    ; Broaden the core as the rays reach the edges.
    mov word [spoke],0
    again aureole
aureole:
    mov bx,[spoke]
    mov ax,[ray_radius]
    shr ax,1
    shr ax,1
    sub ax,bx
    jbe .end
    mov cx,ax
    mov ax,80
    mul bx
    mov di,6*80+40
    add di,ax
    call .fan
    cmp bx,6
    ja .next
    sub di,ax
    sub di,ax
    call .fan
.next:
    inc word [spoke]
    again aureole
.end:
    jmp prepare_gilt
.fan:
    push ax
    push di
    push cx
    sub di,cx
    shl cx,1
    mov ax,0ffffh
    cmp bx,3
    jb .core
    mov ax,0ededh
.core:
    mov [es:di+8192],ax
    stosw
    sub cx,2
    jnz .core
    pop cx
    pop di
    pop ax
    ret
facets:
    mov [es:di-1],ah
    mov [es:di+8191],ah
    mov [es:si],dl
    mov [es:si+8192],dl
    ret

; Build two rows per visit to the spiral in a retired snow-crystal bank.
; The stored photograph, sky, village, star and scroll band remain intact.
prepare_gilt:
    mov word [quota],2
gilt_copy:
    mov di,[gilt_ready]
    cmp di,16000
    jb .start
    jmp done
.start:
    mov es,[slots+8]
    mov ds,[slots+14]
    mov si,di
    mov cx,80
    rep movsw
    push cs
    pop ds
    mov [gilt_ready],di
    mov ax,di
    mov cl,160
    div cl
    sub al,7
    cmp al,85
    jae gilt_more
    cmp al,5
    jb gilt_more
    xor ah,ah
    mov [center],ax
    mov si,ax
    sub di,80
    xor cx,cx
    mov cl,[cone+si]
    sub di,cx
    inc di
    mov [row],di
    mov [points],cx
    again gilt_shade
gilt_shade:
    mov es,[slots+8]
    mov bx,dim_table
    mov di,[row]
    mov cx,[points]
    mov bp,16
.next:
    mov al,[es:di]
    xlat
    mov [es:di],al
    add di,2
    dec cx
    jz .finish
    dec bp
    jnz .next
    mov [row],di
    mov [points],cx
    again gilt_shade
.finish:
    mov si,[center]
    cmp byte [lamps+si],0
    je gilt_more
    call sockets
    mov word [es:di],0edeh
    mov word [es:di+2],0eddh
    mov word [es:bx-2],0fdeh
    mov word [es:bx],0fddh
gilt_more:
    dec word [quota]
    jz .out
    again gilt_copy
.out:
    jmp done

; Return the left/right pair on this same turn of the final spiral.
sockets:
    xor ax,ax
    mov al,[strand+si]
    shl si,1
    mov di,[firlines+si]
    mov bx,di
    sub di,ax
    add bx,ax
    add bx,2
    ret

; Run hot lights down the helix, with the original branches following.
; The 80-column writes all use the retrace queue or a short MOVSW burst.
illuminate:
    mov ax,[v_local]
    sub ax,2
    ja .go
    jmp done
.go:
    mov bx,ax
    shl ax,1
    add ax,bx
    mov [limit],ax
    again light_lamps
light_lamps:
    mov si,[cursor]
    cmp si,85
    jae restore_fir
    cmp si,[limit]
    jae restore_fir
    inc word [cursor]
    cmp byte [lamps+si],0
    je .more
    call sockets
    mov ax,0ef48h
    call beam_word
    add di,2
    mov ax,0fddh
    call beam_word
    mov di,bx
    mov ax,0ef48h
    call beam_word
    sub di,2
    mov ax,0fdeh
    call beam_word
.more:
    again light_lamps
restore_fir:
    mov si,[get_ptr]
    cmp si,[put_ptr]
    je .empty
    mov word [v_job],restore_fir
    jmp drain
.empty:
    mov si,[lit_row]
    cmp si,85
    jae .done
    mov ax,si
    add ax,12
    cmp ax,[limit]
    jae .out
    long_blank
    mov si,[lit_row]
    xor cx,cx
    mov cl,[cone+si]
    shl si,1
    mov di,[firlines+si]
    add di,2
    sub di,cx
    mov si,di
    mov ds,[slots+14]
    rep movsw
    push cs
    pop ds
.skip:
    inc word [lit_row]
    again restore_fir
.done:
    jmp tree
.out:
    jmp done


cone:
 db 8,8,8,8,10,10,10,10,12,12,12,12,14,14,14,14
 db 16,16,16,16,18,18,18,18,20,20,20,20,22,22,22,22
 db 24,24,24,24,26,26,26,26,28,28,28,28,30,30,30,30
 db 32,32,32,32,34,34,34,34,36,36,36,36,38,38,38,38
 db 40,40,40,40,42,42,42,42,44,44,44,44,46,46,46,46
 db 48,48,48,48,50

strand:
 db 0,0,0,0,0,2,2,2,2,2,2,2,2,0,0,2
 db 4,6,8,10,10,12,12,12,12,12,10,8,6,4,0,2
 db 6,8,12,14,16,16,18,18,18,16,14,12,8,4,0,6
 db 10,14,18,22,26,26,28,28,28,26,22,18,12,6,0,4
 db 12,18,22,28,30,32,34,34,32,30,26,20,14,6,0,8
 db 16,24,30,36,40

lamps:
 db 0,0,0,0,0,0,1,0,1,0,1,0,1,0,1,0
 db 1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0
 db 1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0
 db 1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0
 db 1,0,1,0,1,0,1,0,1,0,1,0,1,0,1,0
 db 1,0,1,0,1

dim_table:
 db 0,0,0,1,0,4,0,8,0,1,2,3,4,5,6,7
 db 0,0,0,1,0,4,0,8,0,1,2,3,4,5,6,7
 db 0,0,0,1,0,4,0,8,0,1,2,3,4,5,6,7
 db 16,16,16,17,16,20,16,24,16,17,18,19,20,21,22,23
 db 0,0,0,1,0,4,0,8,0,1,2,3,4,5,6,7
 db 64,64,64,65,64,68,64,72,64,65,66,67,68,69,70,71
 db 0,0,0,1,0,4,0,8,0,1,2,3,4,5,6,7
 db 128,128,128,129,128,132,128,136,128,129,130,131,132,133,134,135
 db 0,0,0,1,0,4,0,8,0,1,2,3,4,5,6,7
 db 16,16,16,17,16,20,16,24,16,17,18,19,20,21,22,23
 db 32,32,32,33,32,36,32,40,32,33,34,35,36,37,38,39
 db 48,48,48,49,48,52,48,56,48,49,50,51,52,53,54,55
 db 64,64,64,65,64,68,64,72,64,65,66,67,68,69,70,71
 db 80,80,80,81,80,84,80,88,80,81,82,83,84,85,86,87
 db 96,96,96,97,96,100,96,104,96,97,98,99,100,101,102,103
 db 112,112,112,113,112,116,112,120,112,113,114,115,116,117,118,119
