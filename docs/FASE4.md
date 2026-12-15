# Fase 4 · El runtime de .NET sin Windows

Leyenda: ✅ medido · ⚠️ estimación o sin probar · 🖥️ solo en el PC. **Nada de este documento se ha visto aún en la Vita.**

## Pasos
| Paso | Qué | Hecho cuando |
|---|---|---|
| 4a | Inventario de las funciones de Windows que llama el juego | Lista cerrada con el número de llamadas de cada una |
| 4b | Capa propia `win32mini.c` sobre una interfaz `os_*` pequeña, probada en el arnés (SDL, OpenGL y FMOD siguen siendo los reales) | ✅ 🖥️ Menú y 2 niveles sin `kernel32` real |
| 4c | Excepciones y desenrollado de pila sin `ntdll` | ✅ 🖥️ Excepciones capturadas y sin capturar, sin `Rtl*` de Windows |
| 4d | Recolector de basura (GC) sin suspender hilos | ✅ 🖥️ 10 min con 12 núcleos declarados sin fallos, con el coste medido (en overworld: en jungle el guion muere al minuto) |
| 4e | Hilos a presión: 385 instrucciones `lock`, eventos, semáforos | ✅ 🖥️ Prueba de estrés limpia |
| 4f | La capa en la Vita sobre `sceKernel*` | ✅ Vita .61, 15-12: llega a `SDL_Init` a los 3 s, 4 de 4 veces |

## 4a · Inventario 🖥️
Se obtiene con `tools/inventario_win32.py` (importaciones y quién las llama), el arnés (`work/arnes/inventario.txt`, cada 10 s) y `tools/inventario_tabla.py` (cruce). De las funciones de Windows que el juego conoce, **llama a 114 y no llama a 59**. Los números son llamadas por ejecución de 90–110 s: menú y jungle a 60 fps, overworld a 30 (por eso no se comparan entre niveles).

| Grupo | Funciones (llamadas) | En la Vita |
|---|---|---|
| Parada del GC | `SuspendThread` 20/882/2343 (aquí falla a propósito, ver 4d), `GetThreadContext`, `ResumeThread`, `FlushProcessWriteBuffers` | No existen: ver 4d |
| Desenrollado | `RtlVirtualUnwind` 1088/3045/4039 (todas desde `0x41180`) | Propio, sobre la `.pdata` del juego: ver 4c |
| Memoria | `VirtualAlloc` 475/1826/2546, `VirtualFree` 6, `VirtualQuery`, `GlobalMemoryStatusEx`, `HeapAlloc`/`HeapFree` ~420/~85 | Reserva y entrega sobre un bloque fijo |
| Vigilancia de escrituras | `GetWriteWatch` 36/160/168, `ResetWriteWatch` 16/40/50 | No existe: ver abajo |
| Eventos y esperas | `SetEvent` 92/10430/10596, `ResetEvent`, `WaitForMultipleObjectsEx`, `CoWaitForMultipleHandles`, `WaitForSingleObject(Ex)`, `CreateEventW/ExW`, `ReleaseMutex` | `sceKernel*` |
| Hilos | `CreateThread` 10–11, `SwitchToThread` (miles), `SleepEx`, `DuplicateHandle`, prioridades, secciones críticas (miles) | `sceKernel*` |
| Datos por hilo | `FlsAlloc`/`FlsGetValue`/`FlsSetValue` ~16; las `Tls*`, nunca | Trivial |
| Tiempo | `QueryPerformanceCounter` 52 000–87 000, `GetTickCount(64)`, hora del sistema | Trivial, pero es la más llamada: tiene que ser barata |
| Archivos | `CreateFileW` 49–122, `ReadFile` 2276–3608, `WriteFile` 143–280, `GetFileType`, `GetFullPathNameW`, atributos, `SHGetKnownFolderPath` | `sceIo*` y traducción de rutas |
| Error | `SetLastError`/`GetLastError` hasta 22 000 | Un campo por hilo |
| Consola, texto, COM, permisos, versión | Pocas y sin efecto en el juego | Respuestas fijas |

Otras DLL que habrá que sustituir: SDL2 (25 000–48 000 llamadas), FMOD Studio (41 000–162 000), OpenGL (1,4–8,4 M) y **`steam_api64`** (9800–12 300), que necesita una versión propia sin funciones.

**Límites:** son 3 ejecuciones. No cubren guardar partida, combate ni final de nivel, así que las funciones de guardado (`FindFirstFile`, `FlushFileBuffers`…) pueden hacer falta aunque salgan como «nunca».

