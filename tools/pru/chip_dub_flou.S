; EasyDAW's second chip: DUB (a gliding delay into a tape) and FLOU (the blur of the three voices), twice: a song each (mode song). app/chips.cpp has the same
; in C (dub_run, blur_run), bit for bit. 24 kHz, 1.0 = 1 << 22. Each has 8 slots of 64 samples, in and out, worked through
; as long as fewer are done than asked.
; FLOU, data RAM 0x60 + 28 x voice (0-2, the other song's 3-5): 0 asked, 4 in, 8 out, 12 its ring (64 KB, main RAM), 16 done, 20 head (bytes),
; 24 its low-pass.
; DUB, data RAM, at 0 and 0x30: 0 asked, 4 in (L, R a sample), 8 out, 12 the delay's ring (131072 frames of L, R and the first again, main RAM),
; 16 done, 20 the curve (257 words), 24 the tape's ring (512 frames and the first again), 28 write (frames), 0x20 the four
; one-poles; 0x108 (the other's 0x178) + 28 x (slot & 3): 0 delay (16.16, less a base), 4 its step, 8 tape delay, 12 its step, 16 feedback and tone, 20 wet and cut
; (12 bits each, 16 apart), 24 how many frames before the delay's time it is heard (this queue's own lateness) and, 16 on, 2 less that base in 32768ths
        .macro  mul v, c            ; v = v c / 4096, signed (biased by 1 << 28 while shifted)
        add     r7, \v, r10
        ldi     r8, 0
        .irp    b,0,1,2,3,4,5,6,7,8,9,10,11
        qbbc    1f, \c, \b
        add     r8, r8, r7
1:      lsr     r8, r8, 1
        .endr
        lsl     r7, \c, 16
        sub     \v, r8, r7
        .endm
        .macro  between a, b, c         ; a += (b - a) c
        sub     \b, \b, \a
        mul     \b, \c
        add     \a, \a, \b
        .endm
        .text
        .global _start
_start: ldi     r0, 0
        ldi     r10.w0, 0
        ldi     r10.w2, 0x1000          ; 1 << 28
wait:   ldi     r7, 0x30                ; r0: one DUB, then the other
        sub     r0, r7, r0
        lbbo    &r1, r0, 0, 32          ; r1 asked r2 in r3 out r4 ring r5 done r6 curve r7 tape r8 write
        qbeq    voices, r1, r5
        jmp     dub
voices: ldi     r11, 0x60
voice:  lbbo    &r1, r11, 0, 28         ; r1 asked r2 in r3 out r4 ring r5 done r6 head r7 low
        qbne    blur, r1, r5
2:      add     r11, r11, 28
        ldi     r1, 0x108
        qbne    voice, r11, r1
        jmp     wait
        .macro  part v, d               ; r8 = 0.62109375 d
        add     r7, \d, r10
        lsr     r8, r7, 1
        lsr     r9, r7, 3
        add     r8, r8, r9
        lsr     r9, r7, 8
        sub     r8, r8, r9
        sub     r8, r8, r13
        .endm
        .set    at, 0
blur:   and     r8, r5, 7               ; the slot
        lsl     r8, r8, 8
        add     r2, r2, r8
        add     r3, r3, r8
        mov     r5, r6
        mov     r6, r7
        ldi     r12, 64
        ldi     r13.w0, 0
        ldi     r13.w2, 0x09f0          ; 0.62109375 of 1 << 28
        ldi     r14.w0, 0
        ldi     r14.w2, 0x09a0          ; 0.6015625 of it
        ldi     r15, 901                ; 0.22
soft:   lbbo    &r16, r2, 0, 4
        add     r2, r2, 4
        ldi     r9, 4 * (563 + 977 + 1427 + 2011 + 4 + 3001)
        add     r9, r9, r5
        mov     r9, r9.w0
        lbbo    &r17, r4, r9, 4
        sub     r17, r17, r6
        mul     r17, r15
        add     r6, r6, r17
        add     r7, r6, r10
        lsr     r8, r7, 1
        lsr     r9, r7, 4
        add     r8, r8, r9
        lsr     r9, r7, 5
        add     r8, r8, r9
        lsr     r9, r7, 7
        add     r8, r8, r9
        sub     r8, r8, r14
        add     r16, r16, r8
        .irp    len,563,977,1427,2011
        ldi     r9, at + 4 * \len
        add     r9, r9, r5
        mov     r9, r9.w0
        lbbo    &r17, r4, r9, 4
        part    r16, r17
        add     r16, r16, r8
        ldi     r9, at
        add     r9, r9, r5
        mov     r9, r9.w0
        sbbo    &r16, r4, r9, 4
        part    r17, r16
        sub     r16, r17, r8
        .set    at, at + 4 * \len + 4
        .endr
        ldi     r9, at
        add     r9, r9, r5
        mov     r9, r9.w0
        sbbo    &r16, r4, r9, 4
        sbbo    &r16, r3, 0, 4
        add     r3, r3, 4
        sub     r5, r5, 4
        mov     r5, r5.w0
        sub     r12, r12, 1
        qbeq    3f, r12, 0
        jmp     soft
3:      sbbo    &r5, r11, 20, 8
        sub     r3, r3, 4
        lbbo    &r9, r3, 0, 4           ; (a read: the writes before it have landed)
        lbbo    &r9, r11, 16, 4
        add     r9, r9, 1
        sbbo    &r9, r11, 16, 4
        jmp     2b
dub:    mov     r12, r8                 ; r12 write
        and     r9, r5, 7               ; the slot
        lsl     r8, r9, 9
        add     r2, r2, r8
        add     r3, r3, r8
        mov     r5, r7                  ; r5 tape
        and     r9, r9, 3               ; what it is played with: 28 bytes a slot
        lsl     r8, r9, 5
        lsl     r9, r9, 2
        sub     r9, r8, r9
        ldi     r8, 0x108
        qbeq    1f, r0, 0
        ldi     r8, 0x178
1:      add     r9, r9, r8
        lbbo    &r13, r9, 0, 28         ; r13 delay r14 step r15 tape delay r16 step r17 feedback, tone r18 wet, cut r19 early
        ldi     r11.b0, 64
        mov     r11.b1, r19.b2          ; (2 less the base: 65536 less it, 32768ths)
        mov     r11.w2, r19.w0          ; (how early; the samples left below it)
        lbbo    &r26, r0, 0x20, 16      ; r26 r27 the delay's one-poles, r28 r29 the tape's
one:
        rsb     r19, r13, 0             ; -(delay): the frame before the exact time, and how far from it to the next
        lsr     r1, r19, 4
        ldi     r7, 4095
        and     r1, r1, r7
        lsl     r9, r11.b1, 15
        add     r9, r9, r12
        add     r9, r9, r19.w2
        clr     r9, r9, 17              ; (round the ring: under twice its 131072)
        lsl     r9, r9, 3
        lbbo    &r20, r4, r9, 8         ; r20 r21 the earlier, r22 r23 the later (a frame on; the ring has one more, its first)
        add     r9, r9, 8
        lbbo    &r22, r4, r9, 8
        between r20, r22, r1
        between r21, r23, r1
        mov     r22, r20                ; the tone, the feedback, the input: written
        mov     r23, r21
        lsl     r9, r11.b1, 15          ; what is heard: as far on as it comes out late
        add     r9, r9, r12
        add     r9, r9, r19.w2
        add     r9, r9, r11.w2
        clr     r9, r9, 17
        lsl     r9, r9, 3
        lbbo    &r20, r4, r9, 8
        add     r9, r9, 8
        lbbo    &r24, r4, r9, 8
        between r20, r24, r1
        between r21, r25, r1
        sub     r22, r22, r26
        mul     r22, r17.w2
        add     r26, r26, r22
        sub     r23, r23, r27
        mul     r23, r17.w2
        add     r27, r27, r23
        lbbo    &r24, r2, 0, 8
        add     r2, r2, 8
        mov     r22, r26
        mul     r22, r17.w0
        add     r22, r22, r24
        mov     r23, r27
        mul     r23, r17.w0
        add     r23, r23, r25
        lsl     r9, r12, 3
        sbbo    &r22, r4, r9, 8
        qbne    2f, r12, 0
        ldi     r9.w0, 0
        ldi     r9.w2, 16               ; 131072 frames on
        sbbo    &r22, r4, r9, 8
2:      .macro  curve v                 ; wet, through the curve
        mul     \v, r18.w0
        ldi     r8.w0, 0
        ldi     r8.w2, 0x80             ; + 2.0
        add     \v, \v, r8
        qbbc    3f, \v, 31
        ldi     \v, 0
3:      ldi     r8.w0, 0xffff
        ldi     r8.w2, 0xff
        min     \v, \v, r8
        lsr     r9, \v, 16
        lsl     r9, r9, 2
        lbbo    &r24, r6, r9, 8
        lsr     r1, \v, 4
        ldi     r8, 4095
        and     r1, r1, r8
        between r24, r25, r1
        mov     \v, r24
        .endm
        curve   r20
        curve   r21
        ldi     r8, 511
        and     r9, r12, r8
        lsl     r9, r9, 3
        sbbo    &r20, r5, r9, 8
        qbne    4f, r9, 0
        ldi     r9, 4096
        sbbo    &r20, r5, r9, 8
4:      ldi     r9, 0
        rsb     r19, r15, 0
        lsr     r1, r19, 4
        ldi     r7, 4095
        and     r1, r1, r7
        add     r9, r12, r19.w2
        ldi     r8, 511
        and     r9, r9, r8
        lsl     r9, r9, 3
        add     r9, r9, r5
        lbbo    &r20, r9, 0, 16
        between r20, r22, r1
        between r21, r23, r1
        sub     r20, r20, r28
        mul     r20, r18.w2
        add     r28, r28, r20
        sub     r21, r21, r29
        mul     r21, r18.w2
        add     r29, r29, r21
        sbbo    &r28, r3, 0, 8
        add     r3, r3, 8
        add     r12, r12, 1
        clr     r12, r12, 17
        add     r13, r13, r14
        add     r15, r15, r16
        sub     r11.b0, r11.b0, 1
        qbeq    done, r11.b0, 0
        jmp     one
done:   sbbo    &r12, r0, 28, 4
        sbbo    &r26, r0, 0x20, 16
        sub     r3, r3, 4
        lbbo    &r9, r3, 0, 4           ; (a read: the writes before it have landed)
        lbbo    &r9, r0, 16, 4
        add     r9, r9, 1
        sbbo    &r9, r0, 16, 4
        jmp     voices
