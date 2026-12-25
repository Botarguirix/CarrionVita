# Carrion → PS Vita · ROADMAP

Decisión del usuario (14-12-2026): **objetivo 30 fps bloqueados, recortando lo necesario**, tras ver en [FASE0.md](FASE0.md) que 60 no es alcanzable.
Leyenda: ✅ visto en la Vita · 🖥️ solo en PC · ⬜ pendiente · ⚠️ estimación.

## Dónde estamos (25-12-2026)
Consola: la **.75** (antes .62; en las reservas sigue siendo `62`). Detalle y medidas en [CHECKPOINT.md](CHECKPOINT.md).
- ✅ Vita, r6, sin sonido y sin jugar: jungle carga en 78 s y va a ~29 fps; overworld carga en 95 s y va a 35–36 fps.
- 🖥️ r7 y r8, **sin instalar**: no leen los bancos de sonido cuando está apagado y las casillas de colisión gastan menos memoria; con un bloque de 220 MiB cargan los 14 niveles probados, bunker incluido.
- ⬜ Siguiente: instalar el r8, medir el arranque y probar bunker; jugar, pasar de nivel y guardar con la versión actual.
- ⏸️ Sonido: falta la línea de kubridge en `ur0:tai/config.txt`; además bunker no cabría con él.

## Qué falta (resumen)
| Lo puede hacer la IA | Solo el usuario | Abierto |
|---|---|---|
| Traductor, reescrituras a mano (`tools/manual`, con Ghidra), arnés de PC, pruebas en la .62, recortes medidos | Añadir kubridge en `ur0:tai/config.txt` de la .62 (sonido); decidir recortes que cambien lo que se ve | Coste con combate y en otros niveles; convertidor (fase 7) |

## Fases
| # | Fase | Estado | Cómo se sabe que está hecha |
|---|---|---|---|
| 1 | Traductor más barato | ✅ y mejorando (ver Registro y CHECKPOINT) | Banco en la Vita: traducido ≤ 1,5× nativo |
| 2 | `Carrion.exe` entero traducido y compilado para la Vita | ✅ ~70 MB de código ARM | 0 instrucciones sin traducir en lo alcanzable |
| 3 | Arnés de PC | ✅ 🖥️ menú y niveles; comparación bit a bit de las reescrituras (`X64_COMPRUEBA_MANUAL`) | Llega al menú y carga un nivel en el PC |
| 3b | ¿Caben 30 fps? | ✅ 🖥️ hay que abaratar y recortar ([FASE3B.md](FASE3B.md)) | Coste por nivel conocido |
| 4 | Capa Win32 mínima ([FASE4.md](FASE4.md)) | ✅ funciona en la Vita | Igual que 3, sin `kernel32` real |
| 5 | Vita: gráficos (vitaGL, shaders), mandos, sonido | 🔶 gráficos y controles ✅ en la .62; sonido: FMOD oficial de Android con kubridge hecho, **aparcado** (kubridge no se carga en la .62) | Menú y un nivel en la Vita con sonido |
| 6 | Medir por nivel y **recortar hasta 30 fps** | 🔶 solo jungle, 21 fps; sin recortes todavía | 30 fps en los niveles probados, recorrido completo |
| 7 | Convertidor en PC (el VPK lleva código traducido: solo uso personal) | ⬜ | Clon limpio → VPK funcionando |

## Reglas de recorte (de `_VitaComun`, conocimiento 01, 12 y 13)
- Se puede recortar: partículas, estelas, gore extra, luces y sombras (resolución o número), postproceso (bloom, CRT, LUT), cuerpos y enemigos lejanos que no se ven, frecuencia de actualización de cosas lejanas.
- **No se toca:** controles, daño, choques, velocidad del juego, ritmo de los puzles.
- Cada recorte se mide antes y después y se anota aquí con su ganancia.
- **Autorizado por el usuario (14-12):** recortar partículas (como en Momodora), efectos de los fondos y **atajos de lógica**, lo necesario para un juego **estable**. Siguen intocables: controles, daño, choques y velocidad del juego. Cada atajo de lógica se anota aquí con lo que cambia en pantalla.
- La lógica se mantiene a su paso fijo; si hace falta, dibujo a 30 con lógica a 60 solo si la lógica cabe (no es el caso hoy).

## Presupuestos (cada build informa de ellos)
- Frame: 33,3 ms bloqueado con `sceDisplayGetVcount` (2 vblanks).
- RAM < 381 MiB (DMR), VRAM < 112 MiB, audio < 1 ms por frame.
- Relojes: el juego pide 444/222/222/166 MHz al arrancar (decisión del usuario, 16-12, como el port de Alice); solo sube. Con PSVshell a 500 MHz se queda en 500. Las medidas se anotan con el reloj real (sale en el registro).
- Núcleos: lógica (núcleo 0), física del juego (su propio hilo), envío de dibujo, audio; el 4.º con CapUnlocker.

