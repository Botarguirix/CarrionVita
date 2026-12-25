# Punto de control — 18-12-2026 (jungle en la Vita a 21 fps)

Para retomar el trabajo en otra sesión. Leer también [ROADMAP.md](ROADMAP.md) (estado y fases) y `_VitaComun`. Lo de abajo de "Bloqueo A" es historia por fechas; lo más nuevo, al final.

## Empezar por aquí
- Carpeta `D:\Proyectos\CarrionVita`; todo subido a GitHub salvo el archivo `-` de la raíz (lista de símbolos del juego: **no subir**).
- Consola: siempre la **.62** (`vita_reserva.sh tomar/soltar 62 "Carrion Vita"`). Pruebas con `vita/probar.sh <vpk|-> <s> "CARRION_SINSONIDO=1" "-disablemods -level jungle"`.
- Cadena: `work/cadena9.sh` (traducir en WSL + `hojas.py`), `python -I tools/manual.py <dir>` (reescrituras a mano, también en `work/full` para el arnés), `tools/compilar_todo.ps1` (~40 min), `vita/construir.ps1`. Arnés: `pc/compilar_pc.ps1` (+ `X64_COMPRUEBA_MANUAL=1`), `pc/probar_arnes.ps1` (+ `CARRION_PASEO=55`).
- Muestreo en la Vita: compilar con `-Def X64_MUESTRA`; `CARRION_MUESTRA=99:70` (hilo principal) y `CARRION_FOCO=<rva>`.
- Ghidra sin ventana: `work/ghidra`, `tools/ghidra/Descompila.java`.

## Dónde está
| Hito | Estado |
|---|---|
| 1. Arranca en la Vita | ✅ |
| 2. Primera imagen | ✅ 15-12 |
| 3. Jungle jugable | ✅ 15-12 (.61), controles 16-12 |
| 4. Rendimiento hacia 30 fps | 🔶 21,0–21,3 fps en jungle (.62, 444 MHz, sin sonido) |
| 5. Sonido | ⏸️ aparcado: falta la línea de kubridge en `ur0:tai/config.txt` de la .62 (el agente no puede editarla) |

Siguiente: reescribir a mano `449AB0` (rejilla del hilo de física, ~8 % de ese hilo; ojo: añade a una lista y puede llegar al GC) y `469060`; volver a muestrear el hilo principal tras las reescrituras.

## Bloqueo A: la copia de Steam se cierra si no hay Steam

- Visto en la Vita: pasa `SDL_Init`, llama a `SteamAPI_Init`; aquí devuelve 0 (no hay cliente), el juego escribe `SteamAPI: Failed to initialize.` y hace `ExitProcess(1)`.
- No hay argumento oficial para evitarlo: los que aparecen en el ejecutable son `-disablemods`, `-level`, `-runmod`, `-delay`.
- **No se ha falseado la respuesta de Steam ni se ha quitado la comprobación.** El encargo del usuario dice: nunca ayudar a saltarse el DRM.
- Dato: el mismo ejecutable contiene código para GOG Galaxy (`GalaxyNative64.dll`). No comprobado: si el usuario tiene la versión de GOG, si arranca sin Galaxy y si su `.exe` es igual. Si es distinto, hay que retraducir y recompilar (la compilación ARM completa tardó unos 44 min).
- **Decisión del usuario (15-12-2026):** usar la versión de GOG, ya comprada. No quitar ni falsear la parte de Steam en la copia de Steam, ni mezclar archivos de las dos copias.

Pasos cuando esté instalada (nada de esto está comprobado aún):

1. Instalador sin conexión de GOG, en una carpeta distinta de la de Steam. Solo lectura sobre ella.
2. Comprobar en el PC que llega al menú con Galaxy cerrado. El ejecutable tiene el mensaje `GalaxyAPI: Failed to initialize in 5 seconds.`; no se sabe si después sigue o se cierra. Si se cierra, parar y decírselo al usuario.
3. Comparar el SHA-256 de su `Carrion.exe` con el de Steam:
   - Igual: sirve la traducción actual; subir a la Vita los archivos de la copia de GOG.
   - Distinto: retraducir y recompilar (la última compilación ARM completa, 44 min) y revisar las direcciones fijas: `0x74820` (entrada, se lee del .exe), `0x1BBA838` y `0x1BBA868` (ajustes del GC en `vita/main.c`), y las de `pc/` y `tools/`.
4. Comparar también `Content/` y `DLC/`. Los datos que hay hoy en la .61 (`juego/`) son los de la copia de Steam: sustituirlos por los de GOG.
5. En `vita/nativas.c` no hay nada de Galaxy: ver qué pide el juego (`[falta]`) y responder lo real, que no hay cliente.

## Bloqueo B: el compilador de shaders falla en la consola .61

- `shark_init` devuelve 0, pero compilar da siempre `fatal internal error`, incluso con `float4 main(float4 c : COLOR0) : COLOR { return c; }`.
- Descartado: los shaders, nivel de optimización 0–3, fastmath, FPSCR (0 y 0x03000000), antes o después de vitaGL, hilo principal antes de DMR, tamaño del ejecutable (también falla `capa.vpk`, 0,5 MiB).
- Sospecha **sin confirmar**: el archivo `ur0:data/libshacccg.suprx` de esa consola (3.407.920 bytes, SHA-256 `188adb8c34c3983d63244c32d981fd7b518a8dcfd200f5886233fface6b5fa40`).
- Se intentó bajar el de la .42 para comparar; la descarga no terminó en unos minutos y se detuvo. Causa no mirada.
- Tras `shark_end()`, el registro de la última prueba se corta antes de la línea de `shark_init_simple`: cuelgue o cierre sin diagnosticar.
- Siguiente paso: lanzar la misma prueba en otra consola libre, o comparar su `libshacccg.suprx`. Si allí compila, la causa está en la .61. No tocar ese archivo sin permiso.

## Qué hay hecho

| Archivo | Qué hace | Probado |
|---|---|---|
| `vita/nativas.c` | SDL2, OpenGL sobre vitaGL, FMOD mudo, mando; línea `[fps]` cada 5 s; prueba de gráficos | vitaGL arranca en la Vita (370–770 ms). SDL, solo hasta crear la ventana. Lo demás, sin ejecutar |
| `vita/shader.c` | GLSL de MojoShader → Cg; `.gxp` guardados en `ux0:data/carrion/shaders` | El texto generado se ha leído; ninguno ha compilado aún (bloqueo B) |
| `vita/main.c` | Engancha `nativas.c`; desempaqueta `datos.tar`, `audio.tar` y `glsl.tar` en `juego/` | ✅ 365 archivos, 0 fallos, 22 s |
| `vita/probar.sh` | Guarda una captura antes de cerrar la app | ✅ |
| `pc/arnes.c` | `CARRION_GLTRAZA=f1,f2`: traza de GL, SDL, FMOD y Steam, y volcado de shaders | ✅ PC |

`prueba_graficos` ejecuta siempre al principio el diagnóstico del compilador (`pr_diag`); `main.c` tiene otro apagado con `if (0)`. Quitar ambos al resolver B. Si falta un shader, la prueba cae en `glAttachShader` (identificador nulo).

## Estado en Vita3K (aparte: no cuenta como verificado)
Lo que pasa en el emulador se apunta solo aquí y en las secciones marcadas **[Vita3K]**; nunca en las tablas de la consola ni como «funciona». La referencia sigue siendo la Vita.

| Qué | Vita3K 4190 (octubre, `work/vita3k/emu`) | Vita3K 4713 (continuous 21-12, `work/vita3k/emu2`) |
|---|---|---|
| Backend Vulkan | cae al crear un búfer (GTX 1660 Ti) | sin probar |
| Arranque, datos, `Carrion.exe`, runtime, GC, hilos | sí | sí |
| `libshacccg` (LLE) y vitaGL | cargan; el emulador cae poco después (salto a 0x0) | sí |
| Carga de jungle | no llega | sí (8,6 s) |
| Fotogramas | no | algunos; para en el shader `95BA63BF` (cae o se cuelga) |
| fps e imagen | no valen | no valen |

Cada version del emulador tiene su propio sistema de archivos y su salida: `emu` -> `work/vita3k/fs` y `salida_emu.txt`; `emu2` -> `work/vita3k/fs_4713` y `salida_emu2.txt` (`lanza.ps1 -Emu emu2`). En `fs_4713` esta instalado carrion_gl4. `CARRION_GUARDA_GXP=1` ya se lee de `entorno.txt`, pero en el emulador cae al primer shader (`vglGetShaderBinary`, como en la Vita): no sirve para aislar `95BA63BF`.

## Datos medidos

- Juego (PC): dibuja a 640×360 y amplía; ~65 dibujos por fotograma en jungle, 29 archivos GLSL, vértices de 24 bytes desde memoria del cliente, destinos RGBA8, RG16F y RGBA16F con profundidad de 16 bits.
- Memoria en la Vita con el juego y `CARRION_RESERVA=72`: 277 MiB libres con DMR, bloque del GC 171 MiB, quedan 72 [RAM-bound]. vitaGL: reserva de 96 MiB de VRAM, ~80 libres.
- CPU a 333 MHz en todas las pruebas. **No hay fps del juego en la Vita.**
- La Vita no ha ejecutado: un GC, excepciones, menú, nivel, sonido.

## Cómo seguir

```bash
# git bash, desde la raíz. Reservar antes y soltar después (vita_reserva.sh, en _VitaComun/herramientas/vita)
bash work/ciclo.sh 40 "CARRION_RESERVA=72 CARRION_PRUEBA=graficos CARRION_VUELTAS=90"   # shaders, formatos y carga de 64 dibujos, sin el juego
bash work/ciclo.sh 60 "CARRION_RESERVA=72"                                              # el juego (hoy acaba en el bloqueo A)
pwsh vita/construir.ps1 [-Capa]                                                         # -Capa: sin el juego, compila más rápido
```

1. Resolver B y pasar la prueba de gráficos: 29 shaders, los tres destinos, píxeles esperados y fps. Mirar si el color de vértice en bytes sale saturado (pasó en Momodora).
2. Con A decidido, llegar al menú: revisar las líneas `[falta]` del registro y corregir la imagen.
3. Enviar al usuario la primera captura y los fps reales (lo pidió). Actualizar ROADMAP.md y FASE4.md.
4. Después: sonido, código ARM de 71 a menos de 60 MiB, memoria del overworld, GC y excepciones en la Vita.

## Estado del entorno

- Consolas .61 y .42 liberadas. En la .61 está instalada `CRRN00001` con la última `capa.vpk` (sin el juego); el VPK completo recién construido está en `work/vita/carrion.vpk`, sin instalar ni probar.
- En la .61 ya están los datos del juego menos el audio. `work/datos/audio.tar` (94 MiB) está preparado, sin subir.
- En `work/` (fuera de git): `ciclo.sh`, trazas `gltraza_*.txt`, shaders `sh_*/`, registros en `medidas/`, objetos ARM en `full/`.

## Encargo y reglas del usuario que siguen vigentes

- Hablar en español. Port fiel; objetivo 30 fps fijos, recortando efectos si hace falta, nunca controles ni lógica de daño o colisiones.
- El usuario no juega: la IA maneja la Vita en remoto.
- En su PC, nunca a pantalla completa ni moviendo su ratón.
- Commit y push solo cuando lo pida. Nada del juego en el repositorio, que es público.
- Relojes (decisión del usuario, 16-12): el juego pide por su cuenta 444 CPU / 222 bus / 222 GPU / 166 xbar MHz, como el port de Alice; solo sube, nunca baja (si PSVshell ya da más, se queda). `CARRION_RELOJ=cpu:bus:gpu:xbar` los cambia y `CARRION_RELOJ=0` deja los del sistema. Decir "funciona" solo de lo visto en la Vita.

## 15-12, tarde: bloqueo B sigue

- Repetida la prueba de gráficos en la .61: mismo `fatal internal error`.
- Descartado también: la pila del hilo principal (256 KiB → 4 MiB, igual). Vuelta a 256 KiB.
- La .42 no respondía en la red (dos intentos de instalar colgados); .57 y .85 apagadas; .63 encendida pero sin emparejar.
- Pendiente: comparar con otra consola o volver a extraer `libshacccg.suprx` en la .61 (decisión del usuario).

## 15-12, 15:10: bloqueo B, causa acotada

