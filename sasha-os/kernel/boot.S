.section .multiboot
.align 8
.global mb2_header_start
mb2_header_start:
.long 0xE85250D6
.long 0
.long mb2_header_end - mb2_header_start
.long -(0xE85250D6 + (mb2_header_end - mb2_header_start))
/* Request a 1024x768x32 framebuffer from the bootloader. */
.short 5
.short 0
.long 20
.long 1024
.long 768
.long 32
.long 0
.short 0
.short 0
.long 8
mb2_header_end:

.section .text
.global _start
.type _start, @function
_start:
    cli
    mov $stack_top, %esp
    push %ebx
    push %eax
    call kernel_main
1:
    hlt
    jmp 1b

.section .bss
.align 16
stack_bottom:
.skip 16384
stack_top:
