; EasyDAW's first chip: the song's reverb. app/chips.cpp has the same in C (reverb_run), bit for bit. 24 kHz, stereo in, 16 lines, half of them moving slowly. 1.0 = 1 << 22.
; Two of them, a song each (mode song: one rings on under the next), a 64 KB ring each in the on-chip shared RAM. Data RAM, at 0 and 0xc4: 0 asked,
; 4 in, 8 out (8 slots of 64 samples each), 12 ring, 16 done, 20 damping, 24 head (bytes), 28 and 32 the two LFOs, 0x24 the lines (where read, where
; written, gain x 4096: 16 bits each), 0x84 the one-poles; v, for both, at 0x188.
        .macro  mul v, c, more, by      ; v = v c / 4096 (more 2: / 16384), signed (biased by 1 << 28 while shifted)
        add     r7, \v, r10
        ldi     r8, 0
        .irp    b,0,1,2,3,4,5,6,7,8,9,10,11
        qbbc    1f, \c, \b
        add     r8, r8, r7
1:      lsr     r8, r8, 1
        .endr
        .if     \more
        lsr     r8, r8, \more
        .endif
        lsl     r7, \c, \by
        sub     \v, r8, r7
        .endm
        .macro  six v                   ; r8 = 0.6016 v
        add     r7, \v, r10
        lsr     r8, r7, 1
        lsr     r9, r7, 4
        add     r8, r8, r9
        lsr     r9, r7, 5
        add     r8, r8, r9
        lsr     r9, r7, 7
        add     r8, r8, r9
        sub     r8, r8, r11
        .endm
        .set    at, 0
        .text
        .global _start
_start: ldi     r0, 0
        ldi     r10.w0, 0
        ldi     r10.w2, 0x1000          ; 1 << 28
        ldi     r11.w0, 0
        ldi     r11.w2, 0x09a0          ; 0.6015625 of it
wait:   ldi     r7, 0xc4                ; r0: one, then the other
        sub     r0, r7, r0
        lbbo    &r1, r0, 0, 24          ; r1 asked r2 in r3 out r4 ring r5 done r6 damping
        qbeq    wait, r1, r5
        and     r7, r5, 7               ; the slot
        lsl     r7, r7, 9
        add     r2, r2, r7
        add     r3, r3, r7
        ldi     r5, 64
        lbbo    &r1, r0, 24, 4
        lbbo    &r26, r0, 28, 8
one:    lbbo    &r14, r2, 0, 8
        add     r2, r2, 8
        .macro  dif x, len
        ldi     r25, at + 4 * \len
        add     r25, r25, r1
        mov     r25, r25.w0
        lbbo    &r23, r4, r25, 4        ; t
        six     r23
        add     \x, \x, r8              ; u
        ldi     r25, at
        add     r25, r25, r1
        mov     r25, r25.w0
        sbbo    &\x, r4, r25, 4
        six     \x
        sub     \x, r23, r8
        .set    at, at + 4 * \len + 4
        .endm
        dif     r14, 74
        dif     r14, 105
        dif     r14, 146
        dif     r14, 198
        dif     r15, 67
        dif     r15, 113
        dif     r15, 137
        dif     r15, 211
        .macro  slow l, d, rate         ; a triangle, 0 to 20 samples in 4096ths
        ldi     r7.w0, \rate & 0xffff
        ldi     r7.w2, \rate >> 16
        add     \l, \l, r7
        mov     r7, \l\().w2
        qbbc    1f, r7, 15
        ldi     r8, 0xffff
        xor     r7, r7, r8
1:      lsl     \d, r7, 1
        lsr     r7, r7, 1
        add     \d, \d, r7
        .endm
        slow    r26, r16, 129000
        slow    r27, r17, 104000
        ldi     r12, 0
        ldi     r13, 0
        ldi     r18, 0
        add     r19, r0, 0x24
line:   lbbo    &r20, r19, 0, 6         ; r20.w0 read at, r20.w2 written at, r21.w0 gain
        add     r25, r20.w0, r1
        mov     r25, r25.w0
        qbbs    moving, r18, 0
        lbbo    &r22, r4, r25, 4
        jmp     damp