**Vigilancia de escrituras (`GetWriteWatch`):** el GC la usa al recolectar en segundo plano para saber qué páginas cambiaron. La comprobación que hace al arrancar (`0x4D1F0`) reserva memoria con `MEM_WRITE_WATCH`. ⚠️ Si la capa rechaza esa reserva, el runtime debería desactivar la recolección en segundo plano; hay que probarlo en 4b.

## 4b · Capa propia ✅ 🖥️
`runtime/win32mini.c` da las funciones de Windows que usa el juego y se apoya solo en `runtime/os.h`. En el PC lo implementa `os_windows.c`; para la Vita habrá que escribir otro (4f). Se activa con `CARRION_CAPA=1`.

De las 143 importaciones, la capa resuelve 123 (las 5 de desenrollado llegaron en 4c). Otras 20 no están hechas y el juego no las ha llamado en estas pruebas. SDL, OpenGL, FMOD y `steam_api` son los reales.

| Prueba (60 fps, 4 núcleos declarados, 256 MiB declarados) | Duración | Errores | Parada máxima del GC | Memoria del GC: máximo reservado / entregado |
|---|---|---|---|---|
| jungle | 80 s | 0 | 1,0 ms | 160 / 147 MiB |
| overworld | 600 s | 0 | 1,0 ms | 217 / 213 MiB, estable |

- **Reserva inicial:** por defecto el GC pide 384 MiB seguidos, imposible en la Vita. `GCSegmentSize` es una variable (`0x1BBA838`) que se puede escribir antes de arrancar; con 16 MiB (`CARRION_GCSEG`) va pidiendo trozos pequeños y los devuelve.
- **Vigilancia de escrituras:** la capa la rechaza, y el hilo de recolección en segundo plano (`0x371B0`), que con Windows real sí aparece, no se crea.
- **[RAM-bound] El overworld mantiene unos 200 MiB de objetos.** Bajar la RAM declarada a 128 MiB casi no cambia nada (máximo 210). `CARRION_MONTON=1` los cuenta por tipo: unos 90 MiB son 43.776 grupos iguales (350.208 objetos pequeños de dos tipos y sus arrays) y 48 MiB son arrays de bytes. Con ~60 MiB de código quedan ~120 de los 381 MiB para FMOD, SDL, pilas y lo demás. Los bancos de sonido ocupan 94 MiB en disco. **Hay que recortarlo** (fases 5 y 6).
- Al cargar se piden y se liberan dos bloques de 56 y 48 MiB. Por tamaño encajan con los dos bancos de FMOD (50,2 y 44,1 MiB), sin confirmar. En la Vita convendría leerlos por partes.

**Sin probar:** guardar y cargar una partida con la capa («Load game» abre y muestra las ranuras vacías, y «New game» llega a la primera pantalla), y el código x64 que el runtime genera al arrancar (32 KiB de saltos), que en la Vita habrá que emular. `win32mini.c` compila para ARM (32 KiB), pero no se ha ejecutado allí.

Para repetirlo: `pc/probar_capa.ps1 -Nivel overworld -Segundos 90` (`-SinCapa` usa el Windows real).

## 4c · Excepciones ✅ 🖥️
### Reanudar tras un `catch`
**Fallo encontrado:** en jungle, al minuto, el juego buscó `checkpoint_0` (no existe al entrar con `-level`), lanzó una excepción y la capturó. El arnés se cerraba con «despacho sin destino: rva 0x9A801B». El lanzamiento, la búsqueda y el bloque `catch` ya funcionaban traducidos; faltaba volver a mitad de la función que captura.

**Arreglo:**
- `x64c.py --catch` localiza los puntos de reanudación: **10 504 funciones y 10 537 puntos**. Revisé 6 a mano y las 6 eran correctas.
- Cada una de esas funciones entra por `x64_con_catch` (`banco/x64rt.c`), que deja un punto de retorno con `__builtin_setjmp`. `RhpCallCatchFunclet` (`0x3585E`) salta a él y el programa sigue por una segunda entrada, `f_<punto>`.
- Ahí solo valen `rbp` y `rsp`, porque el compilador de .NET Core 3.1 deja en la pila lo que cruza un `catch`.

**Resultado:** con el mismo recorrido, el juego muestra su propio mensaje de error, vuelve al menú y sigue a 60 fps hasta el final de la prueba. Es **una** excepción en una ejecución.
**Coste:** unas 13 entradas por frame en overworld. En ARM compila y ocupa ⚠️ +1,3 MiB (muestra de 11 archivos): de 58,4 a unos 59,7 MiB, al límite del presupuesto de 60.

