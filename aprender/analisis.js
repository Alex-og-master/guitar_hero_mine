// Análisis de la guitarra: altura de la nota, inicios de nota, curva de bends y acordes.
// Funciones puras (sin navegador) para poder probarlas en Node con señales sintéticas.

export const NOMBRES = ['Do', 'Do♯', 'Re', 'Re♯', 'Mi', 'Fa', 'Fa♯', 'Sol', 'Sol♯', 'La', 'La♯', 'Si'];
export const CUERDAS_AIRE = { 6: 40, 5: 45, 4: 50, 3: 55, 2: 59, 1: 64 };   // afinación estándar (MIDI)
export const nombreNota = (midi) => NOMBRES[((midi % 12) + 12) % 12];
export const octava = (midi) => Math.floor(midi / 12) - 1;
export const hzAMidi = (hz) => 69 + 12 * Math.log2(hz / 440);
export const midiAHz = (m) => 440 * Math.pow(2, (m - 69) / 12);

/** Altura por autocorrelación normalizada (McLeod). x ya diezmado; fs su frecuencia. Devuelve {hz, claridad} o null. */
export function detectarAltura(x, fs, fMin = 65, fMax = 1400) {
  const n = x.length;
  let e = 0;
  for (let i = 0; i < n; i++) e += x[i] * x[i];
  if (Math.sqrt(e / n) < 0.002) return null;
  const minLag = Math.floor(fs / fMax), maxLag = Math.min(Math.floor(fs / fMin), n >> 1);
  const nsdf = new Float32Array(maxLag + 2);
  let max = 0;
  for (let lag = minLag; lag <= maxLag; lag++) {
    let ac = 0, m = 0;
    for (let i = 0; i < n - lag; i++) { const a = x[i], b = x[i + lag]; ac += a * b; m += a * a + b * b; }
    const v = m > 0 ? (2 * ac) / m : 0;
    nsdf[lag] = v;
    if (v > max) max = v;
  }
  if (max < 0.6) return null;
  const umbral = 0.88 * max;
  let lag = minLag;
  while (lag < maxLag && nsdf[lag] < umbral) lag++;
  while (lag < maxLag && nsdf[lag + 1] > nsdf[lag]) lag++;
  const y0 = nsdf[lag - 1] ?? nsdf[lag], y1 = nsdf[lag], y2 = nsdf[lag + 1] ?? nsdf[lag];
  const den = y0 - 2 * y1 + y2;
  const d = Math.abs(den) > 1e-9 ? (0.5 * (y0 - y2)) / den : 0;
  return { hz: fs / (lag + d), claridad: max };
}

/**
 * Segmenta un flujo de cuadros en notas.
 * Cada cuadro: { t (s), rms, hz|null, claridad }. Emite notas { t, midi, cents, legato }.
 * - Nota nueva al subir el volumen de golpe (púa) o al cambiar de altura de forma estable (ligados, deslizados).
 */
export class Segmentador {
  constructor({ puerta = 0.006, alNota = () => {}, alGolpe = () => {} } = {}) {
    this.puerta = puerta;
    this.alNota = alNota;
    this.alGolpe = alGolpe;     // cada púa o rasgueo, tenga altura clara o no (para el ritmo y los acordes)
    this.reset();
  }
  reset() {
    this.activa = false;
    this.midiActual = null;
    this.esperando = null;       // golpe de púa a la espera de una altura estable
    this.historiaRms = [];
    this.estables = [];
    this.silencio = 0;
    this.tUltimoGolpe = -1;
  }
  cuadro({ t, rms, hz, claridad }) {
    const previos = this.historiaRms.slice(-4);
    const minReciente = previos.length ? Math.min(...previos) : 0;
    this.historiaRms.push(rms);
    if (this.historiaRms.length > 8) this.historiaRms.shift();

    // Fin de nota por silencio
    if (rms < this.puerta) {
      if (++this.silencio >= 3) { this.activa = false; this.midiActual = null; this.esperando = null; }
    } else this.silencio = 0;

    // Golpe de púa: el volumen salta respecto a lo reciente (y no justo después de otro)
    const golpe = rms > this.puerta && rms > 2 * Math.max(minReciente, this.puerta * 0.3) && t - this.tUltimoGolpe > 0.06;
    if (golpe) {
      this.alGolpe({ t, rms });
      this.esperando = { t, cuadros: 0 };
      this.tUltimoGolpe = t;
      this.activa = true;
      this.estables = [];
    }

    const midiF = hz && claridad > 0.75 ? hzAMidi(hz) : null;
    if (midiF !== null) { this.estables.push(midiF); if (this.estables.length > 3) this.estables.shift(); }
    else this.estables = [];
    const rango = (v) => Math.max(...v) - Math.min(...v);
    const ultimos2 = this.estables.slice(-2);
    const midiEstable = ultimos2.length === 2 && rango(ultimos2) < 0.4 ? (ultimos2[0] + ultimos2[1]) / 2 : null;

    if (this.esperando) {
      this.esperando.cuadros++;
      if (midiEstable !== null) { this.emitir(this.esperando.t, midiEstable, false); this.esperando = null; }
      else if (this.esperando.cuadros > 12) this.esperando = null;   // golpe sin nota clara (ruido)
      return;
    }

    // Cambio de altura sin golpe (ligado, deslizado): 3 cuadros estables y al menos 0,8 semitonos de diferencia
    if (this.activa && this.midiActual !== null && this.estables.length === 3 && rango(this.estables) < 0.4) {
      const m = this.estables.reduce((a, b) => a + b) / 3;
      if (Math.abs(m - this.midiActual) >= 0.8) this.emitir(t, m, true);
    }
  }
  emitir(t, midiF, legato) {
    const midi = Math.round(midiF);
    this.midiActual = midiF;
    this.alNota({ t, midi, cents: Math.round((midiF - midi) * 100), legato });
  }
}

