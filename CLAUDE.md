# Estudio de guitarra

Estudio de guitarra en el ordenador, hecho a medida: ampli y pedales propios, grabador y jam infinita.
Proyecto aparte: **no se cruza con otros proyectos** (ni Clawdy, ni el mar evolutivo, ni el Radar, ni Sobrevive a la uni).

## Equipo
- Guitarra: Donner DST-152 (HSS: humbucker en el puente, dos single en medio y mástil, división de bobinas). Pastillas pasivas.
- Interfaz: Focusrite Scarlett Solo 4.ª gen. **La guitarra va en la entrada 1 (jack del frontal, botón INST)**; la entrada 2 es el XLR de micro de la parte de atrás. En el navegador la entrada 1 llega como **canal izquierdo** de un stream estéreo (Windows la llama «Analogue 1 + 2 (Focusrite USB Audio)»).
- Cascos a la salida de auriculares de la Scarlett.
- Ordenador: PC con Windows (driver Focusrite + Focusrite Control 2). Firefox es su navegador.
- Cascos: JBL Tune 530 (clavija de 3,5 mm con micro, TRRS) → divisor CTIA UGREEN (clavija de cascos) → adaptador ISY 3,5 → 6,35 → Scarlett. Sin divisor se anulan las voces y la guitarra (el centro).

## Técnica
- **Ampli: programa de escritorio en C++ con JUCE 8** (`ampli/`), Standalone + VST3, con **ASIO** (SDK en `third_party/asiosdk`, GPLv3). Decidido el 2/12/2026: en el navegador la latencia en Windows era de 66 ms (Firefox) y 86 ms (Edge), imposible para tocar; con el Direct de la Scarlett, sin retraso.
  - GitHub Actions (`.github/workflows/ampli.yml`) compila en Windows en cada push a `ampli/**`, ejecuta `PruebaCadena` y publica `Ampli.exe` y `Ampli-VST3.zip` en la release `ampli`. El usuario no necesita Visual Studio.
  - El sonido está en `ampli/src/Cadena.h`, sin dependencias de la interfaz, para probarlo con `PruebaCadena` (`-DAMPLI_PRUEBAS=ON`).
  - En Linux (este entorno) se puede compilar y sacar captura de la ventana con Xvfb para revisar la interfaz.
  - Textos con tildes: `juce::String::fromUTF8` (helper `u8` en Editor.cpp) y `/utf-8` en MSVC.
- **Resto (banco de pruebas, grabador, jam): web** (HTML + JS con módulos ES, sin paso de compilación), servida con GitHub Pages desde `main` en la raíz. Ahí la latencia no molesta (se compensa al grabar).
- Audio con Web Audio API. Para DSP propio, `AudioWorklet`.
- `getUserMedia` siempre con `echoCancellation`, `noiseSuppression` y `autoGainControl` a `false`, y `channelCount: 2` para poder elegir el canal de la guitarra.
- `AudioContext({ latencyHint: 'interactive' })`. Medir y enseñar la latencia.
- Para probar en local hace falta https o `localhost` (getUserMedia no va desde `file://`): `npx serve .` o `python -m http.server`.

## Estilo y decisiones
- Interfaz y textos en español.
- Original: nada copiado de marcas de amplis o pedales (ni nombres, ni logos, ni diseños). Pedalera dibujada a mano, estilo propio.
- Explicar las cosas sin jerga cuando se le enseñan al usuario.

