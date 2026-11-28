# Estudio de guitarra

Estudio de guitarra en el ordenador, hecho a medida: ampli y pedales propios, grabador y jam infinita.
Proyecto aparte: **no se cruza con otros proyectos** (ni Clawdy, ni el mar evolutivo, ni el Radar, ni Sobrevive a la uni).

## Equipo
- Guitarra: Donner DST-152 (HSS: humbucker en el puente, dos single en medio y mástil, división de bobinas). Pastillas pasivas.
- Interfaz: Focusrite Scarlett Solo 4.ª gen. **La guitarra va en la entrada 1 (jack del frontal, botón INST)**; la entrada 2 es el XLR de micro de la parte de atrás. En el navegador la entrada 1 llega como **canal izquierdo** de un stream estéreo (Windows la llama «Analogue 1 + 2 (Focusrite USB Audio)»).
- Cascos a la salida de auriculares de la Scarlett.
- Ordenador: PC con Windows (driver Focusrite + Focusrite Control 2).

## Técnica
- Web (HTML + JS con módulos ES, sin paso de compilación), servida con GitHub Pages desde `main` en la raíz.
- Audio con Web Audio API. Para DSP propio, `AudioWorklet`.
- `getUserMedia` siempre con `echoCancellation`, `noiseSuppression` y `autoGainControl` a `false`, y `channelCount: 2` para poder elegir el canal de la guitarra.
- `AudioContext({ latencyHint: 'interactive' })`. La latencia es lo crítico: medirla y enseñarla. Si el navegador no da, pasar a app de escritorio o plugin VST.
- Para probar en local hace falta https o `localhost` (getUserMedia no va desde `file://`): `npx serve .` o `python -m http.server`.

## Estilo y decisiones
- Interfaz y textos en español.
- Original: nada copiado de marcas de amplis o pedales (ni nombres, ni logos, ni diseños). Pedalera dibujada a mano, estilo propio.
- Explicar las cosas sin jerga cuando se le enseñan al usuario.

## Plan (en este orden)
1. **Banco de pruebas** (hecho, `index.html`): elegir entrada y canal, medidor de nivel, afinador, latencia, escucharse.
2. **Ampli v1**: puerta de ruido → previo/distorsión (WaveShaper con curva propia) → EQ graves/medios/agudos → etapa de potencia → pantalla con IR (ConvolverNode) → delay y reverb. 3 canales (limpio, crunch, distorsión) y el primer pedal imposible: **delay armónico** (las repeticiones avanzan por la escala).
3. **Grabador v1**: multipista, metrónomo y cuenta atrás, grabar **en seco** y re-ampear después, exportar WAV/MP3, compensar la latencia de grabación.
4. **Jam infinita v1**: base de batería + bajo que nunca se repite (bloques encadenados con probabilidades, secciones), mástil con las notas buenas y la que tocas, resumen por chorus. "Congelar la jam" para grabar encima.
5. **Modo reto** (Mástil a ciegas): "¡Toca un Fa!" sobre la base y a ritmo.
6. Banda que reacciona, tomas, "guárdame eso", cuaderno de riffs, tablatura automática, doblar guitarras.

## Estructura
- `index.html` — banco de pruebas (de momento es la portada).
- `src/nucleo/` — piezas compartidas: `entrada.js` (abrir la interfaz y elegir canal), `afinador.js` (detección de nota), `notas.js`.
- `docs/` — guías para el usuario (configurar la Scarlett en Windows).