- La .48 (cedida por el usuario; tenía la reserva de Transistor) falla igual llamando a vitashark: **no es el `libshacccg.suprx` de la .61**.
- Prueba mínima (`work/vita_min`): `shark_init`/`shark_init_simple` + compilar → `fatal internal error`; **por vitaGL (`glCompileShader`) compila bien** (.48 y .61).
- `vita/nativas.c` compila ya por vitaGL: **29/29 shaders del juego compilan en la .61 (195 ms)**. Diagnóstico directo de vitashark solo con `CARRION_DIAG_SHARK`.
- Nuevo fallo: **`glLinkProgram` cae en `sceGxmProgramGetParameterCount`**, también `vglGetShaderBinary` (en `serialize_shader`; guardado del .gxp apagado, `CARRION_GUARDA_GXP`). Se reproduce aislado (`work/vita_min/min3.c`, `min4.c`) **incluso con un par Cg trivial**: no es nuestro conversor. No es la RAM de vitaGL (12 → 32 MiB, igual).
- Momodora, con la misma `libvitaGL.a` (16-11), compila y enlaza en la .48 por `SDL_GL_GetProcAddress`. Siguiente: ver qué hace distinto (orden de llamadas, atributos, SDL).

## 15-12, 15:20: bloqueo B resuelto ✅ (visto en la .61)

- Esta vitaGL traduce GLSL ella misma: el Cg de `vita/shader.c` compila pero rompe `glLinkProgram`. `nativas.c` pasa ahora el **GLSL del juego tal cual** (el Cg, solo con `CARRION_SHADER_CG`).
- Prueba de gráficos en la .61: 29/29 shaders, programa de sprites enlazado, **~150 fps con 65 dibujos por fotograma** (333 MHz). Captura: `work/medidas/vita_151708.jpg`.
- Pendiente de la prueba: `glReadPixels` del destino RGBA8 lee negro (la captura sí dibuja); **RG16F da `GL_INVALID_ENUM` (0x500)**: buscar equivalente en vitaGL. Volver a mirar `vglGetShaderBinary` (caché de .gxp) con GLSL.
- Siguiente: bloqueo A (versión de GOG) para llegar al menú.

## Arte del LiveArea (lo dio el usuario, 15-12)

En `work/livearea/` (fuera de git): `icono.png` (128×128, icon0), `portada_press_start.png`, `fondo_criatura.png` y `fondo_laboratorio.png` (960×544: pic0 / bg / startup). Montadas el 22-12 con `tools/livearea.py` (escribe `work/livearea/sce_sys`, fuera de git) y `vita/construir.ps1`, que las mete en la VPK si existen: icono -> icon0, portada -> pic0, laboratorio -> fondo, criatura -> boton de inicio. VPK `carrion_la1.vpk` (32,8 MiB), formato comprobado en el PC. **En la Vita (.75, 22-12):** instala bien y el icono se ve en la burbuja (`work/medidas/la1_p3.jpg`), sin reiniciar. `pic0` no aparecio en las 3 capturas del arranque: ya estaba el logo de vitaGL. El fondo y el boton de inicio **no se han visto**: tras tocar la burbuja con `touch swipe --panel front` el agente dejo de responder (ping y puerto 8847 abiertos, pero `system snapshot` y `screen capture` agotan el tiempo). Causa sin confirmar; no repetir ese toque a distancia. `system reboot` va sin `--yes`. Faltan las medidas de weapons y jungle con gl3/la1. Al reinstalar el mismo Title ID el menu ensena la LiveArea anterior hasta reiniciar la consola. `tools/convertir.py` (VPK de los usuarios) sigue sin arte.

## 15-12, 15:55: bloqueo A resuelto ✅ — el juego corre en la Vita (.61)

- `Carrion.exe` de GOG = el de Steam (mismo SHA-256); `Content/` y `DLC/` con los mismos nombres y tamaños. En el PC, con Galaxy cerrado, llega al título a 60 fps.
- En la .61: datos de Steam a la papelera del agente (`fs trash`, recuperable); subidos los de GOG (`work/datos_gog/`). `vita/main.c`: `steam_api64.dll` no existe (como en la carpeta de GOG); el `.tar` ya no cuenta carpetas como fallos.
- Galaxy sin cliente: el juego escribe `Online: False`, `NOT_SIGNED_IN`, `Failed to initialize in 5 seconds` y **sigue**. Funciones de Galaxy aún como `[falta]` (devuelven 0).
- **Primera escena del juego en la Vita** (laboratorio del principio, con el tanque): `work/medidas/vita_155107.jpg`. **12–13 fps** a 333 MHz, 49 dibujos, 3 min sin caerse.
- Pendiente: muchas `glTexImage2D` con datos devuelven 0x500 aunque la imagen sale; sonido mudo (FMOD Studio sin hacer); VRAM libre 14 MiB; RG16F sustituido por RGBA8.

## 15-12, 16:55: rendimiento, primeras medidas (.61, 333 MHz)

- Arranque normal (sin `-level`): una vez se vio la escena del laboratorio a 12–13 fps (49 dibujos, ~38 ms en el intercambio); otra vez, **el menú principal bien dibujado, a 28 fps** (con `CARRION_SIN16F=1`, 7 dibujos). Aún sin comparar la misma escena con y sin la opción.
- `CARRION_SIN16F=1` (nuevo, `vita/nativas.c`): los destinos de medio float (RGBA16F, RG16F) se crean como RGBA8. Solo para medir.
- **`-level jungle` no llega a jugarse en 150 s**: pantalla negra, 48 framebuffers creados y cientos de `glTexSubImage2D` con 0x500. Igual con y sin `CARRION_SIN16F`. Arreglar las subidas de texturas antes de seguir midiendo.

## 15-12, 18:00: jungle en la Vita

- Los 0x500 de las texturas eran de `glPixelStorei(GL_UNPACK_ALIGNMENT, 4)` (vitaGL no lo admite; 4 es el valor por defecto): filtrado. Las subidas de texturas están bien. R16F (0x822D) y RG16F se sustituyen por RGBA8.
- `vita/nativas.c`: `glchk` anota qué llamada de GL deja errores (61 funciones). `CARRION_PILAS=1`: pilas de los hilos cada 10 s.
- `-level jungle`: carga el nivel (~6 s el nivel, ~60 s en total), 13 dibujos; luego el hilo principal queda **parado en el mismo sitio** (misma pila en 3 muestras: 3E5AD 8D93DF 50870 ... 73B63 43D00 45670; el hilo 0x4001016F con el mismo tope) y a los ~85 s **cae dentro de vitaGL**: `vglSetUniformData+0x1C74` desde `update_scissor_test`, r1=0x70100250, sp=0x87800130 (justo encima de la imagen, 0x87800000: mirar si es la pila). Memoria del juego al tope: 160 MiB reservados de 171.

## Jungle jugable en la Vita (15-12-2026, .61)
- Causa de la caída: vitaGL cae al dibujar en el framebuffer distinto n.º 48 (prueba aislada `work/vita_min/min6.c`). Arreglo: framebuffers virtuales en `vita/nativas.c` (uno real por tamaño + profundidad; jungle usa 9).
- Después faltaba VRAM (~103 MiB de texturas en PC). Arreglo: DXT5 al vuelo con el compresor de vitaGL en `g_TexImage2D`/`g_TexSubImage2D` (desactivable con `CARRION_SINDXT`) y pool de VRAM 96 → 106 MiB.
- Resultado: jungle en juego ~9,6–10 fps, 73 dibujos/frame, VRAM libre ~25 MiB, sin caer en 240 s. Captura `work/medidas/vita_213404.jpg`.
- Lección pasada a `_VitaComun/conocimiento/09` (hito) y README.
- Siguiente: rendimiento (de 10 a 30 fps), sonido.

## Rendimiento de jungle (16-12-2026, .61, relojes a 500 MHz con PSVshell)
- Afinidad por defecto a los núcleos 0-2 (antes todo en el 0): ~13 → ~17,5 fps.
- Hojas puras en línea (`tools/hojas.py`, C en `work/full_hojas`): 17,5 → 18,3 fps.
- Descartado: retraso al despertar en la capa (~25 µs); OpenGL pesa ~7 % (caché de estado sin efecto medible).
- Herramientas: `CARRION_TIEMPOS` (tiempo en nativas), `CARRION_MUESTRA` con C compilado `-Def X64_MUESTRA` (rota por los hilos), esperas en `[capa]`.
- Siguiente: traductor (huecos de pila a variables) para `f_450530` (17 % del principal) y `f_449AB0` (33 % de física); `CoCreateInstance` al volver al menú.

## Controles en la Vita (16-12-2026, .61)
- L = LT (rugido/correr), R = RT (agarrar/atacar), Cuadrado = RB (ofensiva), Círculo = B y LB (defensiva), Cruz = A, Triángulo = Y, Start/Select = Start/Back. Sin táctil.
- Visto: Cruz (guardar), Círculo y Cuadrado llegan; L y R llegan con pulsación física (el agente no envía R). Falta ver LB/RB con habilidades desbloqueadas.
- `CARRION_MANDO=1` anota cada cambio de botones. `CoCreateInstance` responde «clase no registrada» (vuelta al menú sin comprobar).

## Física y bucle del juego (16-12-2026, .62 a 444 MHz, jungle sin sonido)
- El bucle (`f_362E40`, desde `EngineSystem`) va a paso fijo de 1/60 s y hace como mucho 2 pasos del mundo (`f_363390`) por fotograma; el tiempo que no cabe se tira. Por debajo de 30 fps el juego va a cámara lenta (a 17 fps, ~57 % de la velocidad real). Llegar a 30 fps es lo que lo pone a velocidad normal.
- Cada paso: el hilo principal hace `GameWorld[26]`, despierta al hilo de física (el que arranca en rva 0x686C70) y le espera; el hilo de física pasa el 55 % del tiempo esperando trabajo. Su trabajo real en la Vita: `469060` ~25 %, `449AB0` (fase ancha: celdas de la rejilla y máscaras) ~23 %, `447FB0` ~12 %, MathF.Max/Min ~7 %.
- La física es casi toda de la criatura: quitar el decorado solo baja las uniones un 1 %.
- Traductor: intrínsecos `MathF.Max/Min` (reconocidos por su código entero; probados bit a bit contra el original en 20 M pares) y fusión de `cmp`/`test` con el salto, `setcc` o `cmov` siguiente (`X64C_SIN_FUSION=1` la quita). Jungle: 16,3 -> 17,3 fps; arnés de PC sin excepciones.
- Llamadas limpias (17-12): `--args` marca con `L` las funciones que no pueden llegar al GC ni lanzar (sin llamadas indirectas, divisiones ni int3/ud2; solo llaman a otras limpias o a ayudantes hoja del runtime; no leen conservados como dato, p. ej. funclets que heredan rbp). Sus llamadas no copian conservados en `g_cs` ni los releen. Jungle: 17,3 -> 17,8 fps. `X64C_SIN_LIMPIAS=1` lo quita; `X64C_COMPRUEBA_LIMPIAS=1` avisa en el registro si una llamada limpia pasa por el runtime o cambia un conservado.
- Lección (17-12): el GC usa la vida de los registros del JIT, que puede ser más amplia que la de nuestro análisis (this hasta el final...). Con llamadas limpias, en las que sí pueden llegar al GC se guardan también los conservados modificados desde el último guardado (`sucios_cs`); sin eso el GC leía una raíz basura (0x1CAFF) al cargar jungle.
- Probado y descartado por ahora: partir los xmm en redes (`X64C_PARTIR=1`): mixto (`469060` +3,6 %, `664B90` -13 %); los registros de frontera (x0) siguen mezclando tipos.
- Fusión de comparaciones float y cargas de punteros en 32 bits (17-12): jungle 17,8 -> 17,9 fps (+1 %, en el borde de lo medible; espera del hilo principal 2172 -> 2108 ms por 10 s).
  - `ucomiss`/`comiss`/`ucomisd`/`comisd` + salto/setcc/cmov como comparación de C con la misma respuesta ante NaN (tabla comprobada con NaN, ±0 e infinitos). ARM: `469060` -2,8 %, `4605D0` -6,5 %, `664B90` -11 %. `X64C_SIN_FUSION_F=1` lo quita.
  - `MP()`: carga de 64 bits cuyo valor llega a usarse como base de un acceso (análisis `punteros`): en la Vita se lee en 32 bits (los altos son 0). Solo -3 % en `449AB0` y casi nada en lo demás (la fusión de `cmp` ya se llevó la mayor parte de las 10 % del experimento a mano). `X64C_SIN_PUNTEROS=1` lo quita. En el arnés `MP` es `M64`; con `X64_COMPRUEBA_PUNTEROS=1` al compilar el arnés avisa de cargas que no son 0 ni memoria reservada: 90 s de jungle sin avisos.
  - `ZP()` (registro sabido puntero tras llamadas, lea, add...): mixto (`4605D0` -1 %, `9B3A50` +2 %): apagado; `X64C_ZP=cfed` lo enciende.
