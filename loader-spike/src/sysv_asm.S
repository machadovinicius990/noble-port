# G2 loader spike: System V entry stubs that cannot be written in C on a
# Windows target (clang refuses va_start inside sysv_abi functions).
#
# VSTUB name, nfixed, handler
#   Entry point called by the Android library with the System V convention.
#   Saves the six integer argument registers and xmm0-7 into a register save
#   area, builds a System V va_list whose gp_offset skips the fixed
#   arguments, and calls   handler(uint64_t* gp, sysv_va* va)   (sysv_abi).
#   The handler's return value (rax / xmm0) is returned unchanged.

    .text

.macro VSTUB name, nfixed, handler
    .globl \name
    .p2align 4
\name:
    pushq   %rbp
    movq    %rsp, %rbp
    subq    $208, %rsp
    movq    %rdi, 0(%rsp)
    movq    %rsi, 8(%rsp)
    movq    %rdx, 16(%rsp)
    movq    %rcx, 24(%rsp)
    movq    %r8, 32(%rsp)
    movq    %r9, 40(%rsp)
    movdqu  %xmm0, 48(%rsp)
    movdqu  %xmm1, 64(%rsp)
    movdqu  %xmm2, 80(%rsp)
    movdqu  %xmm3, 96(%rsp)
    movdqu  %xmm4, 112(%rsp)
    movdqu  %xmm5, 128(%rsp)
    movdqu  %xmm6, 144(%rsp)
    movdqu  %xmm7, 160(%rsp)
    movl    $(8*\nfixed), 176(%rsp)
    movl    $48, 180(%rsp)
    leaq    16(%rbp), %rax
    movq    %rax, 184(%rsp)
    movq    %rsp, %rax
    movq    %rax, 192(%rsp)
    movq    %rsp, %rdi
    leaq    176(%rsp), %rsi
    call    \handler
    leave
    ret
.endm

VSTUB vs_printf,              1, vh_printf
VSTUB vs_fprintf,             2, vh_fprintf
VSTUB vs_snprintf,            3, vh_snprintf
VSTUB vs_sscanf,              2, vh_sscanf
VSTUB vs_swprintf,            3, vh_swprintf
VSTUB vs_syslog,              2, vh_syslog
VSTUB vs_open,                2, vh_open
VSTUB vs_ioctl,               2, vh_ioctl
VSTUB vs_syscall,             1, vh_syscall
VSTUB vs_prctl,               1, vh_prctl
VSTUB vs_android_log_print,   3, vh_android_log_print

# setjmp / longjmp with a private layout inside the caller's jmp_buf
# (bionic x86-64 jmp_buf is 11 longs = 88 bytes; we use 64).
    .globl vs_setjmp
    .p2align 4
vs_setjmp:
    movq    %rbx, 0(%rdi)
    movq    %rbp, 8(%rdi)
    movq    %r12, 16(%rdi)
    movq    %r13, 24(%rdi)
    movq    %r14, 32(%rdi)
    movq    %r15, 40(%rdi)
    leaq    8(%rsp), %rdx
    movq    %rdx, 48(%rdi)
    movq    (%rsp), %rdx
    movq    %rdx, 56(%rdi)
    xorl    %eax, %eax
    ret

    .globl vs_longjmp
    .p2align 4
vs_longjmp:
    movl    %esi, %eax
    testl   %eax, %eax
    jnz     1f
    movl    $1, %eax
1:
    movq    0(%rdi), %rbx
    movq    8(%rdi), %rbp
    movq    16(%rdi), %r12
    movq    24(%rdi), %r13
    movq    32(%rdi), %r14
    movq    40(%rdi), %r15
    movq    48(%rdi), %rsp
    jmpq    *56(%rdi)
