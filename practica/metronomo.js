// Metrónomo con Web Audio: programa los clics por adelantado para que vayan exactos aunque la página esté ocupada.
// 4/4, acento en el 1, subdivisiones más suaves.

const PASOS = { negras: 1, corcheas: 2, tresillos: 3, semicorcheas: 4 };
let ctx = null;

export class Metronomo {
  constructor({ bpm = 70, subdivision = 'negras', alPulso = () => {} } = {}) {
    this.bpm = bpm;
    this.subdivision = subdivision;
    this.alPulso = alPulso;
    this.sonando = false;
  }

  empezar() {
    ctx ??= new AudioContext({ latencyHint: 'interactive' });
    ctx.resume();
    this.sonando = true;
    this.paso = 0;
    this.siguiente = ctx.currentTime + 0.08;
    this.reloj = setInterval(() => this.programar(), 25);
  }

  parar() {
    this.sonando = false;
    clearInterval(this.reloj);
  }

  programar() {
    const porTiempo = PASOS[this.subdivision] ?? 1;
    const dur = 60 / this.bpm / porTiempo;
    while (this.siguiente < ctx.currentTime + 0.12) {
      const tiempo = Math.floor(this.paso / porTiempo) % 4;
      const esTiempo = this.paso % porTiempo === 0;
      this.clic(this.siguiente, esTiempo ? (tiempo === 0 ? 'acento' : 'tiempo') : 'sub');
      if (esTiempo) {
        const retraso = Math.max(0, (this.siguiente - ctx.currentTime) * 1000);
        setTimeout(() => this.sonando && this.alPulso(tiempo), retraso);
      }
      this.siguiente += dur;
      this.paso++;
    }
  }

  clic(t, tipo) {
    const osc = ctx.createOscillator();
    const g = ctx.createGain();
    osc.frequency.value = tipo === 'acento' ? 1760 : tipo === 'tiempo' ? 1175 : 880;
    const vol = tipo === 'acento' ? 0.5 : tipo === 'tiempo' ? 0.32 : 0.12;
    g.gain.setValueAtTime(0, t);
    g.gain.linearRampToValueAtTime(vol, t + 0.001);
    g.gain.exponentialRampToValueAtTime(0.0001, t + 0.05);
    osc.connect(g).connect(ctx.destination);
    osc.start(t);
    osc.stop(t + 0.06);
  }
}
