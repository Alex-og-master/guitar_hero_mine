// Corrección de cada tipo de problema a partir de lo que se oye.
// Un Comprobador recibe notas, golpes, cuadros y acordes, y en cuanto puede decidir devuelve
// { bien: true|false, mensaje, detalle } (o null si aún está escuchando).

import { CUERDAS_AIRE, NOMBRES, nombreNota, octava, notasDeTab, hzAMidi } from './analisis.js';

export const nombreCompleto = (m) => `${nombreNota(m)}${octava(m)}`;
const indiceNombre = (n) => NOMBRES.indexOf(n.replace('#', '♯'));

/** Completa un problema con lo que hace falta para corregirlo (notas esperadas, etc.). */
export function preparar(p) {
  const q = { ...p };
  if (p.tipo === 'nota') {
    const o = p.objetivo;
    if (o.cuerda && o.traste != null) q.midis = [CUERDAS_AIRE[o.cuerda] + o.traste];
    else if (o.cuerda && o.nota) {
      const pc = indiceNombre(o.nota);
      const t = [...Array(13).keys()].find((tr) => (CUERDAS_AIRE[o.cuerda] + tr) % 12 === pc);
      q.midis = [CUERDAS_AIRE[o.cuerda] + t];
      q.objetivo = { ...o, traste: t };
    } else q.claseNota = indiceNombre(o.nota);             // cualquier octava
  }
  if (p.tipo === 'secuencia' || p.tipo === 'oido') {
    q.midis = p.notas ?? notasDeTab(p.tab).map((n) => n.midi);
  }
  if (p.tipo === 'bend') q.midis = [CUERDAS_AIRE[p.objetivo.cuerda] + p.objetivo.traste];
  return q;
}

export class Comprobador {
  constructor(problema, { latencia = 0 } = {}) {
    this.p = preparar(problema);
    this.latencia = latencia;
    this.oidas = [];          // notas oídas en orden
    this.resultado = null;
    this.bend = { activo: false, max: -Infinity, enObjetivo: 0, inicio: null };
    this.golpes = [];
  }

  /** Nota detectada { t, midi, cents, legato }. */
  nota(n) {
    if (this.resultado) return this.resultado;
    const p = this.p;
    this.oidas.push(n);
    if (p.tipo === 'nota') {
      const vale = p.midis ? p.midis.includes(n.midi) : ((n.midi % 12) + 12) % 12 === p.claseNota;
      if (vale) return this.fin(true, `¡Bien! Eso es un ${nombreCompleto(n.midi)}.`);
      const pista = p.midis && ((n.midi % 12) === (p.midis[0] % 12))
        ? ' Es la nota correcta, pero en otra octava: mira la cuerda.' : '';
      return this.fin(false, `Has tocado ${nombreCompleto(n.midi)}.${pista}`);
    }
    if (p.tipo === 'secuencia' || p.tipo === 'oido') {
      const i = this.oidas.length - 1;
      const esperada = p.midis[i];
      const igual = p.octavaLibre ? (n.midi - esperada) % 12 === 0 : n.midi === esperada;
      if (!igual) {
        // Un deslizado deja notas de paso (llegan como ligado): se ignoran
        if (n.legato) { this.oidas.pop(); return null; }
        return this.fin(false, `La nota ${i + 1} tenía que ser ${nombreCompleto(esperada)} y ha sonado ${nombreCompleto(n.midi)}.`,
                        { fallo: i });
      }
      if (this.oidas.length === p.midis.length) {
        if (p.bpm_minimo && this.oidas.length > 1) {
          const dur = this.oidas.at(-1).t - this.oidas[0].t;
          const ppm = ((this.oidas.length - 1) / dur) * 60 / (p.notas_por_tiempo ?? 1);
          if (ppm < p.bpm_minimo * 0.9)
            return this.fin(false, `Todas las notas bien, pero a unos ${Math.round(ppm)} bpm; el reto pide ${p.bpm_minimo}.`);
        }
        return this.fin(true, p.tipo === 'oido' ? '¡Bien sacada de oído!' : '¡Frase limpia, todas las notas bien!');
      }
      return null;
    }
    if (p.tipo === 'bend' && !this.bend.activo) {
      if (Math.abs(n.midi - p.midis[0]) <= 0) { this.bend = { activo: true, max: n.midi, enObjetivo: 0, inicio: n.t }; return null; }
      return this.fin(false, `Para el bend, empieza en ${nombreCompleto(p.midis[0])} (cuerda ${p.objetivo.cuerda}, traste ${p.objetivo.traste}); ha sonado ${nombreCompleto(n.midi)}.`);
    }
    return null;
  }