### Desenrollado propio
El runtime de .NET solo necesita `RtlVirtualUnwind`. `RtlUnwindEx` y `RaiseException` son de las excepciones de C++ del runtime (falta de memoria) y de rutas de cierre: en la capa registran el error y cierran.

`CARRION_PRUEBA=desenrollar` compara la versión de la capa con la de Windows en las 86.807 funciones del ejecutable, con registros y pila al azar: **492.315 casos, 34 distintos, ninguno relevante**. 31 devuelven el manejador justo antes de un epílogo, dato que el juego no usa; 2 solo cambian registros volátiles; 1 es una dirección a mitad de instrucción.

### Referencias nulas y divisiones por cero
En x64 son fallos del procesador. `x64_fallo` (`banco/x64rt.c`) los convierte en excepción desde la función con `catch` más cercana, por la última llamada que hizo, y entrega el resto a `RhpThrowHwEx` del juego. Sirve para 10.488 de las 10.504 funciones con `catch`.

El juego no ha provocado ninguno por sí solo en las pruebas. `CARRION_INYECTA=rva:T` los fuerza:

| Prueba | Resultado |
|---|---|
| Referencia nula dentro de un `try` (jungle) | «Object reference not set to an instance of an object.», vuelve al menú y sigue a 63 fps |
| División por cero en el mismo sitio | «Attempted to divide by zero.», igual |
| Excepción relanzada (`throw;`) sin captura | Misma secuencia que con Windows; el juego se cierra |
| Excepción nueva dentro de un `catch`, sin captura | Misma secuencia y mismo código de salida que con Windows (`0x6115EB84`) |

**Límites conocidos:**
- No se ejecutan los `finally` de funciones intermedias que no tengan `catch`.
- Un fallo del procesador dentro de un bloque `catch` no está resuelto ni probado.
- Si la propia función con `catch` es la que falla, la posición es la de su última llamada, no la exacta.
- Una excepción relanzada o anidada que después se capture, y abortar hilos: sin probar.

**En la Vita (4f):** los fallos de memoria necesitan un manejador del sistema y la división por cero, que en ARM no produce fallo, pasar por `__aeabi_idiv0`/`__aeabi_ldiv0`. Tampoco se ha ejecutado allí `__builtin_setjmp`.

## 4d · El GC no necesita suspender hilos ✅ 🖥️
El runtime activa un aviso global (`0x1BB9350`) y cada hilo se detiene solo al volver de una llamada o en un punto de control. `SuspendThread` únicamente acelera la espera y se usa en una sola función (`0x418B0`). Con `CARRION_SINSUSP=1` el arnés hace que falle siempre, como pasaría en la Vita:

| Nivel (80 s, 30 fps) | Paradas | Máximo con `SuspendThread` | Máximo sin ella |
|---|---|---|---|
| jungle | 38 / 37 | 20,3 ms | 0,6 ms |
| overworld | 50 / 58 | 97,8 ms | 15,8 ms |

Las paradas se completaron siempre y la mayoría tardó menos de 50 µs. En otras ejecuciones sin `SuspendThread`, el máximo fue de 16–20 ms en overworld y de 6,6 ms en jungle.
- Es **una ejecución por caso**: vale para decir que funciona sin suspender, no que sea más rápido. La medida es una cota superior.
- ⚠️ Riesgo: un bucle largo sin llamadas retrasa la parada. Las de 15–20 ms de overworld en el PC serán más largas en la Vita. Falta ver qué hilo las causa.
- Por tanto, los puntos de control en cada función y bucle que preveía el plan **no hacen falta de entrada**.

### GC a presión
| Prueba (60 fps, con la capa) | Duración | Recolecciones | Parada máxima | Fallos |
|---|---|---|---|---|
| jungle, generación 0 de 64 KiB (`CARRION_GEN0=64`) | 100 s | 2183 | 1,6 ms | 0 |
| overworld, generación 0 de 256 KiB, 12 núcleos y retardos al azar | 620 s | 848 | 2,2 ms | 0 |
| jungle, verificador del montículo (`RH_HeapVerify=1`) | 400 s, solo ~60 jugando | 84 | 1,7 ms | 0 |
| overworld, verificador del montículo | 300 s | 54 | 1,2 ms | 0 |

Con el verificador, el propio runtime revisa todos los objetos en cada recolección. En otra ejecución, con generación 0 de 64 KiB, pasó 1473 revisiones durante la carga (el nivel no llegó a empezar, de lento que iba). No he provocado una corrupción a propósito para ver cómo la avisa.

