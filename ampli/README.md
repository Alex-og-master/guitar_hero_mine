# Ampli

El ampli del estudio, como programa de Windows (y plugin VST3). Va por el driver **ASIO** de la Scarlett para que no haya retraso al tocar: en el navegador daba 66–86 ms; aquí debería quedarse en unos 5–10 ms.

## Descargar
- Programa: https://github.com/Alex-og-master/guitar_hero_mine/releases/download/ampli/Ampli.exe
- Plugin VST3 (para Reaper u otro programa): https://github.com/Alex-og-master/guitar_hero_mine/releases/download/ampli/Ampli-VST3.zip

GitHub lo compila solo cada vez que se sube un cambio en `ampli/`. Windows puede avisar de que el programa es de un "editor desconocido": «Más información» → «Ejecutar de todas formas».

## Primera vez
1. Guitarra en la entrada 1 con INST, cascos en la Scarlett.
2. Abre `Ampli.exe` y pulsa **Usar la Scarlett (ASIO)**: elige el driver de Focusrite, 48 kHz y bloque de 64 muestras.
3. **Apaga el Direct** de la Scarlett (si no, te oyes doble).
4. Toca. Arriba a la derecha sale la latencia. Si oyes chasquidos, sube el bloque a 128 en «Ajustes de audio».

## Qué hay en la v0
- **Estilo y Sonido** (barra de arriba): eliges un estilo (Limpio, Blues, Rock, Hard rock, Metal) y uno de sus sonidos de fábrica. Si tocas alguna perilla sale «modificado»; con **Guardar** lo guardas con tu nombre dentro de ese estilo (aparece en «Mis sonidos») y con **Borrar** quitas los tuyos. Se guardan en `%APPDATA%\Ampli\sonidos.xml`.
- **Entrada**: elegir entrada 1 (guitarra) o 2 (micro), medidor y **puerta de ruido** (quita el zumbido cuando no tocas).
- **Canal**: Limpio, Crunch o Distorsión, con **Ganancia**. La distorsión se calcula a 4 veces la frecuencia para que no suene "digital".
- **Tono**: Graves, Medios y Agudos.
- **Afinador** (botón arriba): eliges la afinación (Estándar, Drop D, medio tono abajo, un tono abajo, Drop C, Open G, Open D, DADGAD) y la referencia del La. Te dice qué cuerda estás tocando, si tienes que apretar o aflojar, y por defecto silencia el ampli mientras afinas.
- **Aprender** (botón arriba): problemas cortos que se corrigen escuchando la guitarra (notas del mástil, frases y escalas, ligados, bends, acordes, ritmo y oído), con puntuación por tema, racha, contrarreloj y 16 clases. Aquí no hay retraso: el metrónomo y las notas de oído suenan desde el propio ampli. Tu progreso se guarda en `%APPDATA%\Ampli\progreso.json`. Si el problema sugiere un sonido (p. ej. «Blues / Blues sucio»), el ampli se pone en ese sonido solo y al cerrar Aprender vuelve el tuyo. Al acertar una frase o un ritmo puedes repetirlo **más rápido** (+10 bpm) y guarda tu récord. **Intro** pasa al siguiente.
- **Ventana**: se puede hacer más grande arrastrando el borde, y **Pantalla completa** (botón o **F11**, **Esc** para salir) agranda todo para verlo de lejos.
- **Salida**: **Pantalla** (simula el altavoz; sin ella la distorsión suena a abeja), **Volumen** y medidor. Hay un limitador de seguridad para que nunca pegue un pico fuerte en los cascos.

## Compilar en el PC (opcional)
Hace falta Visual Studio 2022 (con "Desarrollo para el escritorio con C++") y CMake:

```
cmake -S ampli -B build -A x64
cmake --build build --config Release --target Ampli_Standalone
```

JUCE se descarga solo. Prueba del procesado sin tarjeta de sonido: añade `-DAMPLI_PRUEBAS=ON` y ejecuta `PruebaCadena` (con una carpeta como argumento guarda WAVs de cada canal).

## Código
- `src/Cadena.h` — todo el sonido: puerta → filtro de entrada → previo con sobremuestreo → tono → potencia → pantalla → volumen → limitador. No depende de la interfaz, por eso se puede probar solo.
- `src/Procesador.*` — el plugin: parámetros, elegir canal de entrada, medidores.
- `src/Sonidos.h` — estilos, sonidos de fábrica y los guardados por el usuario.
- `src/Afinador.h`, `src/PanelAfinador.*` — afinaciones, detección de la nota y el panel del afinador.
- `src/Editor.*`, `src/Aspecto.h` — la ventana, con aspecto propio de papel y tinta.

## Licencias
- JUCE: AGPLv3. ASIO SDK de Steinberg (`third_party/asiosdk`): GPLv3. Por eso el ampli se publica como código abierto (AGPLv3).
- "ASIO" es una marca de Steinberg Media Technologies GmbH.
