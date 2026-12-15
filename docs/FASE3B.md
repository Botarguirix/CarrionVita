# Fase 3b · ¿Caben 30 fps? Medida exacta con el arnés de PC

Fecha: 14-12-2026. Medido en el PC con el código **traducido** de Carrion; el coste se traslada a la Vita con el banco.
Leyenda: ✅ medido · ⚠️ estimación.

## Cómo se mide
- `tools/perfil_c.py` añade a cada bloque del C traducido un contador de **instrucciones x64 ejecutadas**, y `pc/perfil.h` las reparte por función y por pareja llamador → llamada. El arnés se compila aparte, con `pc/compilar_pc.ps1 -Perfil` sobre `work/full_perfil`.
- `pc/medir_nivel.ps1 -Nivel X -Fps 30 -Paseo 15`: carga el nivel, limita los fps, mueve a la criatura con el ratón inyectado y escribe `perfil_X.txt`. El paseo va hacia objetivos al azar con el botón izquierdo pulsado y da tirones de vez en cuando. `tools/perfil_ver.py` lo resume.
- Las cuentas son exactas y no dependen de la velocidad del PC. Para pasarlas a tiempo en la Vita uso el banco, que se midió en la consola a 333 MHz. Ahí cuesta **7,0 ns por instrucción x64** y entre **154 y 384 ns por llamada**, según si la llamada lleva decimales. Lo escalo a 500 MHz.
- ⚠️ El banco cabe en la caché y el juego no: la estimación es un **mínimo**. Tampoco incluye el coste de las ~1500 llamadas a OpenGL por frame, que en la Vita harán vitaGL y el driver.

## Paso de tiempo ✅
- La **lógica avanza a paso fijo de 60 Hz**: con el juego limitado a 30 fps, la actualización corre **2 veces por frame** (`x1,99/frame`) y el dibujo, 1 vez.
- A 30 fps, el coste por frame es por tanto 2 actualizaciones y 1 dibujo. Ralentizar la lógica no vale, porque cambia la velocidad del juego.

## Coste por nivel (30 fps, con la criatura en movimiento) ✅
| Nivel | Instr. x64 por frame, hilo principal (mediana) | Llamadas por frame | Vita 500 MHz, hilo principal ⚠️ | Segundo hilo (física) ⚠️ |
|---|---|---|---|---|
| lab | 1,86 M | 47 000 | 13–21 ms | 3–5 ms |
| junkyard | 2,40 M | 55 000 | 17–25 ms | 2–4 ms |
| water | 2,65 M | 54 000 | 18–26 ms | 2–4 ms |
| mines | 2,67 M | 56 000 | 18–26 ms | 3–4 ms |
| bureau | 2,67 M | 64 000 | 19–29 ms | 5–8 ms |
| overworld | 2,72 M | 65 000 | 20–29 ms (sin la carga de zonas) | 5–7 ms (+2 hilos más) |
| nuclear | 3,08 M | 72 000 | 22–33 ms | 8–12 ms |
| bunker | 3,43 M | 79 000 | 24–36 ms | 5–7 ms |
| weapons | 3,62 M | 80 000 | 25–38 ms | 8–13 ms |
| jungle | 4,07 M | 99 000 | **29–44 ms** | **15–24 ms** |
- Presupuesto: **33,3 ms**, y el hilo principal también tiene que enviar el dibujo a OpenGL.
- Los picos son pequeños: el percentil 95 está un 5–10 % por encima de la mediana.
- **Overworld:** cargar una zona nueva cuesta **730 M instrucciones de golpe** (función `f_64830` y siguientes). En la Vita eso es una pausa de ~5 s en el hilo principal. Habrá que sacarla a otro hilo o tenerla precalculada.

## Dónde se va el tiempo (hilo principal) ✅
| Parte | Peso | Cómo baja |
|---|---|---|
| Actualización (`f_363390`, 2 por frame) | 53–73 % | Solo con atajos de lógica autorizados y medidos uno a uno |
|  · física en el hilo principal (`f_4BC5D0`: resolución de contactos, `f_450530` de unas 320 instrucciones de coma flotante, de 900 a 2000 veces por frame) | 13–42 % | Reescribir a mano las funciones más usadas en C nativo con NEON, con el mismo resultado |
|  · resto de la lógica (`f_4BBE10`) | 23–41 % | — |
| Dibujo (`f_4BCF60` y otros, 1 por frame) | 27–47 % | Recortes de partículas, fondos y efectos |
| **Coste de las llamadas** (50 000–100 000 por frame) | **40–55 % de la estimación** | Abaratar las llamadas en el traductor (fase 1), sin tocar el juego |

Probé a saltar funciones enteras (`CARRION_SALTA`) para ver qué hace cada una. No da conclusiones: el estado del juego diverge, algunas cosas se acumulan y el coste sube ×2–×7. Identificar las partes de dibujo que se pueden recortar queda para la fase 6, con la criatura quieta en el mismo sitio.

## Conclusión
- **30 fps parece alcanzable**, mucho mejor de lo que estimó la fase 0. La fase 0 partía de tiempos del PC a 60 fps con sincronía vertical, con el procesador casi siempre en reposo, y salían de 2 a 3 veces más altos.
- 4 niveles caben ya en el presupuesto según el modelo. 4 quedan justos. **jungle** y **weapons** se pasan, aunque no entra en la cuenta el coste de OpenGL.
- Lo que más pesa es abaratar las **llamadas** en el traductor: puede quitar de 5 a 15 ms por frame sin tocar el juego. Después vienen la física nativa y, por último, los recortes de dibujo.
- Lo que falta comprobar: los fallos de caché y el coste de OpenGL en la consola (fase 5). Pendiente: la pausa al cargar zonas en overworld.
