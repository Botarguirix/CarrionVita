# Carrion → PS Vita · Informe de viabilidad

Fecha: 13-12-2026. Base: [_VitaComun](../../_VitaComun/conocimiento/00_INDICE.md) (en especial 01, 13 y 16) y análisis de la copia de Steam del usuario.
Leyenda: ✅ comprobado · 🖥️ visto en PC · ⚠️ estimación sin medir. **Nada probado aún en la Vita.**

## 1. La copia del juego
| | |
|---|---|
| Juego | **Carrion** (Steam, App ID **953490**), build **9877347**, versión interna `1.0.5-RELEASE-643-g5c2bf631` |
| Ruta | `C:\Program Files (x86)\Steam\steamapps\common\Carrion` (180 MB; Content 130,5 MB, DLC 4,3 MB) |
| `Carrion.exe` | 30 731 264 bytes · SHA-256 `f905dce8c33a9bd9fa7dc944301c2c2f2ad04cdea25d263e4aebc9c34cbb4088` |
| Legalidad | ✅ Instalación de Steam con su `appmanifest`; sin emuladores de Steam, cracks ni archivos raros |

## 2. Cómo está hecho (lo que decide todo)
| Pieza | Qué es | Consecuencia para la Vita |
|---|---|---|
| Motor | **MonoGame DesktopGL** (build propia "PhobiaBuild") sobre .NET Core 3.1 | OpenGL + SDL2 → encaja con **vitaGL** |
| Código | Compilado con **CoreRT / ILCompiler** (antecesor de NativeAOT): `.managed` = **13,7 MiB de código x64 nativo** | **No hay C#/IL**: dnSpy/ILSpy no sirven |
| Nombres | Sin metadatos de .NET (`BSJB` = 0) y sin nombres de clases `Carrion.*` | Como un YYC sin nombres: hay que traducir el binario entero (ruta Rivals) |
| CPU de origen | **x86-64 (64 bits)** | Rivals era x86 de 32 bits. Aquí cada puntero y cada `long` es de 64 bits → en ARMv7 cuesta 2 instrucciones o más |
| Runtime | El recolector de basura (GC), hilos y excepciones de .NET van **dentro** del .exe | Se traducen con el juego; necesitan una capa Win32 mínima (memoria virtual, hilos, eventos, suspensión de hilos para el GC) |
| Audio | **FMOD Studio** (168 funciones usadas), `MasterBank` 52,6 MB + `Sounds` 46,2 MB | FMOD no existe para homebrew de Vita → **reproductor de bancos propio** (eventos, parámetros, bucles) |
| Scripts | **Lua 5.4** (`lua54.dll`) + `.cgs` de texto (68 KB) | Lua se compila tal cual para la Vita ✅ fácil |
| Shaders | 35 efectos `.xnb` de MonoGame (luces, sombras, bloom, LUT, CRT, pseudo-3D...) | Pasar a Cg/GXP en el convertidor; hay que vigilar pases a pantalla completa (vacían teselas) |
| Datos | 123 `.xnb` (comprimidos LZ4), 116 `.json` (niveles: 29 MB), texturas solo 3,1 MB | **VRAM no es problema** (muy por debajo de 112 MiB) ✅ |
| Otros | `cimgui` (herramientas de depuración), `steam_api64`, `UGCToolkit` (editor de mods) | Se sustituyen por stubs o se quedan fuera |

## 3. Datos de la Vita que importan aquí (de `_VitaComun/HARDWARE_VITA.md`, medidos en consola)
- CPU Cortex-A9 de **32 bits** con NEON, 4 núcleos (el 4.º con CapUnlocker). GPU PowerVR SGX543MP4+ (TBDR, sceGxm).
- RAM: hasta 381 MiB con DMR; VRAM ~112 MiB. vitaGL toma ~117 MB de RAM + ~81 MB de VRAM con la configuración de NEO.
- `vglSwapBuffers` no bloquea: el tope de fps se fija con `sceDisplayGetVcount()`.
- Leer de `ux0:` con `fread` va a ~3 MB/s: usar `sceIoRead` en bloques grandes.
- Precedente más cercano, **Rivals of Aether** (exe traducido entero, x86-32): 81 MiB x86 → 62,9 MiB ARM; arranque ~2 min; 13–36 fps en combate a 444 MHz, CPU como cuello de botella.