- Lo que más pesa ahora en `469060`: ~1700 de sus ~2900 instrucciones ARM son ldr/str; los xmm `x0`/`x6` viven en memoria como X128 (el prólogo guarda `xmm6` entero, `x6=x0` los une, y en cada llamada se copian los 16 bytes de `g_x[0]`).
- xmm con su tipo (17-12): lo que forzaba X128 en `469060` eran ceros de structs (`xorps x,x` + `movdqu [rsp+X],x`) y copias de 16 bytes por un xmm, que unian todo el registro.
  - `xmm_conductos`: el almacen de un xmm que se sabe 0 guarda la constante; la carga de 128 bits cuyo valor solo se guarda entero va por una variable aparte `xtN` (NEON `vld1q`/`vst1q` sin alinear en ARM: `XT16`/`XT_LD`/`XT_ST`). Que el valor esta muerto despues se prueba recorriendo el grafo: se redefine, llega a una llamada directa que no conserva xmm0-5 o a un ret.
  - Supuestos de la ABI de Windows x64 (codigo del JIT): los argumentos xmm son float/double sueltos (movss/movsd, nunca carga de 128 bits); lo que vuelve en xmm0 sale de una operacion escalar (16 bytes vuelven por el bufer de rcx); una llamada normal machaca xmm0-5. Excepciones: `TRANSP` (columna T de .args, 18389 funciones que no tocan ningun xmm, p. ej. las barreras de escritura: tras llamarlas `x0` no se relee de `g_x[0]`) y `GUARDA_X` (columna S, 45 funciones del runtime que guardan xmm0-5 enteros: no se aceptan).
  - ARM: `469060` -16 %, `447FB0` -13 %, `4605D0` -14 %, `664B90` -24 %, `9B3A50` -5 %. PC: 100 s de jungle sin excepciones e imagen normal.
  - Vita: 17,7 fps en dos pasadas (la anterior, 17,9 en una): sin ganancia visible. El hilo de fisica duerme ~170 ms mas por 10 s (5611 -> 5785 ms), pero el principal sigue esperandolo ~2,1 s por 10 s: la fisica no es el camino critico entero. El fotograma son ~56 ms, ~12 de espera y ~45 de trabajo del propio hilo principal.
  - `X64C_SIN_CONDUCTOS=1` y `X64C_SIN_TRANSP=1` lo quitan; `X64C_XK=<rva>` escribe que usos dan a cada xmm su tipo y por que un conducto no se acepta.
- Ojo al medir: la escena de jungle cambia entre pasadas (63-73 dibujos, 6700-8100 vertices con la misma version): diferencias de 0,2 fps son ruido.
- Siguiente: muestrear de nuevo el hilo principal con esta version (ahi estan los ~45 ms) antes de seguir con la fisica.

## 17-12-2026, tarde: huecos de Vector2 y constantes sin strb (.62, 444 MHz, jungle sin sonido)
- Muestreo del hilo principal (`work/full_muestra5`, `CARRION_MUESTRA=0:90`): 20,5 % esperando en `WaitForMultipleObjectsEx` (rva 0x74524, al hilo de física); ~8 % llamadas a GL (stubs C3xxxx); el resto repartido, con la física de la criatura arriba (`450530` DistanceJoint 6 %, `4439F0` 5 %, SinglePointBody...).
- `huecos` (x64c.py) ampliado: bases `lea R,[rsp+X]` seguidas dentro del bloque (`[R+k]` es el hueco; otro uso de R = escape; `X64C_HUECOS_LEA=0` lo quita), parejas de 8 bytes (dos de 32 + copia de 64, como Vector2) si tienen algún acceso float (el JIT no hace cuentas float sobre huecos con referencias), zona de salida calculada por región, y comprobación de que cada acceso se sustituyó. `X64C_HK=<rva>` dice por qué cada hueco queda en memoria. Huecos en variables: 10 297 -> 35 519 accesos. ARM: `450530` 377 -> 191 instr., `452F60` 764 -> 395.
- `x64rt.h`: M8..M64 como escalares `aligned(1)` en vez de struct packed (GCC 15 partía en `strb` cada constante guardada). Código total 71,2 -> 69,5 MB.
- PC: jungle 100 s, 0 excepciones, 40 GC, imagen normal. **Vita: 17,7 -> 19,6 fps** (registro_182302), 0 excepciones en 200 s.
- Sin commit. `work/full_hojas6` es la versión actual; `work/vita/normal_0955/` la anterior.
- Ghidra 12.2 disponible (escritorio del usuario; `analyzeHeadless`), anotado en _VitaComun.
- Siguiente: muestrear otra vez; mirar `468690`/`469060` (derrames de GCC alrededor de llamadas) y `449AB0` (huecos de 64 bits enteros).

## 18-12-2026: muestreo con la version actual y donde se va la fisica (.62, 444 MHz, jungle sin sonido)
- kubridge: `kubridge.skprx` subido a `ur0:tai/` de la .62 (con ACL aprobada en la consola), pero **no cargado**: falta la linea en `ur0:tai/config.txt` (el agente no puede editarla sin el guardian `agent/tests/`, que no esta en este PC). Libs de FMOD en `ux0:data/carrion/fmod/`. Sonido aparcado por el usuario.
- `vita/fmod.c`: si kubridge no esta cargado (`_vshKernelSearchModuleByName`), el juego sigue mudo en vez de colgarse. `construir.ps1` enlaza `SceVshBridge_stub`. Sin probar en la Vita (todas las pruebas con `CARRION_SINSONIDO=1`).
- Muestreo (`work/full_muestra6`, VPK `work/vita/carrion_muestra.vpk`): **el indice del hilo cambia entre ejecuciones**; `CARRION_MUESTRA=99:70` deja el hilo que arranca el juego (el principal).
  - Principal: espera a la fisica 19,2 % (antes 20,5), `4439F0` 5,9, GL `C3xxxx` ~7, DistanceJoint `450530` 3,7 (antes 6), SinglePointBody `468D20`/`468690`/`468BD0`/`468AF0` 6,1.
  - Hilo de fisica (aquella vez el 3): espera 58 %, `492AA0` 12,8 (bucle con esperas nativas), `449AB0` 8,4, `469060` 5,5, `447FB0` 3,4.
  - Hilos 1 y 2: trabajadores, 100 % esperando dentro de `492AA0`.
- Despacho: la cache `x64_hc` va bien (menos de 1 M caminos lentos en 150 s); no es el problema.
- `449AB0`: sus 3 huecos de 64 bits guardan referencias (GC): bien como estan. Su coste son 3 bucles anidados sobre listas de cuerpos.
- `469060`: casi todos los huecos quedan en memoria por "escape": cada direccion que sale (10: 3F0, 3B0, 370, 318, 2C0, 268...) bloquea 128 bytes por encima, y juntas tapan los Vector2. Mejora posible: ventana = tamano real del struct (lo que la funcion copia/inicializa en esa direccion), con cuidado (un campo del struct podria parecer un Vector2 suelto).
- Ojo: `awk '/^uint64_t fa_X\(/'` coge el prototipo; usar `\) \{` para el cuerpo.
- Ventana de escape ajustada (`x64c.py`, `ventana(e)`): si en la direccion que sale solo hay copias de 128 bits sin `rep stos`, la ventana es esa tira de bloques; si no, 128. Desactivada por defecto el 18-12 (no da fps; riesgo de promover un campo de struct): `X64C_VENTANA=1` la enciende. En `469060` libera 26 parejas. C en `work/full_hojas7`, ARM 69,5 MB.
- PC: jungle 100 s, 0 excepciones, 39 GC. **Vita: 19,5-19,9 fps (registro_100829), sin cambio medible** respecto a 19,4-19,7. La .62 lleva instalada esta version.
- Muestreo con pila (18-12): con `-DX64_MUESTRA` el runtime lleva una pila de las funciones traducidas abiertas (`x64_mu_pila`); `CARRION_FOCO=<rva hex>` en `entorno.txt` reparte las muestras dentro de esa funcion por su hija directa (el propio foco = el y sus nativas; `1` = fuera). Compilacion en `work/full_muestra7` (de `full_hojas7`), VPK `work/vita/carrion_muestra7.vpk`; ahora es lo instalado en la .62.
- `4439F0` (registro_145255, 16,9 fps por el coste del muestreo): **~20 % inclusivo del hilo principal**. Dentro: `468690` 5,8, el propio y sus nativas 5,3, `450530` 3,4, `468D20` 2,2, `452F60` 0,9, `454660` 0,8, `455930` 0,7; el resto <0,5. Es la actualizacion de la fisica de la criatura en el hilo principal: lo que pesa es SinglePointBody (`468690`/`468D20`) y DistanceJoint (`450530`).
- `468690` (18-12): ya es corta (~180 lineas de C; en el camino normal solo hay clamps con min/max intrinsecos y lecturas de campos; las llamadas a ayudantes del runtime estan en caminos de error). Su 5,8 % viene de cuantas veces se llama (una por cuerpo de la criatura, por llamada virtual desde el bucle de `4439F0`), no de su cuerpo. Palanca posible: llamada directa con guarda (si el destino de la virtual es el de siempre, llamar sin DISPATCH) o meterla en linea en el bucle.
- Pausa a 100-200 fps y otras zonas a 60: en jungle el intercambio de GL tarda 0,1 ms por fotograma (la GPU acaba antes que la CPU) y GL es ~7 % del hilo principal, asi que el fondo y la geometria (73 dibujos, ~7600 vertices) pesan poco. En pausa se deja de actualizar el mundo (fisica de la criatura en el hilo principal ~20 %, hilo de fisica, enemigos, particulas): el fotograma de jungle es casi todo logica. Las zonas a 60 fps tendran menos cuerpos y articulaciones activas.
- Llamadas a `468690` (18-12, contador temporal, registro de `work/cuenta.log`): ~30 000/s, **~1 770 por fotograma**, ~2 us cada una (con el coste del muestreo). Por dentro: 53 % en `45D620` (rejilla espacial: calcula las celdas que ocupa el cuerpo y, si cambian, lo saca y lo mete con `45D7E0`/`45D930`), 45 % en ella misma.
- Llamada directa con guarda: descartada. Lo que ahorra es la busqueda de la virtual (~30 ciclos), unos 50 000 ciclos por fotograma = ~0,1 ms de ~56 ms. No paga una vuelta de compilacion.
- `45D620` por dentro (muestreo con foco): ella misma 2,2 %, `45D7E0` (sacar de la rejilla) ~1 %, `45D930` 0,1. Su llamada a `f_1680` es un ayudante de base de estaticos.
- **Bases de estaticos en linea** (18-12, `x64c.py`, `base_estatica`): los 252 ayudantes `lea rax,[X]; lea rcx,[Y]; cmp dword [rcx+8],1; jne; ret; mov rdx,rax; jmp cctor` (29 bytes exactos) se reconocen, y en sus 2 372 llamadas el caso de clase ya construida se hace en linea (`if(M32(Y+8)==1) rax=X, rcx=Y; else llamada`). Con llamadas limpias en la funcion, el camino rapido guarda tambien los conservados sucios (`@CSPILLB@`). `X64C_SIN_BASES=1` lo quita. Ventana de escape apagada. C en `work/full_hojas8`, ARM 70,8 MB.
- PC: jungle 120 s, 0 excepciones, imagen normal (la primera pasada tras compilar tardo en cargar). **Vita: 19,9-20,1 fps** (registro_181012, 0 excepciones en 190 s), antes 19,5-19,9: +1-2 %, en el borde del ruido. La .62 lleva esta version (`work/vita/carrion_bases.vpk`).
- `449AB0` (consulta de la rejilla: casillas x cuerpos, mascaras de colision): el JIT deja `mov` de derrames entre el `cmp` y el salto, y la fusion no se aplicaba. **Fusion a traves de mov** (18-12, `x64c.py`, `fusion`): se saltan mov/movzx/movsx que no escriben lo que lee el cmp/test (ni memoria si el cmp la lee). `X64C_SIN_FUSION_MOV=1` lo quita. ~1 150 saltos mas fundidos; ARM 70,78 -> 70,76 MB. C en `work/full_hojas9`.
- PC: jungle, 0 excepciones, imagen normal. **Vita: 19,7-20,0 fps** (registro_191806, 0 excepciones): igual que con las bases (19,9-20,1), sin ganancia medible. La .62 lleva esta version (`work/vita/carrion_fmov.vpk`).