## Registro
| Fecha | Cambio | Medida |
|---|---|---|
| 14-12 | Fase 0 cerrada | Ver FASE0.md |
| 14-12 | Traductor: caché de despacho (65 536 entradas) en llamadas indirectas | ✅ Vita .62, 333 MHz: objetos ×2,68 → ×2,00 del nativo |
| 14-12 | Traductor: análisis de registros vivos; solo se guardan alrededor de cada llamada los registros callee-saved vivos | (incluido en la fila anterior) muestra del 10 %: 5,31 MB ARM (×4,0 del x64) → juego entero ≈ 55 MiB |
| 14-12 | `float`/`double` alineados a 4 (VLDR directo; modo seguro con `X64_FP_UNALIGNED`) | ✅ Vita: muelles ×1,60 → **×1,22**, objetos → **×1,80**, hash ×0,99; resultados idénticos |
| 14-12 | **Fallo corregido:** los argumentos y retornos en xmm0-3 no pasaban entre funciones (`g_x` nunca se escribía antes de llamar ni al volver). Nuevo núcleo del banco "llamadas con float/double" para cubrirlo | ✅ Vita: resultado idéntico al nativo |
| 14-12 | XMM en modo escalar: análisis por función; si un registro solo se usa como un `float` (o un `double`), es una variable C normal y no una unión de 128 bits. Copias de structs y código SIMD siguen en 128 bits | ✅ Vita: muelles **×1,10**, objetos ×1,89, hash ×0,99, llamadas float **×2,99** |

| 14-12 | **Traducción completa** (8 procesos, 30 s): 86 807 funciones, 3,86 M instrucciones, 301 archivos C (324 MB). Añadidas `cpuid` (CPU emulada: solo SSE2), `bsr/bsf/bts/btr/btc`, `pushf`, `pause/prefetch`, `ldmxcsr` y ~45 operaciones SSE empaquetadas | `.managed` (juego): **0 sin traducir**. Runtime/CRT: 899, casi todas AVX/FMA (rutas que la CPUID emulada nunca activa), más `rcr`, `int`, `cvttpd2dq` |

| 14-12 | Primera compilación ARM completa: 299 de 302 archivos, 57,1 MiB, 38 min. Fallaban 3 tablas de `switch` con entradas basura (destinos en mitad de una instrucción): ahora solo cuentan los destinos que empiezan instrucción | 🖥️ |
| 14-12 | **20 581 funciones sin `.pdata`** (hojas y stubs de CoreRT que comprueban constructores estáticos) no se traducían: el enlace habría dejado 17 476 llamadas sin destino. Ahora se detectan como destinos de `call`/`jmp` directos y de punteros reubicados (vtables, delegados) | 🖥️ 107 388 funciones; **0 llamadas sin definir** |
| 14-12 | Instrucciones `lock` y `xchg` con memoria: cerrojo por dirección (64 spinlocks), mismos flags que la instrucción normal | 🖥️ banco idéntico |

