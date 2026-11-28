# Configurar la Scarlett Solo en Windows

## 1. Conectar
- USB: el cable de la caja, de la Scarlett a un puerto del PC (mejor directo que en un hub). No necesita enchufe.
- Guitarra: a la **entrada 1**, el jack del frontal, y pulsa **INST**. (La entrada 2 es el conector XLR de atrás, para micro.)
- Cascos: a la salida de auriculares de la Scarlett (si son de clavija pequeña, adaptador de 3,5 mm hembra a 6,3 mm macho). Volumen de cascos bajado al enchufar.

## 2. Instalar el software
1. Al conectarla aparece como un pendrive, «Scarlett Solo 4th Gen», en el Explorador de archivos.
2. Ábrelo y haz doble clic en el enlace de Easy Start. Te lleva a la web de Focusrite.
3. Sigue los pasos: instala **Focusrite Control 2** (trae el driver).
4. Abre Focusrite Control 2 y, si te lo ofrece, actualiza la Scarlett.
5. Al terminar deja de salir como pendrive. Eso es bueno.

## 3. Ajustes de Windows
1. Configuración → Sistema → Sonido.
2. **Salida**: Scarlett Solo. **Entrada**: Scarlett Solo.
3. En la entrada Scarlett Solo → Propiedades:
   - Formato: **2 canales, 24 bits, 48000 Hz**.
   - Mejoras de audio: **desactivadas**.
4. Haz lo mismo en la salida (48000 Hz, sin mejoras). Que entrada y salida vayan a la misma frecuencia evita chasquidos.

## 4. Ganancia
- Toca fuerte y sube la ganancia de la entrada 1 hasta que el aro se quede **verde**, sin llegar a rojo.
- Si suena flojo en los cascos, sube los cascos, no la ganancia.

## 5. Oírte sin retraso
- Activa **Direct Monitor** (botón del frontal o en Focusrite Control 2) para oír la guitarra limpia sin retraso.
- Cuando uses nuestro ampli, **apágalo**: si no, oirás la guitarra dos veces (seca y con el ampli).

## 6. Probar en el banco de pruebas
1. Abre https://alex-og-master.github.io/guitar_hero_mine/ en Chrome o Edge.
2. Dale a «Conectar», acepta el permiso del micrófono y elige «Analogue 1 + 2 (Focusrite USB Audio)».
3. Canal: **izquierdo (entrada 1)**.
4. Toca: el medidor se mueve y el afinador te dice la nota.
5. Mira la latencia. Por debajo de ~20 ms se toca bien; por encima de ~30 ms se nota.

## Si algo falla
- **No sale la Scarlett en la lista**: recarga la página después de aceptar el permiso.
- **El medidor no se mueve**: mira que el canal sea el izquierdo y que INST esté pulsado.
- **Chasquidos**: entrada y salida a 48000 Hz y otras apps de audio cerradas.
- **Se oye doble**: apaga Direct Monitor mientras usas el ampli del navegador.
