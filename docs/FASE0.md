# Fase 0 · Mediciones antes de comprometerse (objetivo: 60 fps)

Fecha: 14-12-2026. Todo medido en el PC (i7-4770, Windows 10). **Nada probado aún en la Vita.**
Leyenda: ✅ medido · ⚠️ estimación · ⬜ pendiente.

## Resumen
| Pregunta | Respuesta |
|---|---|
| ¿Se puede traducir el código x64? | ✅ Sí. Muestra del 10 %: **361 925 instrucciones, 13 sin traducir (0,004 %)**, compila entera para la Vita sin errores |
| ¿Cuánto ocupa en ARM? | ✅ ×4,3 en bytes (muestra: 1,32 MB x64 → 5,6–6,0 MB ARM) → **~60 MiB para todo el juego** ⚠️ |
| ¿Cuántas instrucciones ARM por instrucción x64? | ✅ **4,7–5,9** (media ~5,2) con el prototipo; ⚠️ ~2,5–3 tras las optimizaciones previstas |
| ¿Shaders? | ✅ GLSL simple de MojoShader (36 de píxel, 15 de vértice, máx. 9 lecturas de textura). vitaGL trae traductor GLSL → Cg: compilarían sin conversión ⬜ (comprobar en la Vita) |
| ¿Audio? | ✅ FMOD Studio: 2133 sonidos Vorbis (96 MB), eventos con efectos, snapshots, multi-instrumentos y moduladores |
| ¿CPU por frame en el PC durante la partida? | ⬜ **Falta: necesito que juegues** (ver abajo). En el título la lógica gasta ~0,16 ms por frame ✅ |
| ¿RAM? | ✅ PC, título: 262 MB privados (64 bits, incluye driver). ⬜ Partida |

## 1. El código (prototipo del traductor `tools/x64c.py`)
- `.pdata` da los límites exactos de **85 279 funciones** del juego (13,8 MB) y 1528 del runtime de .NET (0,35 MB).
- Solo **122 instrucciones distintas** en el código del juego. **No hay x87**; el SSE es casi todo escalar (`movss`, `mulss`...), que pasa directo a la FPU VFP de la Vita.
- Un 42 % de las instrucciones escriben registros de 64 bits, pero la mayoría son **punteros** (cargas y `lea`: 789 000) y solo un 4 % es aritmética de 64 bits de verdad. Por eso compensa tratar los punteros como de 32 bits.
- CoreRT generó código **poco optimizado** (guarda en la pila y vuelve a leer al momento): gcc lo limpia al compilar el C.
- Lo que falta: 13 instrucciones SSE vectoriales de búsqueda en cadenas (`pcmpeqb`, `pmovmskb`...). Son fáciles de añadir.

### Lo que infla el código y cómo bajarlo
| Causa | Peso medido | Arreglo previsto |
|---|---|---|
| Guardar/leer los registros conservados en cada llamada (para el GC de .NET, que mueve objetos) | ~30 % del tamaño ✅ | Guardar solo los registros vivos en cada llamada |
| Pasar 4 argumentos de 64 bits (r8/r9 van por la pila de ARM) | ⚠️ alto en funciones cortas | Pasar r8/r9 por globales, o detectar funciones de pocos argumentos |
| Aritmética de 64 bits en valores que son punteros | ⚠️ | Inferir qué registros son punteros (32 bits) |
| `rsp` de 64 bits | pequeño ✅ (ya es de 32 bits) | Hecho |

