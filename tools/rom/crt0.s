@ Start-up code for the rebuilt ROM (see tools/rom/rom.ld).
@
@ The original ROM is kept whole as a data blob at 0x08000000 (blob.s); its
@ first word is replaced by a branch here. This follows the original crt0 at
@ 0x080000c8: set the IRQ and system stacks, point the BIOS IRQ vector at the
@ handler, and call AgbMain (looping if it ever returns).

    .syntax unified
    .arm

    .section .rom_entry, "ax"
    .global _rom_entry
_rom_entry:
    b       _start

    .section .crt0, "ax"
    .global _start
_start:
    mov     r0, #0x12               @ IRQ mode
    msr     cpsr_fc, r0
    ldr     sp, =0x03007fa0
    mov     r0, #0x1f               @ system mode
    msr     cpsr_fc, r0
    ldr     sp, =0x03007da0
    ldr     r1, =0x03007ffc         @ BIOS IRQ vector
    ldr     r0, =irq_entry
    str     r0, [r1]
    ldr     r1, =AgbMain
    mov     lr, pc
    bx      r1
    b       _start

@ The BIOS jumps here in ARM state, in IRQ mode, with r0-r3, r12 and lr
@ pushed on the IRQ stack. The original handler (IWRAM 0x03002898) switched to
@ system mode around each interrupt's handler; this stub does the same for
@ the whole C++ IrqHandler(), so the handlers run on the system stack.
    .global irq_entry
irq_entry:
    mrs     r0, spsr
    push    {r0, lr}                @ the interrupted code's CPSR and return
    mov     r0, #0x9f               @ system mode, IRQs masked
    msr     cpsr_c, r0
    push    {lr}
    ldr     r0, =_ZN4game10IrqHandlerEv
    mov     lr, pc
    bx      r0
    pop     {lr}
    mov     r0, #0x92               @ back to IRQ mode
    msr     cpsr_c, r0
    pop     {r0, lr}
    msr     spsr_cxsf, r0
    bx      lr

    .pool