## Plan (en este orden)
1. **Banco de pruebas** (hecho, `index.html`): elegir entrada y canal, medidor de nivel, afinador, latencia, escucharse.
2. **Ampli** (escritorio, JUCE). **v0 hecho**: entrada 1/2, puerta, canal limpio/crunch/distorsión con sobremuestreo ×4, graves/medios/agudos, potencia, pantalla por filtros, volumen, limitador de seguridad, medidores, latencia en pantalla y botón «Usar la Scarlett (ASIO)». **Afinador hecho** (4/12): botón «Afinador» que abre un panel con 8 afinaciones (Estándar, Drop D, medio tono abajo, un tono abajo, Drop C, Open G, Open D, DADGAD), referencia del La 430–450 Hz, «silenciar el ampli mientras afino», nota grande, dial de cents y las 6 cuerdas con la que suena resaltada (`Afinador.h`, `PanelAfinador.*`; la afinación elegida se guarda en el estado del plugin). **Estilos y sonidos hechos** (5/12): barra con «Estilo» (Limpio, Blues, Rock, Hard rock, Metal) y «Sonido» (13 de fábrica + «Mis sonidos»), Guardar (pide nombre, avisa si sobrescribe) y Borrar los propios, aviso «modificado» al tocar perillas (`Sonidos.h`; los del usuario en `%APPDATA%\Ampli\sonidos.xml`, compartido entre programa y VST3). **Pendiente v1**: pantallas con respuestas de impulso (`juce::dsp::Convolution`), delay, reverb, el primer pedal imposible: **delay armónico** (las repeticiones avanzan por la escala), pedalera dibujada a mano.
3. **Grabador v1**: multipista, metrónomo y cuenta atrás, grabar **en seco** y re-ampear después, exportar WAV/MP3, compensar la latencia de grabación.
4. **Jam infinita v1**: base de batería + bajo que nunca se repite (bloques encadenados con probabilidades, secciones), mástil con las notas buenas y la que tocas, resumen por chorus. "Congelar la jam" para grabar encima.
5. **Modo reto** (Mástil a ciegas): "¡Toca un Fa!" sobre la base y a ritmo.
   - **Aprender (hecho, 5/12; sustituye a la práctica diaria)**: `aprender.html`, un «chess.com de la guitarra». **Problemas** que se corrigen escuchando la guitarra (tipos `nota`, `secuencia`, `bend`, `oido`, `acorde`, `ritmo`), ELO por tema (K=32), racha, contrarreloj de 3 min, pista, ver solución, y `?problema=<id>` para abrir uno concreto. **Clases** (`aprender/clases.json`, 16, 2–3 por tema) con explicación, tabs/acordes y sus problemas; se desbloquean en orden. Progreso en localStorage (`aprender-progreso`), incluida la calibración de latencia para el ritmo.
     - Motor: `analisis.js` (altura McLeod sobre ventana de 2048 diezmada ×2, cuadros cada 512 muestras, segmentador de notas por golpe de púa y por cambio estable de altura para ligados, estimación de varias notas a la vez para acordes), `escucha.js` (AudioWorklet), `comprobar.js` (corrección por tipo), `corredor.js` (UI de un problema), `problemas.js` (biblioteca, generadores infinitos de mástil y oído, elección por nivel, ELO), `sinte.js` (guitarra sintética para oído).
     - Pruebas: `node aprender/pruebas/prueba.mjs` (guitarra sintética: frases, ligados, bends, 7 acordes, ritmo). Para probar la página: WAV sintético como micrófono falso de Chrome (`--use-file-for-fake-audio-capture`).
     - Biblioteca **fija** (decidido 6/12: sin tarea diaria; se amplía a mano cuando el usuario lo pida, siguiendo `aprender/GUIA.md` y `python3 aprender/validar.py`): `aprender/problemas/indice.json` lista los archivos; `base.json` (52, generado con `aprender/herramientas/crear_base.py`) y `2026-12-06.json` (8).
     - **Dentro del Ampli (6/12)**: botón «Aprender» con Problemas y Clases, versión C++ en `ampli/src/aprender/` (`Analisis.h`, `Comprobar.h` = mismos algoritmos que la web; `Motor.h` = `Sinte` (guitarra sintética y clics mezclados en la salida en su muestra exacta) + `HiloEscucha` (lee el anillo de entrada del procesador con contador de muestras absolutas `muestrasTotales()`/`leerDesde()`); `Biblioteca.h` (problemas, clases, generadores, ELO; progreso en `%APPDATA%\Ampli\progreso.json`); `PanelAprender.*`, `Dibujo.*`). Los JSON de `aprender/` se meten como BinaryData al compilar (CMake `juce_add_binary_data`, `indice.json` manda el orden). Ritmo: latencia = entrada + salida del dispositivo (la pone la ventana en `latenciaDispositivo`). Pruebas en `PruebaCadena` (mismos casos que la web + hilo de escucha + clic exacto).
     - Ojo en JUCE: guardar el `juce::var` de `JSON::parse` en una variable antes de `getArray()` (si no, puntero colgante).
     - (6/12) Al abrir un problema con `sonido` el Ampli se cambia solo a ese sonido de fábrica y al cerrar Aprender vuelve el de antes. Tras acertar una frase/escala/riff o un ritmo sale «Más rápido: X bpm» (+10 bpm sobre lo medido o el mínimo; las repeticiones no cuentan para los puntos) y se guarda el récord de tempo por problema (`records` en progreso.json). Al decidir, la vista baja sola al resultado; Intro = Siguiente.
   - **Ventana (6/12)**: redimensionable (920×550 mínimo) y «Pantalla completa» (botón, F11; Esc sale), que además hace zoom de toda la interfaz con `Desktop::setGlobalScaleFactor` y al salir restaura el tamaño anterior.
6. Banda que reacciona, tomas, "guárdame eso", cuaderno de riffs, tablatura automática, doblar guitarras.

## Estructura
- `ampli/` — el ampli de escritorio (JUCE + CMake). Ver `ampli/README.md`.
- `third_party/asiosdk/` — cabeceras del ASIO SDK (GPLv3).
- `index.html` — banco de pruebas (de momento es la portada).
- `src/nucleo/` — piezas compartidas: `entrada.js` (abrir la interfaz y elegir canal), `afinador.js` (detección de nota), `notas.js`.
- `aprender.html` + `aprender/` — problemas y clases (ver arriba). `practica.html` redirige aquí.
- `docs/` — guías para el usuario (configurar la Scarlett en Windows).