## 2. Estimación de velocidad ⚠️ (se confirmará con la partida y en la Vita)
- Cortex-A9 a 500 MHz ejecuta del orden de **350 M instrucciones ARM/s por núcleo** → **~67 M instrucciones x64 traducidas/s** con el prototipo; **~120–140 M/s** optimizado.
- Un núcleo del i7-4770 ejecuta este tipo de código a ~5–6 G instrucciones/s → **la Vita sería ~85 veces más lenta por núcleo (prototipo) y ~40–45 veces (optimizado)**.
- **Regla práctica para 60 fps:** el hilo de lógica de Carrion debe gastar en el PC **≤ 0,2 ms por frame** (prototipo) o **≤ 0,4 ms** (optimizado). Para 30 fps, el doble.
- Título: ~0,16 ms → cabe a 60 fps. **La partida es la incógnita clave.**
- El render: en el PC el hilo de dibujo gasta ~0,9 ms por frame dentro del driver de NVIDIA. En la Vita ese trabajo lo hace vitaGL, con otro coste, y puede ir en otro núcleo.

## 3. Audio
- Dos bancos de FMOD Studio: `MasterBank` (34 sonidos, 52 MB: casi seguro la música) y `Sounds` (2099 sonidos, 44 MB). Todo en Vorbis.
- El juego declara la API completa de FMOD (491 funciones); cuántas usa de verdad se verá al traducir sus llamadas.
- Dos caminos:
  - **A. Traducir también `fmodstudio64.dll` + `fmod64.dll`** (3,2 MB x64) con el mismo traductor. Es 1:1 exacto, pero el mezclador traducido podría pasar de 1 ms por frame.
  - **B. Reproductor propio de bancos.** Música convertida a AAC (decodificador por hardware) y efectos en ADPCM. Cumple el presupuesto, pero hay que imitar los eventos.
  - Decisión tras medir el coste del camino A.

## 4. Shaders (GPU)
- 35 efectos, en GLSL 1.10 generado por MojoShader. El más caro es el bloom (9 lecturas de textura a pantalla completa); el resto, de 1 a 6.
- vitaGL (instalado) incluye traductor GLSL → Cg y opción de precisión baja (`half`). ⬜ Falta probar la compilación en la Vita (necesita `libshacccg.suprx`).
- Precisión prevista: `mediump`/`half` en color y postproceso; `highp` en coordenadas de textura del mapa (niveles grandes).

## 4b. Medida en partida en el PC ✅ (14-12, sin jugador humano)
Carrion acepta `-disablemods -level <nivel>` al arrancar desde Steam: carga el nivel directamente. Se midió con el monstruo
quieto en el punto de guardado de cada nivel (IA, luces, física y audio activos; sin combate). Ventana 1280×720, 60 fps con vsync.
`tools/probar_nivel.ps1` lo automatiza (restaura siempre `autoexec.cgs` y no crea partidas); `tools/captura.c` captura solo la ventana del juego.

| Nivel | Hilo principal: código del juego | Driver GL | Hilo de física | FMOD | RAM privada (PC, 64 bits) |
|---|---|---|---|---|---|
| nuclear | 6,9 % → **1,15 ms/frame** | 0,55 ms | 0,27 ms | 0,68 ms | 552 MB |
| overworld | 6,0 % → **1,0 ms/frame** | 0,73 ms | 0,20 ms | 0,50 ms | 613 MB |

- El trabajo del hilo principal está repartido en **289 funciones** (las 20 primeras suman el 46 %): no hay un atajo único.
- La física va en **su propio hilo** (24 funciones, 6 hacen el 80 %): en la Vita puede ir en otro núcleo.
- Resolución interna del juego: **640×360** (log del juego) → en la Vita, escala 1,5 a 960×544.
- ⚠️ Con combate y el monstruo grande en movimiento el coste será mayor: falta medirlo (sin entrada de mando no se puede mover al monstruo).

## 4c. Banco de pruebas del traductor (`banco/`) 🖥️
Tres núcleos parecidos al trabajo del juego (muelles en float, objetos con punteros y llamadas indirectas, hash de 64 bits),
compilados para x64, **traducidos con `x64c.py`** y comparados con la versión nativa.
- **Fidelidad ✅:** el código traducido da **el mismo resultado bit a bit** que el `.exe` x64 original en los tres núcleos.
- PC (traducido recompilado para x64): ×1,16 (muelles), ×2,82 (llamadas indirectas: la búsqueda en la tabla de despacho), ×0,88 (hash).
- VPK `work/build_banco/carrionbench.vpk` (Title ID `CRRB00001`, sin nada del juego), guion `tools/banco_vita.sh`.