moving: mov     r24, r16
        qbbc    2f, r18, 1
        mov     r24, r17
2:      qbbc    3f, r18, 2
        ldi     r7.w0, 81920 & 0xffff
        ldi     r7.w2, 81920 >> 16
        sub     r24, r7, r24
3:      lsr     r7, r24, 12
        lsl     r7, r7, 2
        sub     r25, r25, r7
        mov     r25, r25.w0
        lbbo    &r22, r4, r25, 4
        sub     r25, r25, 4
        mov     r25, r25.w0
        lbbo    &r23, r4, r25, 4
        sub     r23, r23, r22
        ldi     r7, 4095
        and     r24, r24, r7
        mul     r23, r24, 0, 16
        add     r22, r22, r23
damp:   ldi     r9, 0x84
        lsl     r7, r18, 2
        add     r9, r9, r7
        lbbo    &r23, r0, r9, 4
        sub     r22, r22, r23
        mul     r22, r6, 0, 16
        add     r22, r22, r23
        sbbo    &r22, r0, r9, 4
        mul     r22, r21.w0, 2, 14
        lsl     r7, r18, 2
        ldi     r9, 0x188
        sbbo    &r22, r9, r7, 4
        qbbc    4f, r18, 1
        rsb     r22, r22, 0
4:      qbbs    5f, r18, 0
        add     r12, r12, r22
        jmp     6f
5:      add     r13, r13, r22
6:      add     r19, r19, 6
        add     r18, r18, 1
        qbeq    7f, r18, 16
        jmp     line
7:      sbbo    &r12, r3, 0, 8
        add     r3, r3, 8
; the 16-point Hadamard: eight apart, then each half
        .macro  fly a, b
        add     r7, \a, \b
        sub     \b, \a, \b
        mov     \a, r7
        .endm
        .macro  eight
        fly     r16, r17
        fly     r18, r19
        fly     r20, r21
        fly     r22, r23
        fly     r16, r18
        fly     r17, r19
        fly     r20, r22
        fly     r21, r23
        fly     r16, r20
        fly     r17, r21
        fly     r18, r22
        fly     r19, r23
        .endm
        ldi     r9, 0x188
        ldi     r25, 0x1a8
half:   lbbo    &r16, r9, 0, 16
        lbbo    &r20, r25, 0, 16
        fly     r16, r20
        fly     r17, r21
        fly     r18, r22
        fly     r19, r23
        sbbo    &r16, r9, 0, 16
        sbbo    &r20, r25, 0, 16
        add     r9, r9, 16
        add     r25, r25, 16
        ldi     r7, 0x1a8
        qbne    half, r9, r7
        ldi     r24, 0x188              ; v
        add     r25, r0, 0x26
eights: lbbo    &r16, r24, 0, 32
        eight
        .macro  put s, x, k
        add     r7, \s, \x
        lbbo    &r8, r25, 6 * \k, 2
        add     r9, r8.w0, r1
        mov     r9, r9.w0
        sbbo    &r7, r4, r9, 4
        .endm
        put     r16, r14, 0
        put     r17, r15, 1
        put     r18, r14, 2
        put     r19, r15, 3
        put     r20, r14, 4
        put     r21, r15, 5
        put     r22, r14, 6
        put     r23, r15, 7
        ldi     r7, 0x1a8
        qbeq    next, r24, r7
        mov     r24, r7
        add     r25, r25, 48
        jmp     eights
next:   sub     r1, r1, 4
        mov     r1, r1.w0
        sub     r5, r5, 1
        qbeq    done, r5, 0
        jmp     one
done:   sbbo    &r1, r0, 24, 4
        sbbo    &r26, r0, 28, 8
        sub     r3, r3, 4
        lbbo    &r9, r3, 0, 4           ; (a read: the writes before it have landed)
        lbbo    &r9, r0, 16, 4
        add     r9, r9, 1
        sbbo    &r9, r0, 16, 4
        jmp     wait