## 18-12-2026, noche: fisica de la criatura reescrita a mano con Ghidra (.62, jungle sin sonido)
- Ghidra sin ventana: proyecto en `work/ghidra` (copia de Carrion.exe ahi: la ruta con `(x86)` rompe `analyzeHeadless.bat`), importado con `-noanalysis`; `tools/ghidra/Descompila.java <dir> rva...` (con `-scriptPath tools/ghidra`) crea la funcion y deja `desc_<rva>.c`. Ghidra pierde los argumentos de los intrinsecos min/max: el orden se saca del C traducido.
- Mecanismo: `tools/manual/m<RVA>.c` + `tools/manual.py <dir>` (tras hojas.py, y en `work/full` para el arnes): la traducida pasa a `fa_<RVA>_trad` y la manual se anade a su mismo .c. Lo raro (excepciones, GC posible) va por el codigo traducido para que el GC vea los mismos marcos. `X64C_SIN_MANUAL=1` no aplica nada. Arnes con `X64_COMPRUEBA_MANUAL=1` (al compilar): ejecuta la traducida y compara bit a bit.
- `468690` (caja y casillas de SinglePointBody): en nativo la caja (radio = max(s, s*k); min/max de dos puntos) y el calculo de casillas; si cambian, `fa_45D620` traducida. PC: 6 M llamadas comparadas, 0 distintas. **Vita: 20,3-20,6 fps** (registro_194048, 0 excepciones, imagen normal), antes 19,7-20,0.
- `tools/manual/*.c` (logica del juego reescrita) se sube al repositorio con permiso del usuario (18-12).
- `450530` (DistanceJoint) y `468D20` (integracion de SinglePointBody) tambien a mano, en el orden exacto de las operaciones float del x86 (sacado del desensamblado; el C de Ghidra reordena). `468D20` no llama a `E6970` (limita la longitud de la velocidad y el original tira el resultado; no escribe fuera de su pila). `manual.py` ya se puede repetir sobre un directorio.
- PC con comparacion: 7-8 M llamadas de cada una, 0 distintas, quieta y con `CARRION_PASEO=55` (criatura moviendose). La unica excepcion de .NET con paseo sale igual sin las reescrituras (es del juego).
- **Vita: 21,0-21,3 fps** (registro_220710, 0 excepciones en 190 s, imagen normal). La .62 lleva esta version (`work/vita/carrion_man3.vpk`).

## 19-12-2026: mas niveles en la Vita y _VitaComun sobre tirones (.62, 444 MHz, sin sonido)
- `_VitaComun` sobre tirones y cargas: la tarjeta es la principal fuente de tirones (una pagina ~130 ms, atascos de 1-2 s); cargar y descodificar en otro nucleo y subir a la GPU ~1 ms por frame, por franjas (`glTexSubImage2D` de 32 KiB; 1 MiB de golpe = 8,5 ms); `sceIoPread` sin lseek; guardados en otro hilo (el autoguardado por sala bloqueaba 1-2 s); precargar todo si cabe.
- Niveles (`work/niveles.sh`, 180-220 s cada uno, sin moverse), fps estables y tiempo de la linea de carga del juego:
  | Nivel | fps | Intercambio GL por frame | Carga | Nota |
  |---|---|---|---|---|
  | lab | 25,8 | 14,6 ms | 4,6 s | limitado por la GPU (o la espera al intercambio) |
  | water | 25,3 | 12,2 ms | 3,7 s | idem |
  | nuclear | 25,7 | 5,9 ms | 8,1 s | |
  | weapons | 25,0 | 0,5 ms | 7,6 s (18,3 s antes de la capa nueva) | CPU |
  | jungle | 21,5 | 0,1 ms | 5,8 s | CPU |
  | overworld | — | — | 23 s | **no cabe**: `OutOfMemoryException` con el bloque del GC lleno (202 de 207 MiB) |
- Weapons y overworld se cerraban al cargar por funciones de Windows que faltaban en la capa: `GetDynamicTimeZoneInformation` y `RegOpenKeyExW` (las pide `RainSplashes` -> `DateTime.ToBinary` -> zona horaria local). Anadidas a `runtime/win32mini.c` (con `RegCloseKey`, `RegQueryValueExW`, `RegEnumKeyExW`): sin registro, la hora local sale de `GetTimeZoneInformation`. Weapons ya juega.
- Una vez jungle tardo 171 s en "Tile gen. threads" (normal 6,8 s); repetido con y sin `449AB0` nativa salio 6,8 s las dos veces: no reproducido, vigilar.
- `449AB0` reescrita a mano (marco del invitado, g_cs y referencias derramadas como el traducido en cada llamada que puede llegar al GC). PC con comparacion: 5 M llamadas, 0 distintas (con paseo, 40 GC). Vita: 21,5 fps igual que traducida (el hilo de fisica no es el camino critico). `CARRION_SIN_MANUAL=1` (bits) manda las reescrituras con interruptor a la traducida para comparar en la Vita.
- Saltos entre pantallas: dentro de un nivel no hay cargas; las de verdad son al entrar en un nivel (4-8 s) y las zonas de overworld, que no se pueden medir hasta que overworld quepa en memoria. Siguiente: memoria de overworld (bloque del GC, codigo de 70 MB, texturas).

## 19-12-2026 (2): overworld cabe y el salto entre salas baja de 2,4 s a 0,3 s
- **Memoria:** el codigo x64 de `.managed` (13,7 MiB) no lo lee nadie con nuestra capa (PC: overworld 130 s con `.managed` sin acceso, `CARRION_CAPA=1 CARRION_SIN_MANAGED=1`; con el Windows real si se lee, su RtlVirtualUnwind mira el codigo). En la Vita la imagen va ahora al principio del bloque del GC (`w32_bloque_previo`), `.managed` no se carga y su sitio es del GC: **220 MiB para el GC** (antes 207). `CARRION_IMAGEN_APARTE=1` vuelve a lo de antes.
- **Overworld en la Vita:** juega a **25,7 fps** quieto (max 211 MiB). Carga 42 s (leer el nivel 7,8, casillas 23,2, objetos 10,6). Con `CARRION_NUCLEOS=3` las capas de fondo van de 8,7 a 4,2 s pero la carga total casi igual (41,4 s).
- **Paseo en la Vita:** `CARRION_PASEO=<s>` (vita/nativas.c), como el del arnes pero con el stick izquierdo y pulsos de R. `[tiron]` registra cada fotograma de mas de 300 ms.
- **Saltos entre salas:** cada cambio de sala el juego pide `GC.Collect()` completo y bloqueante (RhCollect `8DD430` desde `0x3F629A`): **1,97 s** en la Vita con ~200 MiB vivos (lo que FASE3B llamo "730 M instrucciones de f_64830": es el marcado del GC). `tools/manual/m8DD430.c`: `CARRION_GCLOG=1` lo registra; `CARRION_GC_SALA` (1 por defecto) lo hace solo de la generacion 1: **7-28 ms**, tiron total ~0,3 s (el resto es el juego rehaciendo sus render targets). Memoria estable 7 min. `CARRION_GC_SALA=0` = como el juego.
- Queda: los `Collect` completos desde `0x3D9C56` (de dos en dos, ~4 s, en cargas de zona grandes junto a tirones de 12-30 s) y esas cargas de zona; el `GC.Collect(2)` de `0x363038` al terminar de cargar el nivel.

## 19-12-2026 (3): GPU — precision rapida en los shaders (+10-15 % en los niveles limitados por la GPU)
- **Traza de fotograma GL** (`CARRION_TRAZA_GL=<fotograma>`, vita/nativas.c): tres fotogramas; cada pasada (destino), sus dibujos (programa, mezcla, textura) y su tiempo de GPU con `glFinish` al cambiar de destino (se guarda en memoria y se escribe al final; escribir en medio lo falseaba). Lab: **16 pasadas por fotograma**, casi todas de 705x400 con un solo quad: ~4-5,5 ms cada una; una de 176x100 ~1,5 ms (lo que cuesta el propio glFinish). Lo caro es el coste por pixel, no la geometria ni el numero de lecturas (la salida a 960x544 con una lectura: 5,8 ms).
- `CARRION_SHADER_VOLCAR=1` escribe en el registro la fuente de cada shader y que programa lleva cada uno (los del juego son de MojoShader y ya piden `mediump`).
- vitaGL compila sin `fastprecision`. `CARRION_SHADER_RAPIDO` (1 por defecto: `vglSetupRuntimeShaderCompiler(SHARK_OPT_FAST, 1, 1, 1)`; 0 = como vitaGL; 2 = ademas Ofast, sin ganancia y con un fotograma de 6 s). Imagen de lab igual (diferencia media 0,19/255, ruido de JPEG).
  | Nivel | antes | ahora | espera a la GPU por fotograma |
  |---|---|---|---|
  | lab | 25,8 | 28,5 | 14 -> 12 ms |
  | water | 25,3 | 28,1-28,9 | 12,2 -> 8 ms |
  | nuclear | 25,7 | 28,7-29,6 | 5,9 -> 2,5-3 ms |
  | overworld | 25,7 | 27,7-28,6 | 13 -> 9,5 ms |
  | weapons | 25,0 | 25,4 | 0,1 ms (CPU) |
  | jungle | 21,5 | 21,2-21,5 | 0,1 ms (CPU) |
- Siguiente en GPU: las pasadas siguen costando 3-4 ms netas cada una con shaders triviales; mirar el formato de los destinos (texturas lineales de vitaGL al leerlas) y la carga/guardado de cada escena (16 por fotograma).

## 20-12-2026: cuarto nucleo (CapUnlocker)
- CapUnlocker (GrapheneCt) **ya estaba instalado y cargado** en esa consola (`ur0:tai/config.txt`, *KERNEL, desde el 08-12; `plugins list`: loaded). No hubo que compilar ni tocar nada. Leido su codigo: ademas del nucleo 3 deja montar unidades del sistema y anula los `strcmp` del gestor de hilos.
- Medido en la Vita (150 s, sin moverse): `CARRION_AFINIDAD=15` (hilos del juego en los nucleos 0-3) frente a 7 (0-2): jungle 21,1 -> 21,4 fps, weapons 24,2 -> 25,0. Ganancia pequena (el hilo principal es el limite). Desde el 20-12 es 15 por defecto (`CARRION_AFINIDAD=7` vuelve a 0-2; sin CapUnlocker crear el hilo falla).
- `CARRION_AFINIDAD=15 CARRION_NUCLEOS=4`: jungle no termina "Tile gen. threads" en 150 s (con 4 hilos de generacion en 4 nucleos se queda atascado; con NUCLEOS=3 en overworld si iba). No usar sin mirarlo.

## 20-12-2026 (2): fisica reescrita a mano y parpadeo corregido
**Estado:** el usuario esta jugando en la .62 con `work/vita/carrion_fis6.vpk` (menu normal, sin sonido). No tocar la consola hasta que avise; despues leer `registro.txt` y soltar la reserva (`vita_reserva.sh soltar 62 "Carrion Vita"`). Sin commit ni push.
- **Por que espera el hilo principal en jungle:** dos pasos de fisica por fotograma; en uno espera casi todo el trabajo del hilo de fisica (~10 ms). Acortar ese trabajo acorta el fotograma.
- **Reescritas** (`tools/manual/`): fisica `449AB0` (cache de casillas), `447FB0`, `469060`, `468A00`; hilo principal `468BD0`, `437120`, `9DEF80`, `9DF0A0`, `403890`, `549140`. `CARRION_SIN_MANUAL=<bits>` vuelve a la traducida: 1, 2, 4, 8 las de fisica (en ese orden) y 16 las del hilo principal.
- **PC, bit a bit (`X64_COMPRUEBA_MANUAL`):** 0 diferencias en todas las comparadas. `549140`: su atajo nunca llego a dejar recuento, **sin comprobar**.
- **Vita, jungle, mismo VPK (fis2), sin espera al refresco:** traducidas 21,1-21,3 fps -> las cuatro de fisica 22,3-22,7. La criatura quieta en las dos. Las seis del hilo principal van en el VPK (fis4, fis5) pero **su ganancia no esta aislada**. En una pasada anterior (fis1) la criatura acabo en otro sitio: no se ha repetido, sin explicar.
- **Parpadeo de pantalla completa (lo vio el usuario; las capturas no lo ensenan):** con dos buferes y sin esperar al refresco, vitaGL da por libre el bufer que aun se muestra y la GPU lo pinta a la vista. Detector `CARRION_PARPADEO=1` (lee en cada refresco el bufer en pantalla):
  | jungle | destellos en 5 s | refrescos pintados a la vista en 5 s | fps |
  |---|---|---|---|
  | sin espera, 2 buferes | 17-27 | 22-36 | 22,3 |
  | con espera, 2 buferes | 0 | 0 | 20,0 |
  | con espera, 3 buferes (por defecto, fis5) | 0 | 0 | 19,9 |
  `CARRION_VSYNC=0` y `CARRION_TRIPLE=0` vuelven a lo de antes. Medido solo en jungle.
