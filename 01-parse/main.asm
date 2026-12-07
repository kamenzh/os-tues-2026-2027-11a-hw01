default rel

section .data
    number db "0099", 0
    buffer times 20 db 0

section .text
    global _start

parse:
    xor ebx, ebx
.next_digit:
    movzx eax, byte [rsi]
    test al, al
    jz .done

    ; Shift the decimal value left one digit and add the new digit.
    sub eax, '0'
    imul rbx, rbx, 10
    add rbx, rax
    inc rsi
    jmp .next_digit
.done:
    ret

print:
    mov rax, rbx
    lea rsi, [buffer + 20]
    mov ecx, 10
.next_digit:
    ; The remainder is the next digit, starting from the right.
    xor edx, edx
    div rcx
    add dl, '0'
    dec rsi
    mov [rsi], dl
    test rax, rax
    jnz .next_digit

    lea rdx, [buffer + 20]
    sub rdx, rsi
    mov eax, 1
    mov edi, 1
    syscall
    ret

_start:
    lea rsi, [number]
    call parse
    inc rbx
    call print

    mov eax, 60
    xor edi, edi
    syscall