// ---------- Acordes por croma ----------

/** FFT radix-2 en sitio (re, im). */
export function fft(re, im) {
  const n = re.length;
  for (let i = 1, j = 0; i < n; i++) {
    let bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) { [re[i], re[j]] = [re[j], re[i]]; [im[i], im[j]] = [im[j], im[i]]; }
  }
  for (let len = 2; len <= n; len <<= 1) {
    const ang = (-2 * Math.PI) / len, wr = Math.cos(ang), wi = Math.sin(ang);
    for (let i = 0; i < n; i += len) {
      let cr = 1, ci = 0;
      for (let k = 0; k < len / 2; k++) {
        const a = i + k, b = a + len / 2;
        const tr = re[b] * cr - im[b] * ci, ti = re[b] * ci + im[b] * cr;
        re[b] = re[a] - tr; im[b] = im[a] - ti; re[a] += tr; im[a] += ti;
        const ncr = cr * wr - ci * wi; ci = cr * wi + ci * wr; cr = ncr;
      }
    }
  }
}

/**
 * Notas que suenan a la vez (estimación de varias alturas): busca la fundamental con más «saliencia»
 * (suma de sus armónicos), la quita del espectro y repite. Devuelve [{midi, peso}] de grave a agudo.
 */
export function notasSimultaneas(x, fs, maxNotas = 6) {
  let n = 1; while (n < x.length) n <<= 1; n = Math.min(n, 16384);
  const re = new Float64Array(n), im = new Float64Array(n);
  const largo = Math.min(n, x.length);
  for (let i = 0; i < largo; i++) re[i] = x[i] * (0.5 - 0.5 * Math.cos((2 * Math.PI * i) / (largo - 1)));
  fft(re, im);
  const mag = new Float64Array(n / 2);
  for (let k = 0; k < n / 2; k++) mag[k] = Math.hypot(re[k], im[k]);
  const binDe = (f) => (f * n) / fs;
  const pico = (f) => {                       // máximo cerca de f (±1,5 %)
    const a = Math.max(1, Math.floor(binDe(f * 0.985))), b = Math.min(n / 2 - 1, Math.ceil(binDe(f * 1.015)));
    let m = 0, km = a;
    for (let k = a; k <= b; k++) if (mag[k] > m) { m = mag[k]; km = k; }
    return { m, km };
  };
  const saliencia = (midi) => {
    const f0 = midiAHz(midi);
    let s = 0;
    for (let h = 1; h <= 6; h++) { if (f0 * h > fs / 2.2) break; s += pico(f0 * h).m / Math.sqrt(h); }
    return s;
  };
  const notas = [];
  let primera = 0;
  for (let vuelta = 0; vuelta < maxNotas; vuelta++) {
    let mejor = null;
    for (let midi = 38; midi <= 84; midi++) {
      const s = saliencia(midi);
      if (!mejor || s > mejor.s) mejor = { midi, s };
    }
    if (!mejor || (vuelta > 0 && mejor.s < 0.18 * primera)) break;
    if (vuelta === 0) primera = mejor.s;
    notas.push({ midi: mejor.midi, peso: mejor.s });
    // Quitar sus armónicos del espectro
    const f0 = midiAHz(mejor.midi);
    for (let h = 1; h <= 8; h++) {
      const a = Math.max(1, Math.floor(binDe(f0 * h * 0.98))), b = Math.min(n / 2 - 1, Math.ceil(binDe(f0 * h * 1.02)));
      for (let k = a; k <= b; k++) mag[k] *= 0.15;
    }
  }
  return notas.sort((a, b) => a.midi - b.midi);
}

/** Croma (12 valores, suma 1) de un trozo de audio, a partir de las notas que suenan. Lleva .bajo (la más grave) y .notas. */
export function croma(x, fs) {
  const notas = notasSimultaneas(x, fs);
  const c = new Array(12).fill(0);
  notas.forEach((nt) => { c[((nt.midi % 12) + 12) % 12] += nt.peso; });
  const s = c.reduce((a, b) => a + b, 0) || 1;
  const salida = c.map((v) => v / s);
  salida.bajo = new Array(12).fill(0);
  if (notas.length) salida.bajo[((notas[0].midi % 12) + 12) % 12] = 1;
  salida.notas = notas;
  return salida;
}