- **Pendiente 1, fallo intermitente en el PC:** `0xC0000005` direccion 0x1 en `4D510`, al recorrer el GC la pila durante la carga de jungle (marco `379520`, vuelta `379653`, fotograma 45-46), siempre igual. Con la version de hoy (modo comprobacion) 2 de unas 24 cargas; con todo por la traducida 0 de 18 (`work/arnes_sin`, sin modo comprobacion y con otro lanzador). No basta para culpar a lo de hoy. No visto en la Vita. Registros: `work/arnes/stderr_cuelgue.txt`, `stderr_fallo_con_4.txt`.
- **Pendiente 2:** repetir la medida de parpadeo con fis6 (con el detector puesto el intercambio esperaba 5-7 ms; sin el, 0,1 ms).
- **Sin comprobar en la Vita:** partida entera, guardar y volver a cargar, volver al menu desde una partida.
- Herramientas en `work/`: `mide.sh`, `rafaga.sh`, `jugar.sh` (abre el menu normal y deja la consola reservada), `repite.ps1` (cargas repetidas en el PC).

## 20-12-2026 (3): guardar partida
- **Lo vio el usuario jugando** (menu normal, partida nueva): al guardar, `Save error: Unable to find an entry point named 'BCryptOpenAlgorithmProvider'` y `checkpoint_0.crn` de 0 bytes; al cargar, `Invalid file signature`. Cada partida lleva SHA-1 de `BCrypt.dll`, que la capa no tenia. Hechas las siete funciones en `runtime/win32mini.c` (SHA-1 comprobado con hashlib: 349 tamanos, 0 distintos).
- **Vita (`carrion_fis6.vpk`):** guardar en jungle deja `checkpoint_0.crn` de 301 460 bytes; cerrada y vuelta a abrir la aplicacion, CONTINUE la carga (25,2 fps, 0 excepciones). Jungle va a 25 fps sin el detector de parpadeo: los 20 de fis5 se midieron con el detector puesto.
- **"Mod Loader" del menu cerraba el juego con error:** lanza otro proceso (`CreateProcessW`). Ahora se acepta; deberia cerrarse limpio (**sin probar en la Vita**). Los mods no estan soportados.
- **`vita-elf-create` se rompe (0xC0000374) segun la disposicion del ELF:** `construir.ps1` reintenta con relleno en `.text`. Antes de copiar una VPK, mirar que sea nueva.
- Pruebas: `CARRION_PULSA=seg:boton,...` (Vita, pulsaciones programadas; X = 16384, abajo = 64), `CARRION_USUARIO=<carpeta>` (PC con `CARRION_CAPA=1`: no toca las partidas reales). En la ventana oculta del PC el juego no recibe el teclado dentro del nivel.

## 21-12-2026: generador para publicar (v0.1.0-alpha)
- `CONVERTIR.bat` -> `tools/convertir.py`: de la copia de GOG saca `work/para_la_vita/` (VPK y datos). Todo en Windows, sin WSL: el desensamblado de binutils de MSYS2 es identico al de WSL. Rechaza la copia de Steam (`steam_api64.dll`) y cualquier `Carrion.exe` con otro SHA-256.
- Es la cadena de siempre con las rutas sueltas; `vita/construir.ps1` sigue para el trabajo diario. **Si cambian las opciones de compilacion, las librerias o los fuentes de uno, cambiar los dos.**
- Notas y pasos del release: [PUBLICAR.md](PUBLICAR.md). La VPK generada nunca se adjunta: lleva codigo del juego.

## 21-12-2026 (2): `4439F0` reescrita a mano
- `tools/manual/m4439F0.c`: el bucle de cuerpos hacia cuatro llamadas virtuales por cuerpo (`468AF0`, `468D20`, `468690`, `468B50`). Para `SinglePointBody` van seguidas en linea; `45D620` solo si cambia de casillas; los demas tipos por sus virtuales. Pide a la cache los cuerpos siguientes. `CARRION_SIN_MANUAL=32` vuelve a la traducida.
- **PC, bit a bit, cuerpo a cuerpo:** jungle (quieta y con paseo), weapons y water, 0 distintos (mas de 12 M de cuerpos). Modo normal (sin comprobacion, `work/arnes_norm`): jungle y weapons con paseo, 80 s, 0 fallos.
- Por llamada en jungle: ~1000 cuerpos (97 % por el camino rapido), ~9 cambian de casilla, ~1200 restricciones: `450530` 928, `454660` 166, `452F60` 97, `455930` 11; `45F420` (PlatformerBody) 23 cuerpos. En water: `454660` 271, `450530` 102.
- VPK: `work/vita/carrion_fis7.vpk`. Instalada en la Vita y medida (jungle, 135 s por pasada, criatura quieta, sin espera al refresco, **CPU a 500 MHz**, no 444: no comparar con las tablas de antes), 0 excepciones:
  | Pasada | fps estables | dibujos |
  |---|---|---|
  | nueva 1 | 26,5-26,7 | 64 (otra escena) |
  | antigua 1 (`CARRION_SIN_MANUAL=32`) | 24,8-25,1 | 73 |
  | antigua 2 | 25,1-25,6 | 73 |
  | nueva 2 | 26,1-26,3 | 73 |
  | nueva, ajustes normales | 26,2-26,6 | 73 |
  Ganancia: ~+1 fps (~4 %).
- **`454660` (MalleableDistanceJoint) y `452F60` (FuzzyAngleJoint) reescritas** (`tools/manual/`); `4439F0` las llama directas. `CARRION_SIN_MANUAL=64` vuelve a las traducidas (96 = las tres). PC, bit a bit: `454660` 2,5 M llamadas (jungle, weapons, water) y `452F60` 300 000 (jungle), 0 distintas; modo normal jungle 95 s, 0 fallos. `454660` pesa sobre todo en weapons (~520 por paso). VPK `work/vita/carrion_fis8.vpk`: **sin instalar ni medir en la Vita**.
- **fis8 en la .75 (21-12, 16:04-16:45, CPU 500 MHz, sin espera al refresco, 120 s por pasada, criatura quieta):** sin diferencia medible entre nuevas y antiguas (`CARRION_SIN_MANUAL=64`).
  | Pasada | jungle | weapons |
  |---|---|---|
  | nuevas | 26,1-26,6 / 26,1-26,6 | 28,3-28,5 / 28,4-28,5 |
  | antiguas | 25,3-25,8 / 26,0-26,5 | (se corto en la carga) / 28,3-28,4 |
  Se quedan (no empeoran y en el PC son identicas bit a bit), pero no dan fps: con la criatura quieta pesan poco.
- **Muestreo del hilo principal con fis8** (`work/full_muestra10` actualizada con los 7 .c de `full_hojas9`, VPK `work/vita/carrion_muestra11.vpk`, `registro_163128`, `CARRION_MUESTRA=99:60`, 22,7 fps por el coste del muestreo): espera al hilo de fisica `74524` **16,3 %** (antes 19,2), `4439F0` 5,8 (ya con los cuerpos en linea), stubs de GL `C3xxxx` ~10 (C3E7A0 4,6, C3F240 2,0, C3F2B0 1,4, C42390 0,9...), `443530` 3,4, `450530` 2,7, `536EA0` 1,8, rayos `44AC90`+`44B730` 3,2, `403890` 1,5, `437120` 1,2, `9DF0A0`+`9DEF80` 2,2; `454660` 0,6. El resto, por debajo del 1 %.
- **Cierres en la carga (2 de 14 pasadas el 21-12):** `WA1` (weapons, registro_161643: el registro se corta a los ~25 s, sin volcado) y el muestreo del hilo 3 (jungle, registro_163938: carga lentisima con tirones de 2-4 s, registro hasta ~55 s). Este ultimo dejo volcado (`work/medidas/volcados/psp2core-1797892864-...`; leer con `PATH=/c/vitasdk/bin:$PATH python -I tools/vita_core.py <volcado> work/vita/carrion.elf`, el ELF de muestra11): hilo principal, causa `0x30004`, pc en `f_503F0+0x1A6`, r0=0x88C00000; pila `f_47030`, `f_3E770`, `f_37520`, `f_3F810`, `f_3F6E0`, `f_3B250`, `f_470E0`, `f_74360`... (RVA bajas: el runtime de CoreRT, probablemente el GC). No es la fisica nueva (paso con nuevas y con antiguas). Parece el mismo cierre del GC visto en el PC: siguiente tarea de estabilidad.
- **Causa del cierre (21-12, PC):** en el PC se reproduce a voluntad con el GC forzado (`CARRION_GCSEG=8 CARRION_GEN0=256`, `work/repite_gc_estres.ps1`): 13 de 16 cargas de jungle (sin forzar, 0 de 32). Arnes de diagnostico `work/arnes_gc` (objetos de `arnes_norm` + `work/full_gc/p01/t0003.c` con `gc_hueco_malo` en `f_503F0`: imprime el hueco y las vueltas cercanas; `tools/rva_fun.py` las pasa a funciones). El hueco con 1 es el `push rdi` del prologo de `f_536180`, llamada desde `f_536230+0xBB`: alli `rdi` es el 2.o argumento (un objeto) que el JIT da por vivo en la llamada, pero nuestro analisis lo da por muerto (no se lee despues) y no lo copiaba a `g_cs[3]`; `fa_536180` empujaba el `g_cs[3]` viejo (1). La regla del 17-12 (guardar tambien los conservados cambiados) solo se aplicaba en funciones con llamadas limpias. Parche a mano de esa llamada: 0 de 8 con el GC forzado.
- **Arreglo:** `x64c.py`, `X64C_SUCIOS` (por defecto 1): en todas las funciones, cada llamada con `@CSPILL@` guarda los conservados vivos y los cambiados desde el ultimo guardado (`sucios_cs`). `X64C_SUCIOS=0` = como antes. Retraduccion en `work/cadena10.sh` -> `work/full` y `work/full_hojas10` (+54 000 guardados en g_cs, +3 %; codigo ARM 70,1 MB).
- **PC con el arreglo** (`work/arnes_10`, GC forzado): jungle 0 de 12 cargas (antes 13 de 16), weapons 0 de 9, water 0 de 9.
- **Vita con el arreglo** (`work/vita/carrion_fis9.vpk`, instalada en la .75, 21-12 18:34-18:48): jungle con `CARRION_GEN0=256` dos veces (90 s, aun cargando: con el GC forzado la carga es muy lenta, pero pasa la parte donde caia), weapons con `CARRION_GEN0=256` (carga y juega a 28,3 fps), 0 excepciones y sin cierres; jungle normal 25,8-26,3 fps (fis8: 26,1-26,6; el coste de los guardados es pequeno). En la Vita el cierre salia 2 de 14 sin forzar: 4 pasadas no bastan para descartarlo alli; la prueba fuerte es la del PC.
- **Muestreo rotativo con fis8 (muestra11, 21-12 20:19, `registro_201918`, `CARRION_MUESTRA=1`, jungle 240 s, 0 excepciones):** el hilo de fisica fue el indice 3 (0x400501DB). **60,1 % esperando** (`74524`), 16,7 % fuera del traducido; trabajo repartido: `449AB0` 4,7, `469060` 2,9, `447FB0` 2,2 (las tres ya reescritas), `4605D0` 1,7, `9B39C0` 1,6, ordenacion `AD3A80` (PickPivotAndPartition) 0,9 + `AC7160` (SwapIfGreater) 0,3, `46D9A0` 0,7, `8E84F0` (StelemRef) 0,7, el resto < 0,6. El hilo principal en el mismo pase: espera 16,6 %, `4439F0` 6,2, GL `C3E7A0` 4,7... (igual que antes). Los hilos 1 y 2 duermen. Los metodos del juego no tienen nombre en los metadatos.
- Conclusion: el hilo de fisica trabaja ~40 % del tiempo y su coste esta muy repartido (la funcion mas alta, ya reescrita, es ~12 % de su trabajo). Recortar la espera del principal (6-7 ms por fotograma) exige bajar el paso de fisica entero o reordenar cuando se espera; el hilo principal (83 % trabajando) sigue siendo el limite.
- Nota: tras este muestreo la .75 tiene instalado **carrion_muestra11** (mas lento, con el fallo del GC); reinstalar `work/vita/carrion_fis9.vpk` antes de jugar o medir.
- **Coste de GL en el hilo principal (fis9, jungle, `CARRION_TIEMPOS=1`, `registro_213307`, 24 fps):** por fotograma, espera al hilo de fisica 6,5 ms; `glClear` **1,8 ms (18 llamadas)**; `glDrawElements`+`glDrawArrays` 1,4 ms (72 dibujos, ~19 us cada uno); intercambio 0,4; `glActiveTexture` 0,24 (290 llamadas); `glUniform4fv` 0,2; el resto de estado < 0,12 cada uno. GL en total ~4,5 ms de ~41 (11 %). Los `C3xxxx` del muestreo son envoltorios de delegado del juego que llaman a estas nativas.
- Por que cuesta `glClear`: en vitaGL cada borrado tras cambiar de destino abre escena (`scene_reset`: `sceGxmEndScene`/`BeginScene`); el coste es el cambio de escena, no el borrado. Quitar borrados sin quitar pasadas lo pasaria al primer dibujo.
- **Estructura del fotograma de jungle (traza GL del PC, `work/traza_gl_pc.ps1 -Fr 30000`, `work/arnes_traza/f30000.txt`):** 15 enlaces de destino y 17 borrados: fb4 280x168 (2 dibujos), **fb0 (pantalla) borrado sin ningun dibujo**, fb1/fb2/fb5/fb1 a 280x168 (el mundo: 14, 14, 11, 9 dibujos), cadena de 5 pasadas pequenas fb6 280x168 -> fb7 320x180/2 -> fb8 160x90 -> fb7 -> fb6 (1 dibujo cada una, resplandor), fb2/fb1/fb2, y fb0 al final (borrado + 1 dibujo). En el PC el juego va a ~500 fps sin limite.
- **Borrado diferido del destino 0** (`vita/nativas.c`, `CARRION_BORRADO_DIFERIDO`, 1 por defecto, 0 = como antes): el borrado de la pantalla se guarda con su estado y se hace antes del primer dibujo, lectura o intercambio; si antes llega otro borrado que lo cubre, se omite. Quita la escena vacia del principio. Misma imagen por construccion. VPK `work/vita/carrion_gl1.vpk` (fis9 + esto), **medido en la .75 (21-12 23:03, jungle 160 s, mismo VPK):** encendido 23,6-23,9 fps, 503 de 600 fotogramas sin la escena vacia, `glClear` 391 ms por 10 s; apagado 23,4-23,8 fps, `glClear` 446 ms. Ahorro ~0,2 ms por fotograma (dentro del ruido en fps). Capturas `vita_225944.jpg` (encendido) y `vita_230310.jpg` (apagado): misma imagen, sin defectos (la camara se movio un poco). 0 excepciones. Queda encendido por defecto. Las pasadas de 100 s no sirven en jungle: la carga tarda ~90 s (tiron de ~43 s hacia el fotograma 320). **Instalado en la .75: carrion_gl1.**
- La cadena fb6->fb7->fb8->fb7->fb6 usa el programa 0x10 con el sombreador `017` (volcado en `work/arnes_traza/shaders`): desenfoque en cruz de 9 lecturas (+-1 y +-3 texeles en x e y, pesos 6/4/1). Es un desenfoque que baja a 1/2 y 1/4 y vuelve a subir: resplandor/brillo.
- Lo que queda en GL es estructural: 15 escenas por fotograma. Recortar la cadena de resplandor (5 escenas) seria un recorte de efecto visible.
- **Recorte del desenfoque de la iluminacion** (`vita/nativas.c`, `CARRION_RESPLANDOR`): el sombreador 019 del juego MEZCLA la textura desenfocada con la luz (no la suma), asi que no se puede dejar en negro. Modos: 1 = como el juego (por defecto hasta decidir); 0 = solo la primera pasada de la cadena (desenfoque a tamano completo, sin bajar/subir); 2 = la cadena entera en fotogramas alternos. El sombreador se reconoce por su fuente (9 `texture2D`, `0.03125`, `vec4(6.0`); los destinos, por haber dibujado con el. VPK `work/vita/carrion_gl2.vpk` (fis9 + borrado diferido + esto).
  | Pasada (.75, 21-12 23:37-23:51, 160 s, sin `CARRION_TIEMPOS`) | fps | pasadas omitidas / 600 fot. |
  |---|---|---|
  | jungle modo 1 | 26,0-26,7 | 0 |
  | jungle modo 0 | 26,9-27,3 | 1129 |
  | jungle modo 2 | 26,8-27,1 | 702 |
  | lab modo 1 | 27,4-29,1 (GPU 14-16 ms por fotograma) | 0 |
  | lab modo 0 | **35,3-36,0** (GPU 9,5-9,7 ms) | 1121 |
  0 excepciones en todas. Capturas `vita_233011/233719/234043` (jungle 1/0/2), `vita_234410/234735` (lab 1/0; diferencia media 0,8/255, escena oscura); juntas en `work/medidas/resplandor_comparacion.jpg`. En jungle con modo 0 el halo rojo de la criatura parece mas corto (la criatura no estaba en el mismo estado: no es una comparacion limpia). Las omitidas son menos de las 4 esperadas por fotograma: la cadena no corre todos los fotogramas o tiene menos pasadas en la Vita; sin mirar.
  Nota: con `CARRION_TIEMPOS=1` jungle iba a ~23,8; sin el, 26-26,7.