### ✅ En la Vita (14-12, .62 PCH-1101, CPU **333 MHz**, mejor de 3 pasadas)
| Núcleo | PC x64 nativo | Vita nativo ARM | Vita traducido | Traducido / nativo (Vita) | Vita traducido / PC, escalado a 500 MHz |
|---|---|---|---|---|---|
| Muelles (float) | 7,7 ms | 334,9 ms | 535,0 ms | ×1,60 | **~46×** |
| Objetos (punteros, llamadas indirectas) | 2,3 ms | 172,3 ms | 461,4 ms | ×2,68 | **~133×** |
| Hash (enteros 64 bits) | 4,1 ms | 299,9 ms | 298,4 ms | ×0,99 | **~48×** |
- **Fidelidad en la consola ✅:** traducido = nativo en los tres. Respecto al x64 original solo cambia el **signo de los NaN** (la simulación de muelles termina en NaN: x86 da `-nan`, ARM `+nan`; ya visto en Momodora).
- **Lo que más sorprende:** incluso **nativo**, la Vita es ~30–50 veces más lenta que este PC (escalado a 500 MHz) en código de este tipo, no 12–15 como supuse.
- Lo más caro de traducir son las **llamadas indirectas** (búsqueda en la tabla de despacho): arreglable con una tabla directa.
- ⚠️ Medido a 333 MHz (el banco no sube relojes) y escalado linealmente a 500: optimista en lo que depende de memoria.

## 4d. Estimación de fps con lo medido ⚠️
Con los factores **medidos en la Vita** (banco, escalado a 500 MHz) y la lógica de Carrion en el PC (1,0–1,15 ms/frame con el monstruo quieto):
| Camino | Factor frente al PC | Hilo principal en la Vita | fps |
|---|---|---|---|
| Traducido (prototipo actual) | ~46–133× | ~50–150 ms | **~7–20** |
| Traducido optimizado (despacho directo, menos copias de registros) | ~45–70× ⚠️ | ~50–80 ms | ~12–20 |
| Nativo ARM (si existiera el código fuente) | ~30–50× | ~35–55 ms | ~18–28 |
**Conclusión:** **60 fps no es alcanzable** en la Vita para Carrion por ningún camino, ni siquiera nativo y con el monstruo quieto.
**30 fps tampoco se alcanza** con la lógica tal cual: habría que recortar trabajo de la lógica (no solo efectos) o quitar el dibujo del hilo principal.
Esto es un límite de **CPU** [CPU-bound: hilo principal; la lógica de .NET traducida no se reparte entre núcleos], no de compatibilidad.

## 5. Pendiente para cerrar la fase 0
1. ✅ Partida medida en el PC (monstruo quieto), ver 4b.
2. ✅ Banco en la Vita (.62, 14-12), ver 4c.
3. ⬜ Medir con combate: necesita entrada de mando (control del escritorio desde la app de escritorio, o un script del juego).
4. Decidir con el usuario: 60 fps no parece alcanzable con traducción; opciones en 4d.

## Herramientas creadas (en `tools/`, sin nada del juego)
| Archivo | Qué hace |
|---|---|
| `dis_all.sh` | Desensambla `Carrion.exe` en WSL (4 s, 4,57 M líneas) |
| `stats.py` | Funciones de `.pdata` y mezcla de instrucciones |
| `x64c.py` + `x64rt.h` | Prototipo del traductor x64 → C |
| `xnb.py` | Descomprime `.xnb` (LZ4) y extrae el GLSL de los efectos |
| `medir_pc.ps1`, `muestreo.c` | CPU por hilo y muestreo de dónde trabaja cada hilo de Carrion en el PC |