| 14-12 | **Fase 3, arnés de PC.** Fallos del traductor que salieron al ejecutar (todos habrían roto también la Vita): saltos CFG sin `rax`; 404 funciones de la CRT partidas en trozos encadenados de `.pdata` (rompía la cookie de pila); `rax`/`r10`/`r11` como entradas implícitas de los ayudantes del runtime (`__chkstk`, despacho de interfaces, `CompareExchange`); funciones que caen en la siguiente; tablas de `switch` de MSVC con RVA; stubs de unboxing sin `.pdata` ni reubicación; ayudantes con convención propia que leen y avanzan `rsi`/`rdi` (`RhpByRefAssignRef`); `cmpxchg16b`, `rcr`, `popf`, `lahf`, `cvt*pd`, `cvtss2si`, `movhlps`/`movlhps`, `pshuflw`; `fmod` de la CRT (x87) sustituida por la de C | 🖥️ 107 626 funciones |
| 14-12 | **Fase 1, llamadas.** (1) `--conv`: convención real de las 21 034 funciones del runtime (`dis_all.txt.conv`): 3812 hojas (`L`, no llegan al GC) y 17 222 que solo saltan al juego (`M`). Las ~22 000 llamadas por frame a ellas (barreras de escritura, bases de estáticos) solo guardan y recargan lo que leen o cambian. (2) Llamadas indirectas desde el juego: ya no pasan `rax`, y `r10`/`r11` solo si la función los escribió antes (despacho de interfaces). (3) Época del GC para no recargar los conservados: **medida y descartada** (en ARM no ahorra; queda tras `X64C_EPOCA=1`) | ✅ Vita .61, 333 MHz, banco con `X64C_TODO_JUEGO=1`: objetos 435,6 → **373,4 ms (−14 %)**, llamadas float 385,5 → **334,2 ms (−13 %)**, el resto igual, resultados idénticos. 🖥️ menú → nivel, jungle y overworld en movimiento sin fallos. Las llamadas al runtime no salen en el banco: se verán con el perfil |
| 15-12 | **Fase 1, parámetros.** Cada función traducida recibe el estado del hilo (`H`: conservados, entradas implícitas, xmm0 de vuelta, TEB) y xmm0-3 (64 bits bajos, como `double`: en ARM van en d0-d3) como parámetros. Medido antes en la .61: `__thread` de vitasdk es emulado (banco con hilos: llamadas float 359 ms) y leer el hueco TLS por `TPIDRURO` tampoco compensa (383 ms) | ✅ Vita .61, 333 MHz: llamadas float 334,2 → **262,6 ms (−21 %)**, objetos 373 → 371 ms, resultados idénticos. 🖥️ jungle y overworld en movimiento, ~500 fps sin límite, sin fallos |
| 14-12 | **Fase 3b:** perfil exacto (`tools/perfil_c.py`, `pc/perfil.h`), límite de fps (`CARRION_FPS`), paseo automático de la criatura (`CARRION_PASEO`), `pc/medir_nivel.ps1` | 🖥️ 10 niveles: ver FASE3B.md |
| 15-12 | **Fase 4a y primeras partes de 4c y 4d.** Inventario de Windows; reanudación tras `catch` (`x64c.py --catch`, `x64_con_catch`); GC probado con `SuspendThread` fallando siempre (`CARRION_SINSUSP=1`). Arnés sin pantalla completa, fuera de los monitores y sin tocar el ratón | 🖥️ menú, jungle y overworld; ver FASE4.md. ⚠️ ARM +1,3 MiB |
| 15-12 | **Fase 4b.** `runtime/win32mini.c` sustituye a Windows salvo el desenrollado; segmentos del GC de 16 MiB en vez de 384 MiB de golpe; recuento del montículo por tipos | 🖥️ menú, jungle y overworld (10 min); ver FASE4.md. Nada ejecutado en la Vita |
| 15-12 | **Fase 4c.** Desenrollado propio (492.315 casos comparados con Windows); fallos del procesador convertidos en excepciones de .NET; inyector de fallos en el arnés | 🖥️ ver FASE4.md. Nada ejecutado en la Vita |
| 15-12 | **Fases 4d y 4e.** Fallo corregido: las instrucciones `lock` podían perder una escritura y bloquear un hilo; ahora son atómicas reales. GC con verificador, generación 0 mínima, 12 núcleos y retardos al azar | 🖥️ overworld 10 min sin fallos; ver FASE4.md. Nada ejecutado en la Vita |
| 15-12 | **Fase 4f: primer arranque en la Vita.** `os_vita.c`, anfitrión, lector de volcados; corregidas las atómicas de 64 bits desalineadas | ✅ Vita .61, 333 MHz: `SDL_Init` a los 3 s. Aún sin imagen. Código ARM: 71 MiB [RAM-bound] |
| 15-12 | Primera imagen y jungle jugable en la Vita (.61): framebuffers virtuales, DXT5 al vuelo, shaders | ✅ |
| 16-12 | Controles, tres núcleos, hojas en línea | ✅ jungle ~16 fps |
| 17-12 | Intrínsecos MathF.Max/Min, fusión cmp/ucomiss + salto, llamadas limpias, xmm con su tipo, huecos de Vector2, M8..M64 sin `strb` | ✅ .62: 16,3 → **19,6 fps** |
| 18-12 | Sonido con el FMOD oficial de Android (kubridge): aparcado. Muestreo con pila (`CARRION_FOCO`) | ✅ herramienta |
| 18-12 | Bases de estáticos en línea (252 ayudantes, 2372 llamadas); fusión a través de `mov` | ✅ .62: ~20,0 fps |
| 18-12 | Reescritas a mano con Ghidra (`tools/manual`): `468690`, `450530`, `468D20` (0 diferencias en PC) | ✅ .62: **21,0–21,3 fps** |
| 14-12 | Arnés: traza de las últimas 64 funciones por hilo (`-DX64_TRAZA`), vigía cada 10 s (fps, actividad por hilo, funciones nativas más llamadas con su nombre), capturas del framebuffer cada 5 s, guion de teclado y ratón (`CARRION_TECLAS="6:RETURN,14:CLICK"`) | 🖥️ menú a ~2300 fps y primer nivel a ~650 fps en el PC (RTX, sin vsync, con la traza activa) |
| 20-12 | Física reescrita a mano (4 funciones) y parpadeo de pantalla completa corregido (espera al refresco, 3 búferes) | ✅ Vita, jungle: 21,2 → 22,6 fps por la física; con la espera al refresco 20 fps y 0 destellos (antes 4-5 por segundo) |

**Atómicas:** desde el 15-12 son operaciones atómicas reales; el cerrojo por dirección podía bloquear un hilo para siempre (FASE4.md, 4e). Probado con 12 hilos en el PC; falta el orden de memoria de ARM (4f).

**Prioridad tras la fase 3b:** en la estimación pesan más las llamadas (50 000–100 000 por frame) que las instrucciones: abaratar las llamadas es lo primero, y no cambia el juego. Overworld: la carga de zonas (730 M instrucciones) tiene que salir del hilo principal.

**Lo que más cuesta ahora: cada llamada entre funciones** (dirección de retorno en la pila del invitado, `g_cs` y `g_x` por memoria, despacho). Mejora pendiente: pasar xmm0-3 como parámetros C y no guardar `g_cs` en las funciones hoja. Se aplica retraduciendo; no bloquea las fases 2-3.
