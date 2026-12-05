// Guitarra sintética (Karplus-Strong) para los problemas de oído: toca notas y acordes.
import { midiAHz } from './analisis.js';

function cuerda(ctx, midi, cuando, dur = 1.6, vol = 0.35) {
  const fs = ctx.sampleRate;
  const n = Math.round(fs * dur);
  const buf = ctx.createBuffer(1, n, fs);
  const y = buf.getChannelData(0);
  const periodo = fs / midiAHz(midi);
  const p = Math.max(2, Math.round(periodo));
  const linea = new Float32Array(p);
  for (let i = 0; i < p; i++) linea[i] = Math.random() * 2 - 1;
  let idx = 0;
  const amort = Math.pow(0.5, 1 / (fs * 0.9 / p));            // decae a la mitad en ~0,9 s
  for (let i = 0; i < n; i++) {
    const sig = (idx + 1) % p;
    const v = linea[idx];
    linea[idx] = amort * 0.5 * (v + linea[sig]);
    y[i] = v * vol * (i > n - 2000 ? (n - i) / 2000 : 1);
    idx = sig;
  }
  const src = ctx.createBufferSource();
  src.buffer = buf;
  // Un filtro paso bajo suaviza el sonido para que se parezca más a una guitarra limpia
  const lp = ctx.createBiquadFilter();
  lp.type = 'lowpass'; lp.frequency.value = 3500;
  src.connect(lp).connect(ctx.destination);
  src.start(cuando);
  return src;
}

/** Toca una secuencia de notas MIDI (una cada `paso` segundos) o un acorde si `junto`. */
export function tocar(ctx, midis, { paso = 0.5, junto = false } = {}) {
  const t0 = ctx.currentTime + 0.08;
  midis.forEach((m, k) => cuerda(ctx, m, junto ? t0 + k * 0.015 : t0 + k * paso, junto ? 2.2 : Math.max(0.6, paso * 1.4)));
  return (junto ? 0.1 : midis.length * paso) + 0.6;     // duración aproximada en segundos
}
