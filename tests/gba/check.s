    .syntax unified
    .cpu arm7tdmi
    .arm
    .text
    b start
    .org 0xa0
    .ascii "GLANCE CHECK"
    .ascii "GCHK00"
    .byte 0x96
    .org 0xc0

start:
    mov r9, #0x06000000
    mov r10, #0x04000000
    mov r11, #0x0e000000
    add r12, r10, #0x130
    mov r0, #0x80
    strh r0, [r10]
    ldrb r0, [r11]
    cmp r0, #0x47
    ldrbeq r7, [r11, #1]
    movne r7, #0
    strbne r7, [r11, #2]
    strbne r7, [r11, #3]
    mov r0, #0x47
    strb r0, [r11]
    add r7, r7, #1
    and r7, r7, #255
    strb r7, [r11, #1]
    mov r7, r7, lsl #10
    adr r0, background
    mov r1, r9
next_run:
    ldrh r2, [r0], #2
    cmp r2, #0
    beq show
    ldrh r3, [r0], #2
fill:
    strh r3, [r1], #2
    subs r2, r2, #1
    bne fill
    b next_run
show:
    ldr r0, =0x403
    strh r0, [r10]
    mov r8, #0
poll:
    ldrh r5, [r12]
    mvn r5, r5
    mov r5, r5, lsl #22
    movs r5, r5, lsr #22
    strbne r5, [r11, #2]
    movne r0, r5, lsr #8
    strbne r0, [r11, #3]
    orr r5, r5, r7
    tst r8, #32
    orrne r5, r5, #0x40000
    add r8, r8, #1
    adr r0, lamps
    mov r6, #19
next_lamp:
    ldr r2, [r0], #4
    tst r5, #1
    ldrne r3, =0x4f6b
    ldreq r3, =0x3545
    mov r5, r5, lsr #1
    mov r4, #6
lamp_row:
    mov r1, #12
lamp_pixel:
    strh r3, [r2], #2
    subs r1, r1, #1
    bne lamp_pixel
    add r2, r2, #456
    subs r4, r4, #1
    bne lamp_row
    subs r6, r6, #1
    bne next_lamp
wait_visible:
    ldrh r0, [r10, #6]
    cmp r0, #160
    bhs wait_visible
wait_blank:
    ldrh r0, [r10, #6]
    cmp r0, #160
    blo wait_blank
    b poll

    .ltorg
    .balign 4
    .asciz "SRAM_V110"
    .balign 4
lamps:
    .incbin "lamps.bin"
background:
    .incbin "background.bin"
