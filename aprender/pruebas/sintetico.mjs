// Guitarra sintética para las pruebas: notas con púa, ligados, bends, acordes rasgueados y ruido de fondo.
export const FS = 48000;

function rng(semilla) { let s = semilla >>> 0; return () => ((s = (s * 1664525 + 1013904223) >>> 0) / 4294967296); }

/** Nota pulsada: suma de armónicos con decaimiento + golpe de púa. curvaMidi(tRel) permite bends y ligados. */
export function nota(salida, inicio, dur, midiOCurva, { amp = 0.25, pua = true, semilla = 1 } = {}) {
  const r = rng(semilla);
  const curva = typeof midiOCurva === 'function' ? midiOCurva : () => midiOCurva;
  const pesos = [1, 0.8, 0.55, 0.35, 0.25, 0.15, 0.1, 0.06];
  const fases = pesos.map(() => r() * Math.PI * 2);
  const i0 = Math.round(inicio * FS), n = Math.round(dur * FS);
  const fasesAcum = pesos.map(() => 0);
  for (let i = 0; i < n && i0 + i < salida.length; i++) {
    const t = i / FS;
    const f0 = 440 * Math.pow(2, (curva(t) - 69) / 12);
    let v = 0;
    pesos.forEach((p, h) => {
      fasesAcum[h] += (2 * Math.PI * f0 * (h + 1)) / FS;
      if (f0 * (h + 1) < FS / 2) v += p * Math.exp(-t * (1.2 + h * 0.6)) * Math.sin(fasesAcum[h] + fases[h]);
    });
    const ataque = Math.min(1, t / 0.003);
    const golpe = pua && t < 0.006 ? (r() * 2 - 1) * 0.5 * (1 - t / 0.006) : 0;
    const final = i > n - 480 ? (n - i) / 480 : 1;          // apagado suave
    salida[i0 + i] += amp * (v * ataque + golpe) * final;
  }
}

export function ruido(salida, nivel = 0.001, semilla = 9) {
  const r = rng(semilla);
  for (let i = 0; i < salida.length; i++) salida[i] += (r() * 2 - 1) * nivel;
}

export const vacio = (segundos) => new Float32Array(Math.round(segundos * FS));