## 4e · Hilos a presión ✅ 🖥️
**Dos fallos del traductor, corregidos:**
- **Instrucciones `lock` y `xchg`.** Iban con un cerrojo por dirección, que no protege de una escritura normal simultánea: soltar un cerrojo con `mov` mientras otro hilo hace `xchg` podía dejarlo tomado para siempre. Aislado con 4 hilos, se bloqueaba a las 4112 vueltas de 12 millones; con la operación atómica del procesador termina. Ahora son atómicas reales (`ldrex`/`strex` en ARM). `cmpxchg16b` (2 usos) sigue con cerrojo en ARM, escribiendo las mitades en orden seguro.
- **`pause`** se traducía como nada, y el compilador podía no volver a leer la memoria en un bucle de espera. Ahora la obliga a releer.

En el juego no se había visto ningún bloqueo por esto.

**Pruebas:**
- `CARRION_PRUEBA=hilos`: 12 hilos × 20.000 vueltas sobre secciones críticas, mutex, semáforos, eventos, variables de condición y atómicas. Recuentos exactos, también con retardos.
- `CARRION_CAOS=n`: uno de cada n pasos por esperas y cerrojos cede el turno o duerme 1 ms. jungle (n=50, 12 núcleos, 100 s) y overworld (n=200, 620 s) sin fallos.

**⚠️ Para la Vita (4f), que el PC no puede comprobar:**
- El x86 ordena las escrituras entre núcleos y ARM no. El código del juego cuenta con ese orden, así que lo prudente es empezar con **todos los hilos del juego en un solo núcleo** y repartir después solo lo que se compruebe seguro.
- El planificador de la Vita va por prioridades estrictas: un hilo girando en espera puede no dejar correr al que tiene el cerrojo. Esos bucles deberán ceder el turno.

## 4f · La capa en la Vita ✅
`runtime/os_vita.c` (sistema) y `vita/main.c` (anfitrión). `vita/construir.ps1` hace la VPK, `vita/probar.sh` la instala, la lanza y recoge el registro, y `tools/vita_core.py` lee los volcados de caída. La VPK lleva código del juego: uso privado.

**Visto en la Vita (.61, 333 MHz):**
- El juego entero carga, el runtime de .NET arranca, el GC crea su hilo y el juego llama a `SDL_Init` a los 2,9–3,1 s. Cuatro ejecuciones seguidas iguales.
- Capa sola (`CARRION_PRUEBA=hilos`, 12 hilos), recuentos exactos: 20.000 vueltas en 14,8 s con un núcleo; 5000 vueltas con retardos en 10,9 s; 5000 vueltas con tres núcleos en 21,4 s. Por vuelta, con tres núcleos va unas 6 veces más lento.

**Fallos que solo se veían en la consola:**
- **Atómicas de 64 bits sobre celdas alineadas a 4:** `ldrexd` da fallo de alineación. Esas celdas van con cerrojo.
- **PEB:** el runtime busca su módulo en la lista de Windows. La capa ya da una mínima, probada también en el PC.

**Memoria [RAM-bound]:**
| | MiB |
|---|---|
| Código ARM | **71** (tope previsto: 60) |
| Imagen de `Carrion.exe` | 29 |
| Bloque para el GC | 206 |
| Reserva para pilas, gráficos y sonido | 40 |

- La estimación anterior de 59,7 MiB era mala. 10,4 MiB son los cuerpos de las funciones con `catch`; el resto del aumento está sin explicar.
- El overworld pide unos 225 MiB reservados en el PC: **hoy no cabe**.

**No comprobado en la Vita:** una recolección del GC (no llega a hacer ninguna antes de SDL), excepciones, y nada posterior a `SDL_Init`. Una referencia nula cierra el juego: en la Vita no hay todavía quien convierta el fallo en excepción de .NET.

## Arnés: no tocar el escritorio
Las primeras medidas del 15-12 no valían: al perder el foco, el juego se minimizaba y dibujaba en negro. Además, la pantalla completa cambiaba el modo del monitor. Ahora el arnés:
- nunca pone pantalla completa y deja la ventana fuera de los monitores, sin activarse (`CARRION_VER=1` la muestra);
- no mueve ni lee el ratón del usuario: el juego solo ve el del guion.

`pc/mosaico.py` une las capturas en una imagen. **Conviene mirarla siempre:** las ejecuciones en negro no daban ningún error.
