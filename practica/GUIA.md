# Guía para preparar la práctica diaria

Cada mañana (7:40, hora de Madrid) una tarea programada lee esta guía y escribe la práctica del día en
`practica/dias/AAAA-MM-DD.json`. La página `practica.html` la dibuja con tabs, acordes y metrónomo.

## El guitarrista
- Nivel **básico**: acordes abiertos bien, algo de cejilla, alguna escala y riffs sencillos.
- **30 minutos** al día.
- Guitarra Donner DST-152 (humbucker en el puente, dos single), afinación estándar salvo que el día diga otra.
- Toca con el **Ampli** del repo. Cada ejercicio dice qué **sonido** usar (`Estilo / Sonido`), de estos:
  - Limpio / Cristalino · Limpio / Cálido (jazz) · Limpio / Funk
  - Blues / Blues suave · Blues / Blues sucio
  - Rock / Rock clásico · Rock / Estilo AC/DC · Rock / Indie
  - Hard rock / Hard rock · Hard rock / Solos con sustain
  - Metal / Metal clásico (80s) · Metal / Metal moderno · Metal / Nu metal

## Cómo es un día
- 3 o 4 ejercicios que suman **30 minutos**:
  1. **Calentamiento** (5 min): técnica de mano izquierda o púa alterna, distinto cada día.
  2. **Tema principal** (12–15 min): uno o dos ejercicios del tema que toque hoy.
  3. **Reto del día** (5–8 min): algo concreto y medible ("4 compases seguidos a 80 bpm sin parar").
  4. Opcional: **repaso** (5 min) de algo de días anteriores, a un tempo un poco más alto.
- Rotación de temas (según `dia` en el índice, módulo 6):
  1. Acordes y cambios (abiertos, cejilla de Fa, cambios a tempo)
  2. Ritmo y rasgueo (patrones, apagados con la palma, síncopas)
  3. Escalas (pentatónica menor y mayor en distintas posiciones, escala mayor)
  4. Técnica (púa alterna, legato: ligados ascendentes/descendentes, bends, vibrato, deslizados)
  5. Riffs y melodías (riffs **originales** en el estilo de rock, blues, metal, funk…)
  6. Oído y mástil (notas en el mástil, intervalos, sacar una frase de oído, arpegios)
- Cada 7.º día (`dia` múltiplo de 7): **repaso** de la semana a más tempo, sin tema nuevo.
- Variar estilos y sonidos del Ampli a lo largo de la semana.

## Progresión
- Antes de escribir, lee los últimos 7 días en `practica/dias/` y su campo `nivel`.
- Un ejercicio que vuelve sube el `bpm.objetivo` unos 4–6 bpm, o añade una variación.
- Nada de saltos grandes: si el día anterior tenía cejilla nueva, hoy no metas otra cosa nueva y difícil.
- Los tempos de partida para nivel básico: 60–80 bpm en negras o corcheas.

## Derechos de autor (importante)
- **Nunca** tabs, letras ni melodías de canciones existentes. Todo lo que se toca es **original**.
- Se puede decir "un riff en el estilo de AC/DC", pero el riff tiene que ser inventado y no parecerse a uno conocido.

## Formato del archivo (`practica/dias/AAAA-MM-DD.json`)
```json
{
  "fecha": "2026-12-05",
  "dia": 1,
  "tema": "Acordes y cambios",
  "minutos": 30,
  "nivel": "básico",
  "resumen": "Una o dos frases: qué se trabaja hoy y por qué.",
  "ejercicios": [
    {
      "titulo": "Calentamiento: araña 1-2-3-4",
      "tipo": "calentamiento",
      "minutos": 5,
      "sonido": "Limpio / Cristalino",
      "bpm": { "inicio": 60, "objetivo": 72, "subdivision": "corcheas" },
      "objetivo": "Qué tiene que salir bien.",
      "pasos": ["Paso 1", "Paso 2"],
      "consejo": "Un consejo corto.",
      "tabs": [
        { "titulo": "Cuerdas 6 a 1", "lineas": [
          "e|-----------------|",
          "B|-----------------|",
          "G|-----------------|",
          "D|-----------------|",
          "A|-----------------|",
          "E|-1-2-3-4---------|"
        ] }
      ],
      "acordes": [ { "nombre": "Do", "trastes": "x32010" } ]
    }
  ]
}
```
- `tipo`: `calentamiento`, `acordes`, `ritmo`, `escalas`, `tecnica`, `riff`, `oido`, `reto` o `repaso`.
- `bpm` es opcional (sin él no sale metrónomo). `subdivision`: `negras`, `corcheas`, `tresillos` o `semicorcheas`.
- `tabs` y `acordes` son opcionales. Cada tab tiene **6 líneas** en el orden `e B G D A E` (aguda arriba), todas con la misma longitud,
  empiezan por la letra de la cuerda y `|`. Números = trastes; `-` = espacio; `|` = barra de compás.
  Símbolos: `h` ligado ascendente, `p` descendente, `b` bend, `r` soltar bend, `/` `\` deslizar, `~` vibrato, `x` nota apagada.
  Que cada compás tenga el mismo ancho y las notas a la vez estén en la misma columna.
- Rasgueos: en `pasos` con flechas, p. ej. `"↓ ↓↑ ↑↓↑"`, o con `"patron": "↓ - ↓ ↑ - ↑ ↓ ↑"` en el ejercicio.
- `acordes.trastes`: 6 caracteres de la 6.ª a la 1.ª, `x` = no se toca, `0` = al aire; con traste ≥ 10 usa `"trastes": "x-10-12-12-12-10"`
  (separado por guiones). Opcional `"cejilla": 1` (traste de la cejilla).

## Al terminar
1. `python3 practica/validar.py practica/dias/AAAA-MM-DD.json` tiene que decir OK.
2. Añadir la entrada al principio de `practica/indice.json` (`fecha`, `dia`, `tema`).
3. Commit (`Práctica del AAAA-MM-DD: <tema>`) y push a `main`.