## 4. Rutas posibles
| Ruta | Fidelidad 1:1 | Trabajo | Riesgo |
|---|---|---|---|
| **A. Traducir `Carrion.exe` (x64) a C para ARM** + capa nativa (Win32 mínima, SDL2/OpenGL→vitaGL, FMOD→reproductor propio, Lua nativo) | **Máxima**: es el código real del juego | Muy alto (más que Rivals por los 64 bits y el runtime de .NET) | **Muy alto** |
| B. Reescribir el juego en C++ leyendo los datos (niveles JSON, scripts, xnb) y copiando el comportamiento | Baja: sin nombres, la física del monstruo y la IA se aproximarían | Altísimo | Alto, y no sería 1:1 |
| C. Encontrar una build con IL (C#) | Máxima y mucho más barata | Bajo si existe | ⚠️ No consta que exista para PC; comprobar otros depots de Steam requiere tu permiso para descargar |

**Recomendación: Ruta A**, porque es la única que cumple la conversión 1:1 que pides. El código a traducir (13,7 MiB) es **6 veces menor** que el de Rivals, lo que compensa en parte el coste de los 64 bits.

### Truco clave que hace viable la ruta A
El .exe trae tabla de reubicaciones (`.reloc`), así que se puede cargar **por debajo de 4 GB**. Si todas las direcciones del juego caben en 32 bits, un puntero x64 vale lo mismo que un puntero de la Vita: las llamadas a SDL, OpenGL, Lua y al audio pasan los punteros sin convertir, y el traductor puede simplificar a 32 bits las operaciones que sólo manejan direcciones. ⚠️ Hay que demostrarlo con un prototipo.

## 5. Lo que será justo (aviso de intensidad, una sola vez)
- **CPU — el gran riesgo.** Carrion simula un monstruo de cuerpo blando con muchos segmentos, física, IA y luces dinámicas. Switch lo mueve con 4 núcleos A57 a 1 GHz; un A9 a 500 MHz rinde ⚠️ ~4–5 veces menos por núcleo, y el código traducido de 64 bits añade coste. El GC de .NET puede dar tirones (como en NEO Scavenger).
- **RAM — segundo riesgo.** Los objetos de .NET en 64 bits ocupan más (punteros de 8 bytes, se conservan así). ⚠️ Sin medir: primero hay que medir cuánta memoria usa Carrion en el PC.
- **GPU — moderado.** Luces, sombras, bloom y LUT son varios pases a pantalla completa. A 960×544 caben si se juntan o se bajan de resolución (recortes ya aceptados en otros proyectos, siempre preguntando).
- **VRAM y almacenamiento — sin problema.**
- **Audio — trabajo, no límite.** Reproductor propio de FMOD; efectos convertidos en el PC (ADPCM) y música en AAC decodificada por hardware para quedar por debajo de 1 ms por frame.

**Expectativa honesta:** 60 fps estables no son realistas en zonas pesadas ⚠️. **30 fps bloqueados con la lógica a su ritmo** es la meta razonable a 500/222 MHz. No se puede prometer hasta medir.

## 6. Plan propuesto
**Fase 0 · medir antes de comprometerse (1–2 sesiones, todo en el PC):**
1. Medir en el PC la RAM y el tiempo de CPU por frame de Carrion original.
2. Prototipo del traductor x64 → C con unas funciones del juego: tamaño ARM resultante y coste por instrucción.
3. Leer los bancos de FMOD (lista de eventos y qué funciones de FMOD se usan de verdad).
4. Convertir 2–3 shaders a Cg y comprobar que compilan.
→ Con esas cifras, decidir seguir o no.

**Fase 1+** (si la fase 0 sale bien): traductor completo → capa Win32/.NET → arranque en PC (arnés) → Vita con vitaGL → audio → pruebas de toda la campaña → convertidor en PC (el VPK lleva código traducido: **solo uso personal, no se puede compartir**, ver `_VitaComun/conocimiento/16`).

## 7. Decisiones técnicas ya fijadas
- **Render: vitaGL.** El juego usa OpenGL (MonoGame DesktopGL); vkvita no aplica (no es Vulkan) y sceGxm nativo obligaría a reescribir todo el dibujo de MonoGame sin ganancia medida. Requiere `libshacccg.suprx` en `ur0:data/`.
- **Relojes**: el juego pide 444 MHz CPU / 222 GPU al arrancar (decisión del usuario, 16-12); con PSVshell se puede llegar a 500. Más calor y posible desgaste.
- **Núcleos:** juego + envío de dibujo en otro núcleo (mejora de Rivals) + audio + cargador; el 4.º con CapUnlocker.
- **Filtro "Togsvik":** no encuentro qué es. No se implementa hasta confirmarlo contigo.

## 8. Verificado / no verificado
| Elemento | Estado |
|---|---|
| Copia legal y build identificada | ✅ |
| Motor, compilador y formato de datos | ✅ (análisis del binario en PC) |
| VitaSDK + vitaGL instalados en este PC | ✅ (`C:\vitasdk`) |
| Traducción x64 → C (muestra del 10 %), compila para la Vita | 🖥️ 14-12, ver [FASE0.md](FASE0.md) |
| CPU de la partida en el PC, rendimiento y memoria en la Vita, audio | ⬜ |

Objetivo elegido por el usuario (14-12-2026): **60 fps**.
