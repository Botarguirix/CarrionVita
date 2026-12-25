# Carrion PSVITA

**ULTRA IA VIBECODED!** · 100 % hecho con IA / 100 % AI-made

[Español](#español) · [English](#english)

---

## Español

Port no oficial de **Carrion** para PlayStation Vita. Un programa de tu PC traduce el juego de **tu propia copia de GOG** y genera una VPK para tu consola. No es un emulador.

**Versión 0.1.0-alpha** · Title ID `CRRN00001` · Estado: jugable con fallos conocidos y **sin sonido**. Ver [ROADMAP](docs/ROADMAP.md).

### 🤖 Proyecto 100 % "vibecoded"

**Todo el código, las herramientas y la documentación los escribió una IA.** El usuario dirigió el proyecto y probó el juego en una PS Vita real. Puede haber errores que nadie ha revisado línea a línea: cuéntalos en *Issues*.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.5** (Anthropic) | Modelo principal: traductor, código, depuración en la Vita y documentación |
| **Claude Opus 5.6** y **Claude Sonnet 5.6** (Anthropic) | Optimización, memoria, carga y documentación |
| **Claude Sonnet 5.5** y **Claude Haiku 5.5** (Anthropic) | Tareas concretas |

Herramienta: **Claude Code**.

### ⚠️ Aviso legal

- **Este proyecto NO apoya ni facilita la piratería.** Necesitas tu propia copia legal de Carrion comprada en **GOG**, que se vende sin DRM.
- Aquí **no hay nada del juego**: ni ejecutable, ni gráficos, ni sonido, ni una VPK hecha.
- **La VPK que generas lleva código de tu copia, traducido. Es solo para ti: no la compartas**, ni tampoco los `.tar`.
- Carrion es de sus autores, Phobia Game Studio, y de su editora, Devolver Digital. Es un proyecto de fans, sin ánimo de lucro y sin relación con ellos, con GOG ni con Sony.

### Versión necesaria

| | |
|---|---|
| Juego | **Carrion 1.0.5 para Windows, copia de GOG** (producto 1785384169) |
| `Carrion.exe` | 30 731 264 bytes · SHA-256 `f905dce8c33a9bd9fa7dc944301c2c2f2ad04cdea25d263e4aebc9c34cbb4088` |

**La copia de Steam no sirve**: necesita el cliente de Steam para arrancar y este proyecto no se salta esa comprobación. El generador revisa la copia y se detiene si no es la admitida.

### Requisitos

**En el PC (Windows de 64 bits):**
- [Python](https://www.python.org) 3.10 o posterior.
- [VitaSDK](https://vitasdk.org) en `C:\vitasdk` (o la variable `VITASDK`), con las librerías de `vdpm` (`install-all.sh`): vitaGL, vitashark, SceShaccCgExt, mathneon y taihen.
- [MSYS2](https://www.msys2.org) con binutils: en su consola UCRT64, `pacman -S mingw-w64-ucrt-x86_64-binutils`.
- 3 GB libres. La generación tarda alrededor de una hora: 51 minutos en nuestro PC, con 6 núcleos en uso.

**En la Vita:**
- HENkaku / h-encore / Enso y VitaShell.
- `ur0:data/libshacccg.suprx`, extraído en la propia consola con ShaRKBR33D.
- Unos 350 MB libres en `ux0:`.
- Recomendado: **CapUnlocker**, que da un cuarto núcleo.
- El juego pide 444 MHz de CPU y 222 de GPU; nunca baja lo que ya tengas puesto.

### Generar e instalar

1. Descarga `CarrionVita-v0.1.0-alpha.zip` de [Releases](../../releases) y descomprímelo en una carpeta de ruta corta.
2. Abre **`CONVERTIR.bat`**. Busca tu copia de GOG; si no la encuentra, pide la carpeta. No descarga ni instala nada y no modifica el juego. Si lo cortas, ábrelo otra vez y sigue donde iba.
3. En `work\para_la_vita\` quedan `carrion.vpk` y la carpeta `carrion`. Instala la VPK con VitaShell.
4. Copia la carpeta `carrion` a `ux0:data/`, de forma que quede `ux0:data/carrion/datos.tar`.
5. Abre el juego. La primera vez desempaqueta los datos.

Si algo falla, el registro está en `work\convertir\convertir.log`; en la Vita, en `ux0:data/carrion/registro.txt`. Las partidas están en `ux0:data/carrion/usuario/Phobia/Carrion/saves/`: **no borres esa carpeta al actualizar**.

### Controles

| Vita | Mando equivalente | Acción |
|---|---|---|
| Stick izquierdo | Stick izquierdo | Moverse |
| Stick derecho | Stick derecho | Apuntar |
| R | RT | Agarrar / atacar |
| L | LT | Rugir |
| □ | RB | Habilidad ofensiva |
| ○ | LB / B | Habilidad defensiva / atrás en menús |
| ✕ | A | Aceptar / interactuar |
| △ | Y | Botón Y |
| START / SELECT | Start / Back | Pausa / Back |

### Estado y problemas conocidos

- Velocidad medida: menú a 60 fps y zonas de juego entre 20 y 30 (unos 25 en la selva). **Por debajo de 30 el juego va a cámara lenta.**
- **Sin sonido.**
- Esperas largas al cargar zonas: en una partida, varias de 6 a 9 segundos y una de 23.
- **No entres en «Mod Loader»**: los mods no están soportados y puede cerrar el juego.
- Guardar, cerrar y continuar la partida se ha visto funcionar en la consola. **Nadie ha completado todavía el juego entero.**

### Créditos

Phobia Game Studio y Devolver Digital (el juego), VitaSDK, vitaGL y vitaShaRK (Rinnegatamante), taiHEN, CapUnlocker (GrapheneCt), MojoShader y MonoGame. Ghidra se usó solo en local, para analizar.

### Documentación

[Roadmap y medidas](docs/ROADMAP.md) · [Viabilidad](docs/VIABILIDAD.md) · [Punto de control](docs/CHECKPOINT.md) · [Notas del release](docs/PUBLICAR.md)

---

## English

Unofficial PlayStation Vita port of **Carrion**. A PC program translates the game from **your own GOG copy** and builds a VPK for your console. It is not an emulator. All the code was written by AI (mainly **Claude Opus 5.5**, plus **Opus 5.6**, **Sonnet 5.6**, **Sonnet 5.5** and **Haiku 5.5**, using Claude Code).

**Version 0.1.0-alpha**: playable, with known issues and **no sound**.

**Legal.** This project does not support piracy. It contains nothing from the game. You need a legal **GOG** copy of Carrion 1.0.5 for Windows (DRM-free). The Steam copy is rejected: it needs the Steam client and this project does not bypass that check. **The VPK you build contains translated code from your copy: it is for personal use only, do not share it.** Fan project, not affiliated with Phobia Game Studio, Devolver Digital, GOG or Sony.

**You need**
- PC: 64-bit Windows, Python 3.10+, VitaSDK with the `vdpm` libraries, MSYS2 with `mingw-w64-ucrt-x86_64-binutils`, 3 GB free.
- Vita: HENkaku / h-encore / Enso, VitaShell, `ur0:data/libshacccg.suprx`. CapUnlocker is recommended.

**Build and install**
1. Download and extract the zip from [Releases](../../releases), then run `CONVERTIR.bat`. It takes about an hour (51 minutes on our PC, using 6 cores). You can stop it and resume later.
2. Install `work\para_la_vita\carrion.vpk` with VitaShell.
3. Copy `work\para_la_vita\carrion` to `ux0:data/`, then start the game.

**Known issues:** 20-30 fps in levels (below 30 the game runs in slow motion), no sound, long zone loads, and "Mod Loader" is not supported. Saving and continuing works on hardware. Nobody has finished the whole game on it yet.
