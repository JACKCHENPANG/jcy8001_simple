.syntax unified
.cpu cortex-m3
.thumb

.global Reset_Handler
.type Reset_Handler, %function

Reset_Handler:
    /* Copy .data */
    ldr r0, =_sidata
    ldr r1, =_sdata
    ldr r2, =_edata
    movs r3, #0
    b CopyCheck
CopyLoop:
    ldr r4, [r0, r3]
    str r4, [r1, r3]
    adds r3, #4
CopyCheck:
    adds r4, r1, r3
    cmp r4, r2
    bcc CopyLoop

    /* Zero .bss */
    ldr r2, =_sbss
    ldr r4, =_ebss
    movs r3, #0
    b BssCheck
BssLoop:
    str r3, [r2]
    adds r2, #4
BssCheck:
    cmp r2, r4
    bcc BssLoop

    bl SystemInit
    bl main
InfLoop:
    b InfLoop

.size Reset_Handler, .-Reset_Handler

.section .text.SystemInit
.weak SystemInit
SystemInit:
    bx lr
