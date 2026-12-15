# Fase 4 · El runtime de .NET sin Windows

Leyenda: ✅ medido · ⚠️ estimación o sin probar · 🖥️ solo en el PC. **Nada de este documento se ha visto aún en la Vita.**

## Pasos
| Paso | Qué | Hecho cuando |
|---|---|---|
| 4a | Inventario de las funciones de Windows que llama el juego | Lista cerrada con el número de llamadas de cada una |
| 4b | Capa propia `win32mini.c` sobre una interfaz `os_*` pequeña, probada en el arnés (SDL, OpenGL y FMOD siguen siendo los reales) | Menú y 2 niveles sin `kernel32` real |
| 4c | Excepciones y desenrollado de pila sin `ntdll` | Excepciones capturadas y sin capturar, sin `Rtl*` de Windows |
| 4d | Recolector de basura (GC) sin suspender hilos | 10 min en jungle con 12 hilos sin fallos, con el coste medido |
| 4e | Hilos a presión: 385 instrucciones `lock`, eventos, semáforos | Prueba de estrés limpia |
| 4f | La capa en la Vita sobre `sceKernel*` | Primer arranque sin gráficos hasta iniciar SDL |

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

## 4c · Reanudar tras un `catch` ✅ 🖥️
**Fallo encontrado:** en jungle, al minuto, el juego buscó `checkpoint_0` (no existe al entrar con `-level`), lanzó una excepción y la capturó. El arnés se cerraba con «despacho sin destino: rva 0x9A801B». El lanzamiento, la búsqueda y el bloque `catch` ya funcionaban traducidos; faltaba volver a mitad de la función que captura.

**Arreglo:**
- `x64c.py --catch` localiza los puntos de reanudación: **10 504 funciones y 10 537 puntos**. Revisé 6 a mano y las 6 eran correctas.
- Cada una de esas funciones entra por `x64_con_catch` (`banco/x64rt.c`), que deja un punto de retorno con `__builtin_setjmp`. `RhpCallCatchFunclet` (`0x3585E`) salta a él y el programa sigue por una segunda entrada, `f_<punto>`.
- Ahí solo valen `rbp` y `rsp`, porque el compilador de .NET Core 3.1 deja en la pila lo que cruza un `catch`.

**Resultado:** con el mismo recorrido, el juego muestra su propio mensaje de error, vuelve al menú y sigue a 60 fps hasta el final de la prueba. Es **una** excepción en una ejecución.
**Coste:** unas 13 entradas por frame en overworld. En ARM compila y ocupa ⚠️ +1,3 MiB (muestra de 11 archivos): de 58,4 a unos 59,7 MiB, al límite del presupuesto de 60.

**Falta:**
- desenrollado propio en lugar de `RtlVirtualUnwind`;
- referencias nulas: en x64 llegan como fallo de memoria y el runtime las convierte en excepción; sin probar;
- excepciones anidadas y relanzadas, y abortar hilos: sin probar;
- ejecutar `__builtin_setjmp` en la Vita.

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

## Arnés: no tocar el escritorio
Las primeras medidas del 15-12 no valían: al perder el foco, el juego se minimizaba y dibujaba en negro. Además, la pantalla completa cambiaba el modo del monitor. Ahora el arnés:
- nunca pone pantalla completa y deja la ventana fuera de los monitores, sin activarse (`CARRION_VER=1` la muestra);
- no mueve ni lee el ratón del usuario: el juego solo ve el del guion.

`pc/mosaico.py` une las capturas en una imagen. **Conviene mirarla siempre:** las ejecuciones en negro no daban ningún error.