- **22-12: modo 0 por defecto** (lo eligio el usuario). VPK `work/vita/carrion_gl3.vpk`, **instalado en la .75**. Medido (00:15-00:25, 160 s, 0 excepciones): water modo 0 **32,9-34,0** fps (GPU 8,9-9,3 ms) frente a modo 1 28,3-30,0 (10-11,6 ms); overworld modo 0 **34,6-36,1** (7,4-7,9 ms) frente a 27,6-29,3 (11,6-13,1 ms). Capturas `vita_000802`/`001507` (water 0/1), `vita_001835`/`002202` (overworld 0/1).
- **Arbol del hilo de fisica** (perfil del PC del 14-12, anterior a las reescrituras, `python -I tools/perfil_ver.py work/arnes_perfil/perfil_S_jungle_.txt 9 1.5`): raiz `443DD0`, ~1550 elementos por fotograma (dos pasos); por elemento `449AB0` 38 %, `9B39C0` 23 % (-> `469060` 16 %, `4605D0`+`664B90` 5 %), `447FB0` 10,5 %, `468A00` 7,8 % (todas salvo 9B39C0/4605D0 ya reescritas); ordenacion `B4E1C0`->`AD3xxx` 5 %, `9B3A50`+`9B8530` 4 %, `A4B300` 2,6 %, `2963A0`/`7F034` 2 %, `A4A960` 2 %. Lo que queda esta repartido: poco que ganar reescribiendo.
- Siguiente: jungle y weapons siguen por debajo de 30 por la CPU del hilo principal.
- Pruebas en paralelo en el PC: cada `arnes.exe` con su carpeta de trabajo, `CARRION_CAPA=1` y su `CARRION_USUARIO` (si no, chocan por `gamelog.txt`).
- VitaLoaderRedux, vita-loader de IDA: cargan modulos de la Vita en Ghidra/IDA; aqui no aportan (el juego es un .exe de Windows x64, y de nuestro ELF ya tenemos fuentes y simbolos).

