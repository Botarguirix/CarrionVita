@ Importaciones de kubridge (ur0:tai/kubridge.skprx), debiles. Aun no se comprueba que el plugin este cargado: sin el, el sonido no puede arrancar (CARRION_SINSONIDO lo salta).
@ NID sacados de la tabla de exportaciones del modulo instalado en la .61; generado con vita-libs-gen-2 desde kubridge/kubridge.yml.
.arch armv7a
.section .vitalink.fstubs.kubridge,"ax",%progbits
	.align 4
	.global kuKernelAllocMemBlock
	.type kuKernelAllocMemBlock, %function
kuKernelAllocMemBlock:
	.word 0x00000008
	.word 0x6DB9389B
	.word 0x2EF7C290
	.align 4
	.align 4
	.global kuKernelFlushCaches
	.type kuKernelFlushCaches, %function
kuKernelFlushCaches:
	.word 0x00000008
	.word 0x6DB9389B
	.word 0x38B70744
	.align 4
	.align 4
	.global kuKernelCpuUnrestrictedMemcpy
	.type kuKernelCpuUnrestrictedMemcpy, %function
kuKernelCpuUnrestrictedMemcpy:
	.word 0x00000008
	.word 0x6DB9389B
	.word 0x91D9CABC
	.align 4
