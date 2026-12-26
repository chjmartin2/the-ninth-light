; Frost for the 8088. Pointers are computed once, before installing IRQ handlers.
; Only the primary sample area and four mix slots need a single DMA page.
; The photo addresses in v_table remain relative to show_seg.
axz_allocate:
    mov ax,cs
    add ax,FROST_PROGRAM/16
    jc .bad
    mov [music_seg],ax
    add ax,((AXZ_MUSIC+15)/16)+5
    jc .bad
    mov [show_seg],ax
    mov si,4096
    xor bx,bx
.flags:
    mov dx,[show_seg]
    add dx,[frost_offsets+bx]
    xor cx,cx
.photo:
    mov ax,dx
    and ax,4095
    ; sb_open relocates the hits to the physical low 16 address bits.
    ; Only pad to the next page if the entire source and all four slots
    ; cannot fit before the present DMA page ends.
    cmp ax,4096-STUDIO_END/16
    ja .boundary
    xor ax,ax
    jmp short .consider
.boundary:
    neg ax
    and ax,4095
.consider:
    cmp ax,si
    jae .skip
    mov si,ax
    mov di,bx
    mov bp,cx
.skip:
    add dx,1000
    inc cx
    cmp cx,10
    jb .photo
    add bx,2
    cmp bx,8
    jb .flags
    mov ax,[show_seg]
    add ax,FROST_PARAS
    jc .bad
    add ax,si
    jc .bad
    cmp ax,[2]
    ja .bad
    mov dx,[show_seg]
    xor bx,bx
    xor cx,cx
    call frost_group
    add dx,si
    mov [frost_a],dx
    add dx,STUDIO_END/16
    xor di,6
    mov bp,9
    call frost_group
    ; Patch each scene once from its immutable index. Images reused in
    ; later scenes share the same page, with no extra work per frame.
    mov di,v_table+2
    mov si,frost_scene_ids
    mov cx,17
    xor ax,ax
.scene:
    lodsb
    mov bx,ax
    mov ax,[frost_photos+bx]
    mov [di],ax
    xor ah,ah
    add di,14
    loop .scene
    clc
    ret
.bad:
    stc
    ret

frost_group:
    cmp cx,bp
    jae .sound
    mov ax,dx
    sub ax,[show_seg]
    mov [frost_photos+bx],ax
    add dx,1000
    inc cx
    add bx,2
    jmp short frost_group
.sound:
    test di,2
    jz .next
    mov [frost_b],dx
    add dx,FROST_B_PARAS
.next:
    test di,4
    jz .done
    mov [frost_c],dx
    add dx,FROST_C_PARAS
.done:
    ret

frost_offsets dw 0,FROST_B_PARAS,FROST_C_PARAS,FROST_B_PARAS+FROST_C_PARAS
frost_a dw 0
frost_b dw 0
frost_c dw 0
frost_photos times 9 dw 0
frost_handle dw 0
frost_scene_ids db FROST_SCENES
frost_sizes dw FROST_SIZES
frost_header db FROST_HEADER
frost_bank_table:
    dw frost_a,GP_FIRST,AXZ_BANK,GP_PREFIX_A
    dw frost_b,GP_SECOND,GP_SIZE_B,GP_PREFIX_B
    dw frost_c,FROST_PACK_C,FROST_SIZE_C,FROST_PREFIX_C

; DOS file reads never overlap a music byte or cross a segment.
; Use the first 16 KiB of A as compressed photo scratch, then read
; each compressed PCM bank directly into its final segment.
frost_show:
    mov dx,art_name
    mov ax,3d00h
    int 21h
    jc .fail
    mov [frost_handle],ax
    mov bx,ax
    xor cx,cx
    xor dx,dx
    mov ax,4202h
    int 21h
    jc .close_bad
    cmp dx,FROST_FILE >> 16
    jne .close_bad
    cmp ax,FROST_FILE & 0ffffh
    jne .close_bad
    mov [show_bytes],ax
    mov [show_bytes+2],dx
    xor dx,dx
    xor cx,cx
    mov ax,4200h
    int 21h
    jc .close_bad
    mov ax,[frost_a]
    mov cx,16
    call frost_read
    jc .close_bad
    mov es,[frost_a]
    xor di,di
    mov si,frost_header
    mov cx,8
    cld
    repe cmpsw
    jne .close_bad
    xor bp,bp
.image:
    mov cx,[frost_sizes+bp]
    mov ax,[frost_a]
    call frost_read
    jc .close_bad
    mov ax,[show_seg]
    add ax,[frost_photos+bp]
    mov es,ax
    mov cx,[frost_sizes+bp]
    push ds
    mov ds,[frost_a]
    call frost_photo_decode
    pop ds
    jc .close_bad
    add bp,2
    cmp bp,18
    jb .image
    mov bp,frost_bank_table
.bank:
    mov si,[bp]
    mov ax,[si]
    mov cx,[bp+2]
    call frost_read
    jc .close_bad
    mov si,[bp]
    mov es,[si]
    mov si,[bp+2]
    dec si
    mov di,[bp+4]
    dec di
    push bp
    push ds
    push es
    pop ds
    mov bp,[bp+6]              ; BP defaults to SS = CS, even with DS in the bank
    call gp_expand_bank
    cld
    pop ds
    pop bp
    jc .close_bad
    add bp,8
    cmp bp,frost_bank_table+24
    jb .bank
    mov bx,[frost_handle]
    mov ah,3eh
    int 21h
    ret
.close_bad:
    mov bx,[frost_handle]
    mov ah,3eh
    int 21h
.fail:
    stc
    ret

frost_read:
    mov bx,[frost_handle]
    push ds
    mov ds,ax
    xor dx,dx
    mov ah,3fh
    int 21h
    pop ds
    jc .bad
    cmp ax,cx
    jne .bad
    clc
    ret
.bad:
    stc
    ret

%include "frost_photo.inc"