## [Vita3K] 22-12-2026: depuracion sin consola — arranca hasta vitaGL y el emulador cae
- Vita3K del usuario en `E:\Vita3k` (v0.2.1 4190-fab6bfc7, octubre; su `config.yml` apunta a otro PC). **No se toca:** copia en `work/vita3k/emu` con `config.yml` propio (`pref-path` = `work\vita3k\fs\`, OpenGL, validacion/discord/actualizaciones apagados). Lanzar minimizado con `work/vita3k/lanza.ps1 -A @('--frontend','sdl','-r','CRRN00001') -S 120`; salida en `work/vita3k/salida.txt`, registro del juego en `work/vita3k/fs/ux0/data/carrion/registro.txt`.
- FS emulado: firmware 3.74 instalado (`PSVUPDAT.PUP` oficial que dejo el usuario en Descargas, `--firmware`), `ur0:data/libshacccg.suprx` bajado de la .75 (3.407.920 bytes), `ux0:data/carrion` con `datos.tar`/`audio.tar`/`glsl.tar` de `work/datos_gog` (ya desempaquetados) y `juego/Carrion.exe` copiado de GOG. VPK instalado: carrion_gl3.
- Lo que va: el VPK arranca, desempaqueta, carga Carrion.exe (118163 funciones), arranca el runtime y el GC, crea hilos (el nucleo 3 falla y cae a 0-2 como debe), carga libshacccg (LLE) y arranca vitaGL. Con `CARRION_PRUEBA=graficos CARRION_SHADER_RAPIDO=0` compilan los 29 shaders del juego.
- Lo que falla: Vulkan cae al crear un bufer (`vma::Allocator::createBuffer: ErrorInitializationFailed`, GTX 1660 Ti): usar OpenGL. Con OpenGL, el emulador cae (EXCEPTION_ACCESS_VIOLATION, "DEP violation at address 0x0", del anfitrion) poco despues de arrancar vitaGL: en el juego, tras `vitaGL en marcha` o tras los thunks; en la prueba de graficos, al enlazar el primer programa. `vglMemFree` da 0 KiB en el emulador. Probado sin efecto: `memory-mapping: disabled` (cae antes), `cpu-opt: false` (se apaga a los 7 s), `CARRION_GLVRAM=64`. El gdbstub no ayuda (cae el proceso entero). LunaNights ve algo parecido con su juego vitaGL.
- **Build reciente** (continuous v0.2.1 4713-187b09ede, `windows-latest.zip` 38.595.825 bytes de GitHub Vita3K/Vita3K, descargado con permiso; en `work/vita3k/emu2`, lanzar con `lanza.ps1 -Emu emu2`): llega mucho mas lejos. Carga jungle ("Loading level: jungle ... Done", 8,6 s), arranca el hilo de fisica, dibuja fotogramas (~7 fps al principio, sin valor como medida) y compila shaders con libshacccg (tambien con precision rapida). Se para siempre en el mismo sitio: tras compilar el shader de pixeles `95BA63BF` (dos texturas, mezcla de color simple; fuente en el registro con `CARRION_SHADER_VOLCAR=1`), al usarlo: el emulador cae (EXCEPTION_ACCESS_VIOLATION del anfitrion) o el hilo principal se queda colgado (con el volcado de fuentes activo). Igual con `spirv-shader: true` y con `high-accuracy: true`. Fallo del emulador con ese programa (en la Vita el mismo VPK va bien); sin seguir.
- Uso posible ahora: probar arranque, carga de datos, runtime, GC y carga de nivel sin la consola (todo eso funciona en el emulador hasta ese shader). Nada de fps ni de imagen.

## 22-12-2026: perfil nuevo del hilo principal en el PC (con las reescrituras)
- Construccion: `python -I tools/perfil_c.py work/full_hojas10 work/full_perfil10`; `pc/compilar_pc.ps1 -Src work\full_perfil10 -Out work\arnes_perfil10 -Hilos 6 -Perfil` (~13 min); `pc/medir_nivel.ps1 -Nivel jungle -Fps 30 -Ventana 40:55 -Dir work\arnes_perfil10` (ventana oculta, GOG, `CARRION_USUARIO` propio, capa propia). `perfil_c.py` ya no instrumenta un `X64_ENTRY` sangrado (vía rapida de `m469060.c`: rompia la compilacion).
- Las funciones reescritas a mano no llevan contadores de instrucciones: en este perfil salen mas baratas de lo que son. Cuenta instrucciones x64, no tiempo de la Vita: hay que confirmarlo con el muestreo en la consola.
- Jungle (15 s, sin jugador): hilo principal 1,68 M instrucciones por fotograma (el 16-12 eran 4,1 M), fisica 0,64 M. Dibujo (`414190`) 58 %, actualizacion (`414060`) 42 %. `MathF.Max/Min` (`2743E0`/`278D00`) ya van en linea.
- Propias mas altas sin reescribir: `4B0110` 4,6 % (171-248 llamadas, desde `545170`/`5447D0`, dibujo), `44B730` 3,8 %, `44AC90` 3,4 % (llama a `44B730`), `536EA0` 2,5 %, `57C8E0` 2,3 %, `8E84F0` 2,3 %, `443530` 1,9 % (un bucle de listas: no compensa). Ramas incluidas grandes: actualizacion de entidades `559230` 16,5 %, `CE6030` 12 % (bajo `66ED10`), `586F20` 9,8 %, `4058F0` 9,5 %, `62C600` 8,6 %.
- **`44B730` reescrita** (`tools/manual/m44B730.c`, bit 128 de `CARRION_SIN_MANUAL`): rayo contra los segmentos fijos, con sus hojas `6645F0` (caja) y `664B90` (corte) en nativo. Va entera la traducida si hay bucle de cuerpos (mascara & `0xFFFFFFFFFFF7EFEE`) o si la lista de impactos podria crecer. El impacto guarda la referencia a nulo sin barrera (guardar nulo no marca tarjetas). **PC** (`work/arnes_cm`, `X64_COMPRUEBA_MANUAL`, jungle 75 s): 200.000 llamadas nativas, 30.899 impactos, **0 distintas**. VPK `work/vita/carrion_r44b.vpk` (gl3 + LiveArea + esta). **Sin medir en la Vita.**
- **`CDD120` reescrita** (`tools/manual/mCDD120.c`, bit 256): `Array.IndexOf` de enteros con su busqueda `CE4E70`, ~1.000 llamadas por fotograma (3,2 % del hilo principal en el PC, las dos juntas). Excepciones por la traducida. **PC**: 1,2 M llamadas comparadas, **0 distintas**. VPK `work/vita/carrion_r2.vpk` (r44b + esta). **Sin medir en la Vita.**
- Lo que queda en el perfil del PC son funciones de ~1 % (`45F760` 0,9 %, `A17E30` 1,1 %...) o envolturas de llamadas: antes de seguir, medir r2 en la Vita para ver cuanto rinde cada reescritura.
- **Comprobacion en todos los niveles (PC, 22-12, `work/comprueba_niveles.ps1`, arnes `work/arnes_cm` con `X64_COMPRUEBA_MANUAL`): 0 distintas en los 14** (jungle, bunker, bureau, junkyard, lab, mines, nuclear, overworld, water, weapons, sequence0-2, ending), 0 excepciones de .NET. `44B730` entre 100.000 y 1,1 M llamadas por nivel, `CDD120` entre 200.000 y 3 M. Weapons y sequence1-2 necesitan mas de 65 s de carga en el arnes (pasada de 110 s). **Un arnes cada vez** (dos a la vez se paran) y **con la pantalla encendida**: con el PC 4 h sin uso el arnes se paraba a los 10-20 s en todos los niveles, tambien `arnes_10`; con el usuario delante, normal.
- **Descartada** por ahora: `4B0110` (dibujo: llama a siete funciones, tres veces cada una; su coste propio es poco). `44AC90` se descarto el 22-12 y se reescribio entera el 23-12 (abajo).

## 23-12-2026: rayos y desenfoque (PC y Vita)
- **`44AC90` reescrita** (`tools/manual/m44AC90.c`, bit 512 de `CARRION_SIN_MANUAL`): rayo por la rejilla, con segmentos y cuerpos en nativo y sin llamadas (no hay GC a mitad). Si toca la caja de un cuerpo que exige la llamada virtual, o la lista creceria, deshace y va entera la traducida. Comparte `rayo_hojas.h` con `44B730`. Nativas entre el 86 % (lab) y el 100 % de las llamadas.
- **`449770` reescrita** (`tools/manual/m449770.c`, bit 1024): cuerpos de un rectangulo de casillas que casan con una mascara. Barrera del GC en linea. 100 % nativas.
- **Desenfoque** (`tools/manual/m42A190.c`): con `CARRION_RESPLANDOR=0` (por defecto en la Vita) las pasadas 2 a 5, que ya se omitian al llegar a GL, ni se preparan. Deberia dar la misma imagen que el modo 0 anterior (capturas del 23-12, abajo).
- **Comparacion en el PC: 0 distintas en los 14 niveles** (hasta 780.000 llamadas de `44AC90` y 180.000 de `449770` por nivel). `ending` y `sequence0` apenas usan estas dos funciones: no llegan al primer recuento.
- **CPU del hilo principal en el PC** (`work/arnes_n`, sin comparaciones, OpenGL nulo, 30 fps, `CARRION_CPU=1`, `work/mide_cpu.ps1`; una sola pasada por variante, con ruido de varias centesimas):
  | ms por fotograma, tras la carga | antes | + rayos y cuerpos | + desenfoque |
  |---|---|---|---|
  | weapons (media de 6 tramos) | 5,56 | 5,16 (-7 %) | 4,93 (-11 %) |
  | jungle (media de 2 tramos) | 4,84 | 4,58 (-5 %) | 4,67 (sin diferencia clara) |
  Es CPU del PC: no se traduce directamente a fps de la Vita.
- VPK `work/vita/carrion_r3.vpk` (r2 + estas tres), **instalado y medido en la .75 (23-12, 08:00-08:18)**: 160 s por pasada, una pasada cada una, sin sonido, sin espera al refresco, sin jugar, 0 excepciones (`work/mide_r3.sh`, media de los 10 ultimos tramos):
  | Nivel | la1 (mismo codigo que gl3) | r3 | registros |
  |---|---|---|---|
  | weapons | 29,1 fps | **35,4 fps (+22 %)** | `080017` / `080735` |
  | jungle | 26,9 fps | **28,5 fps (+6 %)** | `080401` / `081455` |
  r3 lleva tambien `44B730` y `CDD120` (r2), que no se habian medido: la mejora es del conjunto. Peor fotograma: ~65-70 ms en ambas. Jungle sigue por debajo de 30. Capturas en `work/medidas/r3_comparacion.jpg`.
- En la .75 quedaron el `entorno.txt` y el `argumentos.txt` de una prueba anterior nuestra (`CARRION_SINSONIDO=1 CARRION_VSYNC=0 CARRION_RESPLANDOR=1`, `-level overworld`): abre en overworld, con el desenfoque completo y mas lento. **Dejarlos en los valores normales antes de que se juegue.**
- **Perfil nuevo** (`arnes_perfil10`, nombres de clase con `perfil_ver.py`): weapons 2,22 M instrucciones por fotograma en el principal, humanos 35 % (los rayos de `50CC60`, 26 %), fisica `664B90` + `4605D0` 72 % de su hilo. Jungle 1,60 M: dibujo 58 %. Plantas, objetos colgantes y `HivePlace` ya comprueban si estan en pantalla antes de dibujarse: ahi no sobra dibujo.
- **Candidatos:** `4605D0`+`664B90` en el hilo de fisica (weapons, exacto). Con cambio visible, pendiente de decidir: simular a menor ritmo los tentaculos y plantas lejanos.
- **Caidas al cargar `sequence2` en `arnes_cm`: eran del arnes, no del juego.** La comparacion de `449AB0` llamaba a la traducida con los punteros de antes; si el GC movia los objetos durante la nativa (crecer la lista, o la cache de tipos de `8E84F0`), leia basura. Caia tambien con las reescrituras nuevas apagadas. Corregido (`m449_movido`): 18 cargas de 18 bien (antes, ~1 de cada 4). La rama no se compila en la Vita.
- **Pantalla apagada:** con ella apagada Windows solo da el OpenGL basico y el juego falla con `NoSuitableGraphicsDeviceException`. `CARRION_GLNULO=1` (o `-GlNulo` en `medir_nivel.ps1`) usa un OpenGL que no dibuja y funciona siempre; no sirve para imagenes.
- El registro del arnes va con bufer: caracter a caracter, a ratos escribia ~20 bytes/s y el juego parecia colgado al arrancar.
- `CARRION_OTROS=1` vuelca lo que hacian los demas hilos en un fallo; `work/cargas.ps1` repite cargas cortas para medir la frecuencia de una caida.

## 23-12-2026: jungle, hilo de fisica
- En la .75, jungle: el hilo principal espera al de fisica ~7 ms por fotograma (`[espera]` de `registro_081455`: ~290 esperas y 2000 ms cada 10 s). r3 va a 28,5 fps: faltan ~1,75 ms para 30.
- **`664B90` reescrita** (`tools/manual/m664B90.c`, bit 2048): corte de dos segmentos, con la hoja de `rayo_hojas.h`. PC con comparacion: 0 distintas en los 14 niveles (hasta 5 M llamadas por nivel). **Sin mejora medible** en el PC (jungle, CPU del otro hilo mas cargado, con OpenGL nulo: 1,43 ms sin ella y 1,46 con ella, dos pasadas cada una; ruido). Sin medir en la Vita.
- `7F034` es `ceilf` (1.686 llamadas por fotograma, ~25 instrucciones): no se reescribe, el compilador ya la deja casi optima.
- `4605D0` (choque de cuerpos contra segmentos, ~7 % del hilo de fisica en jungle) sigue traducida: reescritura grande para una ganancia estimada de menos de 1 ms.
- Para los ms que faltan quedan recortes visibles: plantas de jungle (`SimplePlant`, actualizacion `536EA0` 2,8 % y dibujo 2,7 % del hilo principal en instrucciones del PC). Sin decidir.
- **Plantas quietas** (`tools/manual/m536EA0.c`, `CARRION_PLANTAS_QUIETAS=1`, apagado por defecto): se salta el muelle y el viento de las plantas (sin balanceo ni reaccion al rozarlas). Ahorro estimado ~0,8 ms en la Vita, **sin medir**. En capturas del PC (jungle, quieto) se ven igual. VPK `work/vita/carrion_r4.vpk` (lleva tambien `664B90`), sin probar en la Vita.
- **Carga de jungle en la Vita (`registro_081455`): ~105 s desde que se abre hasta jugar**, con fotogramas de 22 y 43 s. El juego genera las capas del nivel en un solo hilo (`Layer generated in ... 1 threads`). Sin diagnosticar.

## 23-12-2026: tiempo de carga de jungle (investigado, sin cambios)
- Vita (`registro_081455`): 0-7 s arranque; 7-30 s inicializacion (fotogramas de 2-4 s, sin identificar); 30-52 s cargar nivel (`Done` 21,3 s); 52-102 s despues, con dos `Layer generated` de 17,5 y 19,1 s (1 hilo). Jugable a los ~105 s.
- PC, perfil de la carga (`arnes_perfil10`, `-Ventana 0:65`, `perfil_carga2.txt`, instrucciones x64):
  - Generacion de capas (4 hilos en el PC): `SimplexNoise.OpenSimplexNoise` `34B1D0` **~55 %** (funcion pequena y pura) y `Scene.LookGenerator` `407A40` ~26 %.
  - Hilo principal: `Lz4DecoderStream` `301000` **20-35 %** (~1.000 M instrucciones), recolector de .NET (`64830`, `6D4F0`, `678xx`) ~20 %, JSON del nivel ~13 %.
- **Estimado, sin medir:** ruido en nativo ~14 s menos; LZ4 en nativo ~5 s; `LookGenerator` ~6 s.
- `CARRION_NUCLEOS=4` (generar en paralelo) se atasca en jungle (nota antigua, arriba): no usar sin mirarlo.

## 23-12-2026: ruido y LZ4 en nativo (comprobado en PC, SIN MEDIR en la Vita)
- `m34B1D0.c` (ruido, bit 4096 de `CARRION_SIN_MANUAL`): tablas estaticas copiadas a C una vez. `m301000.c` (LZ4, bit 8192): la traducida conserva marco y llamadas (el relleno puede provocar GC) y `tools/manual.py` le inserta ganchos nativos con lineas `@parche` del propio manual (se quitan y ponen en cada pasada).
- Comprobacion: 14 niveles, 0 diferencias y 0 excepciones (ruido: 15 M de llamadas en jungle; junkyard, mines y weapons no llegan al millon que hace falta para imprimir su recuento). El modo de comprobacion solo compara el primer tramo de cada lectura LZ4; la salida completa se comparo por huellas con y sin el bit 8192 (`-DX64_LZ4_HUELLA`, jungle): 65 lecturas grandes (42 MB) y 1,55 M pequenas, identicas.
- PC (`arnes_n`, jungle, 2 rondas): capas 0,91/0,89 -> 0,83/0,75 s y 0,75/0,78 -> 0,67/0,69 s (**-8 a -16 %**); nivel 4,58 -> 4,34 y 1,45 -> 1,35 s. Es mucho menos de lo que sugeria la cuenta de instrucciones (~55 % en el ruido): **la estimacion de ~20 s menos en la Vita no esta respaldada**; el A9 puede ganar mas que el PC, pero hay que medirlo.
- VPK: `work/vita/carrion_r5.vpk` (r4 + esto), sin instalar. Medir: jungle con `CARRION_SIN_MANUAL=12288` y con 0, mismo VPK; comparar `Layer generated`, `Total elapsed` y el momento en que empiezan los fps.
- **Intento de medir r5 en la .75 (23-12, 12:07-12:20): NO VALE.** La subida del VPK se corto, la instalacion dio error (0x80010002) y el script siguio: las 4 pasadas son del **r3** ya instalado. Ruido, LZ4 y plantas quietas siguen sin medir en la Vita. `vita/probar.sh` ahora reintenta la subida y se para si no instala.
- Lo que si dejan (4 pasadas de r3): la carga se repite muy igual (capas 17,5 y 19,1 s; ultimo fotograma de carga a los 102-104 s) y **los fps de jungle varian solos entre pasadas de 27,5 a 29,4**: una mejora de menos de ~2 fps no se distingue con una sola pasada (tambien cuenta para el 26,9 -> 28,5 de r3).
- La .75 queda libre y con ajustes normales: `entorno.txt` = `CARRION_SINSONIDO=1`, `argumentos.txt` = `-disablemods`.
- **Pendiente: jungle con `CARRION_NUCLEOS=3`** (`work/mide_n3.sh`, r3 instalado, dos pasadas; comparar con capas 17,5/19,1 s y fin de carga a los 102-104 s). El 23-12 a las 12:38 no llego a lanzarse: el agente de la .75 contesta, pero **rechaza la credencial del PC** (`TLSV1_ALERT_UNKNOWN_CA`; el cliente reintenta en silencio y parece colgado). A las 12:20 aun la aceptaba. Es la misma consola (misma direccion fisica), la red va bien y el certificado del PC no ha cambiado; causa sin saber (WSL se reinicio a las 12:32, relacion sin demostrar). Probablemente haya que volver a emparejar, y eso lo hace el usuario. Al volver, comprobar `entorno.txt` y `argumentos.txt` (el cierre del script pudo dejarlos a medias).
- **HECHO 23-12 13:37 (Vita .75, r3, dos pasadas): jungle con `CARRION_NUCLEOS=3` carga en 81 s en vez de 102-104.** Capas 17,5/19,1 -> 8,0/7,8 s; ultimo fotograma de carga a los 80,5 y 81,1 s; fps 28,4-28,8 (dentro de lo normal); 0 excepciones; sin atasco (el atasco era con 4). RAM libre 15 MiB en vez de 17. El valor por defecto sigue siendo 1 (`runtime/os_vita.c`). Falta: otros niveles con 3 y mas repeticiones antes de cambiarlo (el atasco con 4 sigue sin explicar).
- La .75 volvio a aceptar la credencial despues de que el usuario reabriera el agente, sin emparejar.
- **HECHO 23-12 16:18-16:34 (.75, r3, `work/mide_n5.sh`): cinco niveles con `CARRION_NUCLEOS=3`, una pasada cada uno, sin atascos ni excepciones** (7 cargas seguidas bien contando las dos de jungle). RAM libre minima 15 MiB. Criatura quieta, sin jugar.

| Nivel | Capas 1 hilo -> 3 hilos (s) | Fin de carga 1 -> 3 (s) | fps con 3 |
|---|---|---|---|
| overworld | 7,8+7,9 -> 4,0+3,6 | 102-107 (version anterior a r3) -> 96 | 35-36 |
| weapons | 6,5+7,1 -> 3,6+3,5 | 90 -> 87 | 34-36 |
| nuclear | sin dato -> 1,7+1,3 | sin dato -> 75 | 37-38 |
| water | 3,9+3,8 -> 2,2+1,8 | 77 (version anterior a r3) -> 72 | 35-37 |
| jungle | 17,5+19,1 -> 8,0+7,8 | 102-104 -> 81 | 28-29 |

- Fuera de jungle las capas ya pesan poco: manda "cargar el nivel" (20-38 s, un hilo) y ~30 s de arranque. Para bajar mas hay que ir ahi.
- **Desde ahora 3 hilos por defecto** (`runtime/os_vita.c`; `CARRION_NUCLEOS=1` vuelve a lo de antes). VPK `work/vita/carrion_r6.vpk` = r5 + esto; instalado y visto en la .75 el 23-12 (abajo).
- **r6 en la Vita .75 (23-12 16:39-16:52, `work/mide_r6.sh`), instalado; 3 cargas sin atascos ni excepciones, criatura quieta:**

| Pasada | Capas (s) | Fin de carga (s) | fps |
|---|---|---|---|
| jungle | 6,8+6,6 | 77,8 | 29 |
| jungle, `CARRION_SIN_MANUAL=12288` (sin ruido/LZ4 nativos) | 8,1+7,9 | 84,3 (con el r3 y 3 hilos, 80,5-81,1) | 29 |
| overworld | 3,5+3,0 | 95,0 (r3 y 3 hilos: 96,4) | 35-36 |

- Ruido nativo: ~2,6 s menos de capas en jungle. En la carga total, ~3 s (una pasada; la carga varia sola 2-3 s). La estimacion de ~20 s era falsa: el ahorro grande son los 3 hilos (~22 s). Jungle en total: 102-104 -> 78 s.
- Sin probar: jugar, pasar de un nivel a otro y los otros niveles con el r6.

### En que se van el arranque y la preparacion del nivel (23-12, solo PC; nada de esto probado aun en la Vita)

- **El arnes reproduce la memoria de la Vita** con `CARRION_BLOQUE=220 CARRION_RAM=220 CARRION_NUCLEOS=3 CARRION_GCSEG=8`: jungle 148 MiB reservados (max 149), overworld 216 (max 216), igual que en los registros de la consola. Sirve para decidir ajustes del GC sin consola. Guion: `work/gc_carga.ps1` (variante `nombre:segmento:GCgen0size:CARRION_GC_CARGA`); resumen: `tools/gc_resumen.py`; arbol de llamadas con el GC dentro de cada rama: `tools/perfil_arbol.py`.
- **Bancos de sonido:** de los 100 MiB que se leen al cargar jungle, 94 son `MasterBank.bank` (51 MiB) y `Sounds.bank` (45 MiB), de una sola lectura cada uno. Con `CARRION_SINSONIDO=1` no se usan. En la Vita esos dos fotogramas son de 4,1 y 4,0 s (r6). `CARRION_LECTURAS=1` (nuevo, `runtime/win32mini.c`, apagado) escribe lecturas, KiB y ms por archivo; vale tambien en la Vita.
- **Recolector de .NET** (instrucciones del hilo principal durante la carga): jungle 32 recolecciones, 2.273 M (54 %); overworld 43, 4.177 M (64 %). El nivel crea ~235.000 objetos (`414330`) y otros tantos en `3D75E0` que sobreviven todos y se copian varias veces.
  - Segmentos de 16 MiB en vez de 8 (`CARRION_GCSEG=16`, ya existe en la Vita): jungle 26 recolecciones, 1.849 M (-19 %), max 160 MiB; overworld 35, 2.671 M (-36 %), max 217 de 220 MiB. **DESCARTADO:** al comprobarlo, overworld se cierra por memoria con 16 (3 de 3; con 8 aguanta 2 de 2). La pasada de 217 MiB cupo por poco. Se queda en 8.
  - `GCgen0size` de 2 y 4 MiB (`CARRION_GEN0MIN`, solo PC): no cambia nada; lo que dispara la recoleccion es llenar el segmento.
  - No hacer las `Collect` que pide el juego (`CARRION_GC_CARGA`, 0 por defecto): -8 % la segunda, -14 % las tres en jungle, -9 % en overworld. Poco; no se recomienda (la basura se recogeria jugando).
- **FMOD al iniciar** (2,8 s en la Vita): 388 M de instrucciones en enlazar 487 funciones (`E4F50`), ~800.000 cada una. **Mirado el 25-12** (perfil del PC, `work/arnes_perfil10`): el juego crea cada delegado por nombre (`CreateDelegate` `3A7A70` ~103 M; `GetMethodImpl` `2A0250` ~237 M). Cada nombre es un fallo de la caché de reflexión de .NET, que recorre todos los métodos de la clase y descodifica cada registro de metadatos (`1EC830` ~191 M, de ellos `3D2E10` ~58 M): coste cuadrático. Reescribir esas dos funciones en C daría, **estimado**, menos de 1 s de un arranque de ~78 s: no se hace por ahora.
- Lo demas del nivel en jungle: leer el JSON (`41F190`) 374 M; colocar objetos (`41F950`) 285 M, sobre todo `3FDE80`.
- Las instrucciones no dan segundos: cada parte va a un ritmo distinto en la Vita. Los ahorros en segundos hay que medirlos alli.

### r7 (23-12): sin leer los bancos cuando no hay sonido. Comprobado en el PC, SIN INSTALAR ni medir en la Vita

- `work/vita/carrion_r7.vpk` = r6 + `runtime/win32mini.c`: con `CARRION_SINSONIDO`, los `.bank` se declaran de 4 KiB (`LoadBankMemory` esta sin hacer en el FMOD mudo y no mira los datos). Con sonido no cambia nada. `CARRION_BANCOS=1` los vuelve a leer enteros. Ahorro esperado: hasta ~8 s de arranque.
- PC (`work/comprueba_r7.ps1`: mudo como la Vita, bloque de 220 MiB, 3 hilos, 58 s con paseo automatico, `arnes_cm/arnes_r7.exe`): 13 de 14 niveles cargan y siguen a 30 fps, 0 excepciones de .NET, 0 distintas, 0 NO CABE; se leen 6-9 MiB en vez de ~100. Falla bunker (abajo). No probado: pasar de un nivel a otro, guardar.
- Memoria maxima reservada (de 220 MiB): overworld 216, weapons 192, nuclear 176, bureau 165, water 153, jungle 149, lab 121, junkyard 116, mines 108, sequence2 104, sequence1 92, sequence0 72, ending 72.

### bunker no cabe en la memoria de la Vita [RAM-bound] (resuelto en el PC con m43A290, ver abajo; en el r8, SIN PROBAR en la Vita)

- Con el bloque de 220 MiB bunker se cierra al cargar (`OutOfMemoryException`, `NO CABE`). **No es del r7:** leyendo los bancos como el r6 falla igual (2 de 2). Con un bloque de 400 MiB carga y llega a 285 reservados (270 entregados): faltan ~65 MiB. Nunca se ha probado en la consola.
- Las comprobaciones anteriores "en los 14 niveles" no lo vieron: el arnes usaba 1024 MiB. Desde ahora, comprobar siempre con `CARRION_BLOQUE=220 CARRION_RAM=220`.
- overworld queda a 4 MiB del limite: jugar mucho rato o encadenar niveles podria cerrarlo tambien.
- Primera pista: los ~235.000 objetos `414330` que se crean por nivel en jungle, y otros tantos de `3D75E0`; en niveles grandes seran mas. Falta contar bytes por clase en bunker.

### Censo de memoria y casillas de colision (23-12, PC; va en el r8)

- **Causa:** el juego crea un `CollisionBucket` por casilla (`43A290`; bunker 78.848) y cada uno reserva de entrada 4 `List<T>` con sitio para 64, 4, 4 y 4 elementos, casi todas vacias: ~78 MiB de huecos en bunker.
- **Arreglo:** `tools/manual/m43A290.c` las crea con capacidad 0 (la matriz vacia compartida de .NET) y crecen solas. Mismo contenido y mismo orden; no se recorta nada en pantalla. `CARRION_SIN_MANUAL=16384` vuelve a lo original.
- Memoria maxima reservada con el bloque de 220 MiB (antes -> ahora): **bunker 285 -> 204**, overworld 216 -> 176, weapons 192 -> 164, nuclear 176 -> 144, bureau 165 -> 140, water 153 -> 128, jungle 149 -> 117-124, junkyard 116 -> 100, lab 121 -> 104, mines 108 -> 100, sequence0-2 72/92/104 -> 64/84/88, ending 72 -> 64.
- 14 niveles con segmentos de 8 MiB (`work/comprueba_r7.ps1 -Exe arnes_r8.exe`): cargan todos, 0 `NO CABE`, 0 distintas. bunker y overworld 105 s sin crecer (204 y 176).
- Recolector durante la carga (instrucciones): jungle 2.273 -> 1.614 M (-29 %), overworld 4.177 -> 2.673 M (-36 %). Segundos en la Vita: sin medir.
- **Con sonido** el bloque es menor (FMOD pide ~56 MiB): bunker no cabria. Falta recortar mas para entonces.
- Lo que queda en bunker (170 MiB de objetos): 39 MiB en ~990 `Byte[]` (sin averiguar de quien), 37 `LayerTileData` (603.868 de 64 B), 29 `PathfinderNode` (630.784 de 48 B), 8 en una sola matriz creada por `3499F0`, 7 `Color[]`.
- Herramientas: `CARRION_CENSO=1` (censo por clase tras cada `Collect` pedido, `w32_censo` en `runtime/win32mini.c`) y `tools/censo_ver.py <prefijo> <niveles>`.
- weapons en una pasada larga volvio al menu: la criatura murio en el paseo y no hay `checkpoint_0` porque `-level` empieza sin partida guardada (`gamelog.txt`: "Save file not found"). Pasa tambien con las listas originales (`CARRION_SIN_MANUAL=16384`: 1 de 2; con las nuevas 2 de 2), asi que no lo causa m43A290.
- **r8 compilado (23-12), SIN INSTALAR:** `work/vita/carrion_r8.vpk` = r7 + `m43A290` (objetos de `work/full_hojas10`, sobre los que no se ha hecho la prueba de los 14 niveles: esa fue con `work/full` en el PC). Lleva tambien `CARRION_CENSO` y `CARRION_GC_CARGA`, apagados.
- **Siguiente:** instalar el r8 en la consola, medir el arranque y probar bunker.
