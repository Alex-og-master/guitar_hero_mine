// Detección de la nota fundamental por autocorrelación (método McLeod simplificado).
// Pensado para una sola nota de guitarra (Mi grave ~82 Hz hasta ~1300 Hz).

const F_MIN = 70;
const F_MAX = 1400;

export function detectarFrecuencia(buffer, sampleRate) {
  const n = buffer.length;

  // Nivel mínimo: si casi no hay señal, no hay nota.
  let rms = 0;
  for (let i = 0; i < n; i++) rms += buffer[i] * buffer[i];
  rms = Math.sqrt(rms / n);
  if (rms < 0.008) return null;

  const minLag = Math.floor(sampleRate / F_MAX);
  const maxLag = Math.min(Math.floor(sampleRate / F_MIN), n - 1);

  // NSDF: autocorrelación normalizada para cada retardo.
  const nsdf = new Float32Array(maxLag + 1);
  for (let lag = minLag; lag <= maxLag; lag++) {
    let ac = 0, m = 0;
    for (let i = 0; i < n - lag; i++) {
      const a = buffer[i], b = buffer[i + lag];
      ac += a * b;
      m += a * a + b * b;
    }
    nsdf[lag] = m > 0 ? (2 * ac) / m : 0;
  }

  // Primer pico que llegue al 90 % del máximo: evita saltos de octava.
  let max = 0;
  for (let lag = minLag; lag <= maxLag; lag++) if (nsdf[lag] > max) max = nsdf[lag];
  if (max < 0.6) return null;

  const umbral = 0.9 * max;
  let lag = minLag;
  while (lag < maxLag && nsdf[lag] < umbral) lag++;
  while (lag < maxLag && nsdf[lag + 1] > nsdf[lag]) lag++;

  // Interpolación parabólica para afinar entre muestras.
  const y0 = nsdf[lag - 1] ?? nsdf[lag], y1 = nsdf[lag], y2 = nsdf[lag + 1] ?? nsdf[lag];
  const den = y0 - 2 * y1 + y2;
  const desplaz = den !== 0 ? (0.5 * (y0 - y2)) / den : 0;

  return { frecuencia: sampleRate / (lag + desplaz), claridad: max, rms };
}