  /** Cuadro de análisis { t, rms, hz, claridad } — para los bends. */
  cuadro(c) {
    if (this.resultado || this.p.tipo !== 'bend' || !this.bend.activo) return this.resultado;
    const objetivo = this.p.midis[0] + this.p.objetivo.semitonos;
    if (c.hz && c.claridad > 0.75) {
      const m = hzAMidi(c.hz);
      this.bend.max = Math.max(this.bend.max, m);
      this.bend.ultima = m;
      if (Math.abs(m - objetivo) <= 0.3) this.bend.enObjetivo++;
      else this.bend.enObjetivo = 0;
      if (this.bend.enObjetivo >= 14)                          // ~150 ms aguantando en la nota
        return this.fin(true, `¡Bend afinado! Llegas a ${nombreCompleto(objetivo)} y lo aguantas.`);
      if (m > objetivo + 0.6 && c.t - this.bend.inicio > 0.2)
        return this.fin(false, `Te has pasado: has llegado a ${Math.round((m - this.p.midis[0]) * 100)} cents y eran ${this.p.objetivo.semitonos * 100}.`);
    }
    if (c.rms < 0.004 && c.t - this.bend.inicio > 0.3) {
      const falta = Math.round((objetivo - this.bend.max) * 100);
      return this.fin(false, falta > 0 ? `Te has quedado corto: te faltaron unos ${falta} cents para llegar a ${nombreCompleto(objetivo)}.`
                                       : 'Has llegado pero sin aguantar: sujeta el bend un momento arriba.');
    }
    return null;
  }

  /** Golpe de púa o rasgueo { t } — para el ritmo. */
  golpe(g) {
    if (this.resultado) return this.resultado;
    this.golpes.push(g.t - this.latencia);
    return null;
  }

  /** Acorde reconocido { raiz, calidad, nombre } tras un rasgueo. */
  acorde(a) {
    if (this.resultado || this.p.tipo !== 'acorde') return this.resultado;
    const o = this.p.objetivo;
    if (a.raiz === indiceNombre(o.raiz) && a.calidad === o.calidad)
      return this.fin(true, `¡Eso es un ${a.nombre}!`);
    return this.fin(false, `Ha sonado más bien a ${a.nombre}. Toca cuerda a cuerda para ver cuál no suena bien.`);
  }

  /** Ritmo: al terminar el patrón se comparan los golpes con los tiempos esperados (en segundos). */
  cerrarRitmo(esperados, { tolerancia = 0.065 } = {}) {
    if (this.resultado) return this.resultado;
    const usados = new Set();
    const errores = [];
    for (const t of esperados) {
      let mejor = -1, dMejor = Infinity;
      this.golpes.forEach((g, k) => { const d = Math.abs(g - t); if (!usados.has(k) && d < dMejor) { dMejor = d; mejor = k; } });
      if (mejor < 0 || dMejor > 0.18) { errores.push(null); continue; }
      usados.add(mejor);
      errores.push(this.golpes[mejor] - t);
    }
    const sobran = this.golpes.filter((g, k) => !usados.has(k) && g > esperados[0] - 0.15 && g < esperados.at(-1) + 0.15).length;
    const faltan = errores.filter((e) => e === null).length;
    const buenos = errores.filter((e) => e !== null);
    const media = buenos.reduce((a, b) => a + b, 0) / (buenos.length || 1);
    const mediaAbs = buenos.reduce((a, b) => a + Math.abs(b), 0) / (buenos.length || 1);
    const detalle = { errores, media, mediaAbs, faltan, sobran };
    const tendencia = Math.abs(media) < 0.015 ? 'justo en el pulso' : media < 0 ? `adelantado (${Math.round(-media * 1000)} ms)` : `retrasado (${Math.round(media * 1000)} ms)`;
    if (faltan) return this.fin(false, `Faltaron ${faltan} golpe${faltan > 1 ? 's' : ''}. Vas ${tendencia} de media.`, detalle);
    if (sobran) return this.fin(false, `Sobraron ${sobran} golpe${sobran > 1 ? 's' : ''}: toca solo en las marcas.`, detalle);
    if (mediaAbs > tolerancia) return this.fin(false, `Todos los golpes, pero vas ${tendencia}; desvío medio ${Math.round(mediaAbs * 1000)} ms.`, detalle);
    return this.fin(true, `¡A tiempo! Desvío medio ${Math.round(mediaAbs * 1000)} ms, ${tendencia}.`, detalle);
  }

  fin(bien, mensaje, detalle = {}) {
    this.resultado = { bien, mensaje, detalle };
    return this.resultado;
  }
}