export const CALIDADES = {
  mayor: [0, 4, 7], menor: [0, 3, 7], '7': [0, 4, 7, 10], m7: [0, 3, 7, 10], maj7: [0, 4, 7, 11], quinta: [0, 7],
};

/** Mejor acorde para un croma: {raiz, calidad, nombre, parecido}. Solo entre las calidades dadas. */
export function reconocerAcorde(c, calidades = ['mayor', 'menor']) {
  let mejor = null;
  for (const cal of calidades) {
    const iv = CALIDADES[cal];
    for (let r = 0; r < 12; r++) {
      const plantilla = new Array(12).fill(0);
      iv.forEach((x, k) => { plantilla[(r + x) % 12] = k === 0 ? 1.2 : 1; });
      const norma = Math.hypot(...plantilla), normaC = Math.hypot(...c) || 1;
      // Parecido con la plantilla + un empujón si la nota más grave es la raíz (como suele pasar en la guitarra)
      const parecido = plantilla.reduce((a, p, i) => a + p * c[i], 0) / (norma * normaC) + 0.08 * (c.bajo?.[r] ?? 0);
      if (!mejor || parecido > mejor.parecido) mejor = { raiz: r, calidad: cal, parecido };
    }
  }
  return { ...mejor, nombre: nombreAcorde(mejor.raiz, mejor.calidad) };
}

export const nombreAcorde = (raiz, calidad) =>
  NOMBRES[raiz] + ({ mayor: '', menor: ' menor', '7': '7', m7: ' menor 7', maj7: ' maj7', quinta: '5' }[calidad] ?? '');

/** Tab ASCII de 6 líneas → notas en orden {midi, cuerda, traste, col}. Las que van a la vez (misma columna) se agrupan. */
export function notasDeTab(lineas) {
  const notas = [];
  lineas.forEach((l, i) => {
    const cuerda = i + 1;                       // e = 1.ª … E = 6.ª
    const cuerpo = l.slice(2);
    for (let j = 0; j < cuerpo.length; j++) {
      if (!/\d/.test(cuerpo[j])) continue;
      let t = cuerpo[j];
      while (/\d/.test(cuerpo[j + 1] ?? '')) t += cuerpo[++j];
      const traste = Number(t);
      notas.push({ midi: CUERDAS_AIRE[cuerda] + traste, cuerda, traste, col: j - t.length + 1 });
    }
  });
  return notas.sort((a, b) => a.col - b.col || a.cuerda - b.cuerda);
}

/**
 * Convierte el audio que llega a trozos en cuadros cada 512 muestras (~10,7 ms a 48 kHz):
 * volumen, altura (sobre una ventana de 2048 diezmada a la mitad) y aviso al segmentador.
 */
export class Analizador {
  constructor(fs, { alCuadro = () => {}, alNota = () => {}, alGolpe = () => {}, puerta } = {}) {
    this.fs = fs;
    this.alCuadro = alCuadro;
    this.segmentador = new Segmentador({ puerta, alNota, alGolpe });
    this.tam = 32768;                                  // anillo (~0,7 s) para croma y ventanas
    this.anillo = new Float32Array(this.tam);
    this.pos = 0;            // muestras totales escritas
    this.pendiente = 0;      // muestras desde el último cuadro
    this.ventana = new Float32Array(2048);
    this.diezmada = new Float32Array(1024);
  }
  /** chunk: Float32Array mono; t0: tiempo (s) de su primera muestra. */
  empujar(chunk, t0) {
    for (let i = 0; i < chunk.length; i++) {
      this.anillo[this.pos % this.tam] = chunk[i];
      this.pos++;
      if (++this.pendiente >= 512) {
        this.pendiente = 0;
        this.analizar(t0 + (i + 1) / this.fs);
      }
    }
  }
  ultimas(n, destino = new Float32Array(n)) {
    for (let i = 0; i < n; i++) destino[i] = this.anillo[(this.pos - n + i + this.tam * 4) % this.tam];
    return destino;
  }
  analizar(t) {
    const v = this.ultimas(2048, this.ventana);
    let e = 0;
    for (let i = 1536; i < 2048; i++) e += v[i] * v[i];
    const rms = Math.sqrt(e / 512);
    for (let i = 0; i < 1024; i++) this.diezmada[i] = 0.5 * (v[2 * i] + v[2 * i + 1]);
    const a = rms > this.segmentador.puerta * 0.7 ? detectarAltura(this.diezmada, this.fs / 2) : null;
    // La ventana de altura está centrada ~21 ms antes del final; el volumen mira los últimos 10 ms.
    const cuadro = { t, rms, hz: a?.hz ?? null, claridad: a?.claridad ?? 0 };
    this.segmentador.cuadro(cuadro);
    this.alCuadro(cuadro);
  }
}
