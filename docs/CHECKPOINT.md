# Punto de control — 15-12-2026, hito 2 (primera imagen en la Vita)

Para retomar el trabajo en otra sesión. Leer también [ROADMAP.md](ROADMAP.md), [FASE4.md](FASE4.md) y `_VitaComun`.

## Empezar por aquí (la sesión que continúa, desde otra cuenta)

1. Trabajar en esta misma carpeta, `D:\Proyectos\CarrionVita`: los cambios del hito 2 **no están en GitHub**, solo en este disco. No descartarlos ni hacer `git checkout`/`stash`/`clean`.
2. El usuario **ya compró Carrion en GOG** (15-12-2026, vista la confirmación de compra), pero **todavía no está instalado**: lo instalará al llegar a casa. No pedirle que compre nada.
3. Mientras no esté instalado, avanzar con el **bloqueo B** (compilador de shaders): no necesita el juego de GOG.
4. Cuando avise de que está instalado, pedirle la ruta de la carpeta y seguir los pasos del **bloqueo A**.

## Dónde está

| Hito | Estado |
|---|---|
| 1. El juego arranca en la Vita hasta `SDL_Init` | ✅ subido a GitHub (`fe8682c`, fase 4f) |
| 2. Primera imagen | ⏸️ a medias, **sin imagen todavía**. Código escrito, sin commit. Dos bloqueos (abajo) |

Último commit: `fe8682c` (igual que GitHub). Cambios **sin commit**: `pc/arnes.c`, `vita/construir.ps1`, `vita/main.c`, `vita/probar.sh`, y nuevos `vita/nativas.c`, `vita/shader.c`, este archivo. El usuario aún no ha aprobado subirlos.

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
- Los relojes los sube él (PSVshell), con aviso de calor y desgaste. Decir "funciona" solo de lo visto en la Vita.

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

En `work/livearea/` (fuera de git): `icono.png` (128×128, icon0), `portada_press_start.png`, `fondo_criatura.png` y `fondo_laboratorio.png` (960×544: pic0 / bg / startup). Usarlas al montar `sce_sys/` del VPK final.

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
