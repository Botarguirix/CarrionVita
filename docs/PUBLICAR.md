# Notas del release v0.1.0-alpha

Port no oficial de **Carrion** para PS Vita. Este release **no trae una VPK**: trae el programa que la genera en tu PC a partir de **tu propia copia de GOG**. La VPK que sale lleva código del juego, así que es solo para ti: no la compartas.

*English: this release does not ship a VPK. It ships the tool that builds one on your PC from **your own GOG copy** (1.0.5, Windows). See the English section of the README. Do not share the resulting VPK.*

Todo el código lo escribió una IA (Claude Opus 5.5 y Claude Sonnet 5.5, con Claude Code).

## Cómo se usa

1. Instala lo que pide el [README](https://github.com/Botarguirix/CarrionVita#requisitos): Python, VitaSDK y MSYS2 con binutils.
2. Descomprime `CarrionVita-v0.1.0-alpha.zip` en una carpeta de ruta corta y abre `CONVERTIR.bat`.
3. Instala `work\para_la_vita\carrion.vpk` y copia la carpeta `work\para_la_vita\carrion` a `ux0:data/`.

La generación tarda alrededor de una hora: 51 minutos en nuestro PC, con 6 núcleos en uso. Si la cortas, sigue donde iba.

Hace falta **Carrion 1.0.5 de GOG** (`Carrion.exe`, SHA-256 `f905dce8c33a9bd9fa7dc944301c2c2f2ad04cdea25d263e4aebc9c34cbb4088`). La copia de Steam se rechaza: necesita el cliente de Steam y este proyecto no se salta esa comprobación.

## Visto en una Vita real

- Menú a 60 fps; zonas de juego entre 20 y 30 fps (unos 25 en la selva). Por debajo de 30 va a cámara lenta.
- Guardar, cerrar el juego y continuar la partida.
- Corregido el parpadeo de pantalla completa (medido en la selva).

## Problemas conocidos

- Sin sonido.
- Esperas largas al cargar zonas: en una partida, varias de 6 a 9 segundos y una de 23.
- No entres en «Mod Loader»: no está soportado y puede cerrar el juego.

## Sin comprobar

- El juego completo de principio a fin.
- El generador en un PC distinto del nuestro, con las herramientas recién instaladas.
- La VPK exacta que sale de este generador no se ha instalado en la consola. La probada se hizo con las mismas fuentes: tiene el mismo tamaño y los mismos símbolos, y solo cambia el orden de unas funciones en 2 de los 411 archivos compilados.

Proyecto de fans sin ánimo de lucro, sin relación con Phobia Game Studio, Devolver Digital, GOG ni Sony.
