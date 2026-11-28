# Estudio de guitarra

Mi estudio de guitarra en el navegador: ampli y pedales propios, grabador y una jam que nunca se repite.

**Abrir:** https://alex-og-master.github.io/estudio-guitarra/

## Qué hay ahora
- **Banco de pruebas**: comprueba que la interfaz llega bien. Eliges la entrada y el canal, ves el nivel, afinas, ves la latencia y puedes oírte.

## Lo que viene
1. Ampli con 3 canales, pantallas, delay, reverb y el delay armónico
2. Grabador multipista (grabación en seco para cambiar el ampli después)
3. Jam infinita que te escucha
4. Modo reto para aprender el mástil

## Equipo
Donner DST-152 → Focusrite Scarlett Solo (entrada 2, INST) → PC con Windows → cascos en la Scarlett.

Configuración de la Scarlett: [docs/configurar-scarlett-windows.md](docs/configurar-scarlett-windows.md)

## Probar en local
`getUserMedia` no funciona desde `file://`, así que hay que servirlo:

```
npx serve .
```

y abrir http://localhost:3000
