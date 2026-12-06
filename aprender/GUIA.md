# Guía para añadir problemas nuevos

Los problemas y las clases (un «chess.com de la guitarra») están en `aprender/problemas/*.json` y `aprender/clases.json`.
Los usan la web (`aprender.html`) y el Ampli (botón «Aprender»), que los mete dentro del `.exe` al compilar: al cambiar
estos JSON y hacer push, GitHub vuelve a compilar el Ampli con ellos. La biblioteca es fija y se amplía a mano cuando
se pida (ya no hay tarea diaria).

## El guitarrista
- Nivel **básico** que va subiendo: acordes abiertos bien, algo de cejilla, alguna escala y riffs sencillos.
- Guitarra Donner DST-152, afinación estándar. Toca con el Ampli del repo (los sonidos válidos están en `validar.py`, `SONIDOS`).

## Qué añadir en una tanda
- Los problemas nuevos van en un archivo nuevo `aprender/problemas/<nombre>.json` (una lista JSON), con un reparto parecido a este por cada 8:
  - 3 de `frases` o `escalas` (tipo `secuencia`): riffs originales, frases de solo, escalas en otra posición, arpegios.
  - 1 de `tecnica`: un `bend` o una `secuencia` con ligados (`h`, `p`).
  - 1 de `acordes`: tipo `acorde` (solo **mayores y menores**: el reconocedor no distingue más) o un arpegio (`secuencia`).
  - 1 de `ritmo`: tipo `ritmo` con un patrón nuevo.
  - 1 de `oido`: tipo `oido` con 2–4 notas (`notas` en MIDI) o tipo `acorde` con `"mostrar": "oido"`.
  - 1 libre: el tema que menos problemas tenga en la biblioteca.
- **Dificultad** (400–2000): reparte entre 700 y 1500, algo por encima de la media de la biblioteca.
  Referencia: 600 = acorde abierto fácil; 800 = escala de una posición; 1000 = riff de 8 notas o bend afinado; 1300 = frase cruzando cuerdas o ligados seguidos; 1500 = sacar de oído un acorde o 4 notas.
- **No repitas**: mira los problemas existentes (todos los archivos de `indice.json`) y no copies uno ya hecho.
- **id**: únicos en toda la biblioteca, con un prefijo de la tanda (p. ej. `t2-01` … `t2-08`).

## Derechos de autor (importante)
- **Nunca** tabs, melodías ni riffs de canciones existentes. Todo es **original**. Se puede decir «en el estilo de…».

## Formato de cada tipo
Campos comunes: `id`, `tipo`, `tema`, `dificultad`, `titulo`, `enunciado`; opcionales `pista` (antes de responder),
`explicacion` (sale al acertar) y `sonido` (sonido del Ampli, `"Estilo / Sonido"`).

- `secuencia` (frases, escalas, arpegios): `"tab": [6 líneas e B G D A E]`. **Una nota cada vez** (nada de acordes en la tab):
  la página espera las notas en orden de columna. Opcional `bpm_minimo` + `notas_por_tiempo` (2 = corcheas) para retos de velocidad.
  Ligados: `5h7`, `8p5`; deslizado `5/7`. Ancho de nota fijo (cada número ocupa su hueco y sus guiones), barras `|` alineadas.
- `bend`: `"objetivo": {"cuerda": 3, "traste": 7, "semitonos": 2}` y una tab con la nota y `b` (`G|-7b-|`).
- `oido`: `"notas": [57, 60, 62]` (MIDI; cuerdas al aire: 6.ª=40, 5.ª=45, 4.ª=50, 3.ª=55, 2.ª=59, 1.ª=64). Notas cómodas, entre 45 y 72.
- `acorde`: `"objetivo": {"raiz": "Re", "calidad": "menor", "trastes": "xx0231"}` (de la 6.ª a la 1.ª; `"cejilla": n` si la hay)
  y `"mostrar": "diagrama"` (se ve el diagrama) u `"oido"` (la página lo toca y hay que descubrirlo). Los trastes tienen que dar exactamente las notas del acorde.
- `ritmo`: `"patron": "x - x x x - x x"` (8 casillas = las corcheas de un compás de 4/4: 1 y 2 y 3 y 4 y), `"bpm": 60–140`, `"compases": 2`.
- `nota` no hace falta: las notas del mástil salen de un generador infinito.

## Al terminar
1. Añade el nombre del archivo nuevo al final de `"archivos"` en `aprender/problemas/indice.json`.
2. `python3 aprender/validar.py` tiene que decir OK (comprueba tabs, acordes, patrones, ids y sonidos).
3. Revisa a mano que cada tab tiene sentido musical (notas de la escala o del acorde que dice el enunciado, digitación tocable) y que el título y el enunciado dicen lo que hay que tocar.
4. Commit y push a `main`. Si hay clases nuevas, van en `aprender/clases.json` (sus problemas tienen que existir: `validar.py` lo comprueba).
