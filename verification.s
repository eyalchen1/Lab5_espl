; verification.s
section .data
    msg db "Task 2 Complete: The loader successfully ran this program!", 0xA
    len equ $ - msg

section .text
    global _start

_start:
    ; write(1, msg, len)
    mov eax, 4      ; syscall: write
    mov ebx, 1      ; fd: stdout
    mov ecx, msg    ; buffer
    mov edx, len    ; length
    int 0x80        ; interrupt

    ; exit(0)
    mov eax, 1      ; syscall: exit
    mov ebx, 0      ; status: 0
    int 0x80