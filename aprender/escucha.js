// Escucha la guitarra por la Scarlett (o cualquier entrada) y alimenta al Analizador.
// La captura va en un AudioWorklet para que no se pierdan muestras y el tiempo coincida con el del metrónomo.

import { pedirPermiso, listarEntradas, abrirEntrada } from '../src/nucleo/entrada.js';
import { Analizador } from './analisis.js';

const CODIGO_WORKLET = `
class Captura extends AudioWorkletProcessor {
  constructor() { super(); this.buf = new Float32Array(512); this.n = 0; this.inicio = 0; }
  process(entradas) {
    const x = entradas[0][0];
    if (!x) return true;
    for (let i = 0; i < x.length; i++) {
      if (this.n === 0) this.inicio = currentFrame + i;
      this.buf[this.n++] = x[i];
      if (this.n === 512) { this.port.postMessage({ inicio: this.inicio, datos: this.buf.slice() }); this.n = 0; }
    }
    return true;
  }
}
registerProcessor('captura-guitarra', Captura);`;

export class Escucha {
  constructor() {
    this.ctx = null;
    this.entrada = null;
    this.oyentes = { nota: new Set(), golpe: new Set(), cuadro: new Set() };
  }

  get conectada() { return !!this.entrada; }

  on(tipo, fn) { this.oyentes[tipo].add(fn); return () => this.oyentes[tipo].delete(fn); }
  emitir(tipo, x) { for (const fn of this.oyentes[tipo]) fn(x); }

  async contexto() {
    this.ctx ??= new AudioContext({ latencyHint: 'interactive' });
    await this.ctx.resume();
    return this.ctx;
  }

  async dispositivos() {
    await pedirPermiso();
    return listarEntradas();
  }

  /** Abre la entrada (por defecto la Scarlett si se encuentra) en el canal indicado. */
  async conectar({ deviceId, canal = 'izquierdo' } = {}) {
    const ctx = await this.contexto();
    if (!this.workletListo) {
      const url = URL.createObjectURL(new Blob([CODIGO_WORKLET], { type: 'application/javascript' }));
      await ctx.audioWorklet.addModule(url);
      this.workletListo = true;
    }
    this.desconectar();
    this.entrada = await abrirEntrada(ctx, { deviceId, canal });
    this.analizador = new Analizador(ctx.sampleRate, {
      alNota: (n) => this.emitir('nota', n),
      alGolpe: (g) => this.emitir('golpe', g),
      alCuadro: (c) => this.emitir('cuadro', c),
    });
    this.nodo = new AudioWorkletNode(ctx, 'captura-guitarra', { numberOfInputs: 1, numberOfOutputs: 0 });
    this.nodo.port.onmessage = ({ data }) => this.analizador.empujar(data.datos, data.inicio / ctx.sampleRate);
    this.entrada.salida.connect(this.nodo);
    return this.entrada;
  }

  desconectar() {
    if (this.nodo) { this.nodo.port.onmessage = null; this.nodo.disconnect(); this.nodo = null; }
    if (this.entrada) { this.entrada.cerrar(); this.entrada = null; }
  }

  /** Últimas n muestras (para reconocer acordes). */
  ultimas(n) { return this.analizador?.ultimas(n); }
  get sampleRate() { return this.ctx?.sampleRate ?? 48000; }
}
