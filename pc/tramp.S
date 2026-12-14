/* Trampolines del arnes de PC (ABI de Windows x64, GNU as).
 *
 * struct nblk {               offset
 *   uint64_t gpr[4];          0x00  rcx rdx r8 r9
 *   X128     x[4];            0x20  xmm0-3 (entrada) / xmm0 (salida)
 *   uint64_t cs[8];           0x60  rbx rbp rsi rdi r12 r13 r14 r15 (entrada y salida)
 *   uint64_t stk[16];         0xA0  argumentos de pila 5.. (los que estan en [rsp+0x28..] del llamado)
 *   uint64_t target;          0x120 destino
 *   uint64_t ret;             0x128 rax de vuelta
 * };                          0x130
 */
        .text

/* uint64_t nb_call_native(struct nblk *b)
 * Codigo traducido -> funcion nativa: carga los 4 registros enteros, xmm0-3 y 16 argumentos de pila; llama; guarda rax y xmm0. */
        .globl  nb_call_native
nb_call_native:
        push    %rbx
        push    %rbp
        mov     %rsp, %rbp
        sub     $0xA8, %rsp             /* 0x20 sombra + 16*8 argumentos + alineacion */
        and     $-16, %rsp
        mov     %rcx, %rbx              /* rbx = bloque */
        xor     %eax, %eax
1:      mov     0xA0(%rbx,%rax,8), %rdx
        mov     %rdx, 0x20(%rsp,%rax,8)
        inc     %eax
        cmp     $16, %eax
        jb      1b
        movdqu  0x20(%rbx), %xmm0
        movdqu  0x30(%rbx), %xmm1
        movdqu  0x40(%rbx), %xmm2
        movdqu  0x50(%rbx), %xmm3
        mov     0x00(%rbx), %rcx
        mov     0x08(%rbx), %rdx
        mov     0x10(%rbx), %r8
        mov     0x18(%rbx), %r9
        call    *0x120(%rbx)
        mov     %rax, 0x128(%rbx)
        movdqu  %xmm0, 0x20(%rbx)
        mov     %rbp, %rsp
        pop     %rbp
        pop     %rbx
        ret

/* Entrada desde codigo nativo a una funcion del juego. El manejador de excepciones redirige aqui la ejecucion
 * cuando el codigo nativo salta a la imagen (que no es ejecutable), con r11 = direccion del juego.
 * La pila esta como al entrar en una funcion: [rsp] = vuelta al nativo, [rsp+0x28..] = argumentos 5.. */
        .globl  nb_guest_entry
nb_guest_entry:
        push    %r15
        push    %r14
        push    %r13
        push    %r12
        push    %rdi
        push    %rsi
        push    %rbp
        push    %rbx                    /* 8 empujes: rsp original = rsp + 0x40 */
        sub     $0x168, %rsp            /* 0x20 sombra + 0x130 bloque + alineacion (entrada desalineada en 8 + 8 empujes) */
        lea     0x20(%rsp), %rax        /* rax = bloque */
        mov     %rcx, 0x00(%rax)
        mov     %rdx, 0x08(%rax)
        mov     %r8,  0x10(%rax)
        mov     %r9,  0x18(%rax)
        movdqu  %xmm0, 0x20(%rax)
        movdqu  %xmm1, 0x30(%rax)
        movdqu  %xmm2, 0x40(%rax)
        movdqu  %xmm3, 0x50(%rax)
        mov     %rbx, 0x60(%rax)
        mov     %rbp, 0x68(%rax)
        mov     %rsi, 0x70(%rax)
        mov     %rdi, 0x78(%rax)
        mov     %r12, 0x80(%rax)
        mov     %r13, 0x88(%rax)
        mov     %r14, 0x90(%rax)
        mov     %r15, 0x98(%rax)
        mov     %r11, 0x120(%rax)
        xor     %ecx, %ecx              /* copia de los argumentos de pila: rsp original + 0x28 */
2:      mov     0x168+0x40+0x28(%rsp,%rcx,8), %rdx
        mov     %rdx, 0xA0(%rax,%rcx,8)
        inc     %ecx
        cmp     $16, %ecx
        jb      2b
        mov     0x168+0x40(%rsp), %rdx  /* direccion de vuelta del llamador nativo (informativa) */
        mov     %rax, %rcx
        call    nb_guest_enter_c        /* uint64_t nb_guest_enter_c(struct nblk *b, uint64_t ret_nativa) */
        lea     0x20(%rsp), %rcx
        movdqu  0x20(%rcx), %xmm0
        mov     0x60(%rcx), %rbx        /* los conservados que deja el juego (deben coincidir con los de entrada) */
        mov     0x68(%rcx), %rbp
        mov     0x70(%rcx), %rsi
        mov     0x78(%rcx), %rdi
        mov     0x80(%rcx), %r12
        mov     0x88(%rcx), %r13
        mov     0x90(%rcx), %r14
        mov     0x98(%rcx), %r15
        add     $0x168+0x40, %rsp
        ret
