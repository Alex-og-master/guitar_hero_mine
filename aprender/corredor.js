// Muestra un problema, escucha la guitarra y lo corrige. Se usa en «Problemas» y dentro de las clases.
import { dibujarTab, dibujarAcorde, dibujarMastil } from './dibujo.js';
import { Comprobador, preparar, nombreCompleto } from './comprobar.js';
import { croma, reconocerAcorde, notasDeTab, hzAMidi, CUERDAS_AIRE } from './analisis.js';
import { tocar } from './sinte.js';
import { TEMAS } from './problemas.js';
import { Metronomo } from './metronomo.js';

const crear = (tag, clase, texto) => { const e = document.createElement(tag); if (clase) e.className = clase; if (texto != null) e.textContent = texto; return e; };
const boton = (texto, alClic, clase) => { const b = crear('button', clase, texto); b.onclick = alClic; return b; };

export class Corredor {
  /**
   * @param {HTMLElement} contenedor
   * @param {object} problema
   * @param {{ escucha, progreso, alResultado: (res, primero) => void, alSiguiente?: () => void, textoSiguiente?: string }} op
   */
  constructor(contenedor, problema, op) {
    this.c = contenedor;
    this.p = preparar(problema);
    this.op = op;
    this.primero = true;          // solo el primer intento cuenta para la puntuación
    this.quitar = [];
  }

  montar() {
    const p = this.p;
    this.c.innerHTML = '';
    const tarjeta = crear('section', 'problema');
    const cab = crear('div', 'problema-cabeza');
    cab.append(crear('span', 'etq tipo', TEMAS[p.tema] ?? p.tema), crear('span', 'etq', `nivel ${p.dificultad}`));
    if (p.sonido) cab.append(crear('span', 'etq', `Ampli: ${p.sonido}`));
    tarjeta.append(cab, crear('h2', null, p.titulo), crear('p', 'enunciado', p.enunciado));

    this.visual = crear('div', 'visual');
    tarjeta.append(this.visual);
    this.pintarVisual(false);

    this.acciones = crear('div', 'acciones');
    tarjeta.append(this.acciones);

    this.vivo = crear('div', 'vivo');
    this.nivel = crear('div', 'nivel'); this.nivel.append(crear('div', 'nivel-barra'));
    this.oidas = crear('div', 'oidas');
    this.estado = crear('div', 'estado-escucha');
    this.vivo.append(this.nivel, this.estado, this.oidas);
    tarjeta.append(this.vivo);

    this.resultado = crear('div', 'resultado');
    tarjeta.append(this.resultado);
    this.c.append(tarjeta);

    this.pintarAcciones();
    this.empezar();
  }

  pintarVisual(resuelto) {
    const p = this.p, v = this.visual;
    v.innerHTML = '';
    if (p.tipo === 'nota') {
      const marcas = resuelto && p.objetivo.traste != null
        ? [{ cuerda: p.objetivo.cuerda, traste: p.objetivo.traste, texto: nombreCompleto(p.midis[0]) }] : [];
      v.append(dibujarMastil({ resaltar: p.objetivo.cuerda ?? null, marcas }));
    }
    if (p.tipo === 'secuencia' || p.tipo === 'bend') v.append(dibujarTab(p.tab));
    if (p.tipo === 'oido') {
      if (resuelto) v.append(crear('p', 'solucion', 'Eran: ' + p.midis.map(nombreCompleto).join(' – ')));
      else v.append(crear('p', 'pista-suave', 'Pulsa «Escuchar» las veces que quieras.'));
    }
    if (p.tipo === 'acorde') {
      if (p.mostrar === 'diagrama' || resuelto) v.append(dibujarAcorde({ nombre: `${p.objetivo.raiz}${p.objetivo.calidad === 'menor' ? ' menor' : ''}`, trastes: p.objetivo.trastes, cejilla: p.objetivo.cejilla }));
      else v.append(crear('p', 'pista-suave', 'Pulsa «Escuchar» para oír el acorde.'));
    }
    if (p.tipo === 'ritmo') {
      this.casillas = [];
      const fila = crear('div', 'patron-ritmo');
      const silabas = ['1', 'y', '2', 'y', '3', 'y', '4', 'y'];
      p.patron.split(/\s+/).forEach((s, k) => {
        const casilla = crear('div', 'casilla' + (s === 'x' ? ' toca' : ''));
        casilla.append(crear('b', null, s === 'x' ? '●' : '·'), crear('small', null, silabas[k]));
        fila.append(casilla);
        this.casillas.push(casilla);
      });
      v.append(fila, crear('p', 'pista-suave', `${p.bpm} bpm · ${p.compases ?? 2} compases · 4 clics de entrada`));
    }
    if (this.p.tipo === 'bend') {
      this.medidorBend = crear('div', 'medidor-bend');
      this.medidorBend.innerHTML = '<div class="mb-escala"><span>0</span><span>½ tono</span><span>1 tono</span><span>1½</span></div><div class="mb-pista"><div class="mb-objetivo"></div><div class="mb-aguja"></div></div>';
      v.append(this.medidorBend);
      const pos = (semis) => `${(semis / 3) * 100}%`;
      this.medidorBend.querySelector('.mb-objetivo').style.left = pos(this.p.objetivo.semitonos);
      this.posBend = pos;
    }
  }

  pintarAcciones() {
    const p = this.p, a = this.acciones;
    a.innerHTML = '';
    if (p.tipo === 'oido' || (p.tipo === 'acorde' && p.mostrar === 'oido')) {
      a.append(boton('▶ Escuchar', async () => {
        const ctx = await this.op.escucha.contexto();
        tocar(ctx, p.tipo === 'acorde' ? midisDeAcorde(p.objetivo.trastes) : p.midis, { junto: p.tipo === 'acorde', paso: 0.55 });
      }, 'principal'));
    }
    if (p.tipo === 'ritmo') {
      this.botonRitmo = boton('▶ Empezar', () => this.tocarRitmo(), 'principal');
      a.append(this.botonRitmo);
    }
    if (p.tipo === 'secuencia' || p.tipo === 'bend') {
      a.append(boton('🔊 Oír cómo suena', async () => {
        const ctx = await this.op.escucha.contexto();
        const midis = p.tipo === 'bend' ? [p.midis[0], p.midis[0] + p.objetivo.semitonos] : notasDeTab(p.tab).map((n) => n.midi);
        tocar(ctx, midis, { paso: 0.42 });
      }));
    }
    if (p.tipo === 'secuencia' && p.bpm) {
      this.metro = new Metronomo({ bpm: p.bpm, subdivision: (p.notas_por_tiempo ?? 1) === 2 ? 'corcheas' : 'negras' });
      const b = boton(`▶ Metrónomo ${p.bpm} bpm`, () => {
        if (this.metro.sonando) { this.metro.parar(); b.textContent = `▶ Metrónomo ${p.bpm} bpm`; b.classList.remove('on'); }
        else { this.metro.empezar(); b.textContent = '■ Parar metrónomo'; b.classList.add('on'); }
      });
      a.append(b);
    }
    if (p.pista) a.append(boton('💡 Pista', (e) => { e.target.replaceWith(crear('div', 'pista', p.pista)); }));
  }

  empezar() {
    this.quitarOyentes();
    const e = this.op.escucha;
    this.comp = new Comprobador(this.p, { latencia: this.op.progreso.latencia ?? 0 });
    this.oidas.innerHTML = '';
    this.resultado.innerHTML = '';
    this.resultado.className = 'resultado';
    this.estado.textContent = e.conectada ? (this.p.tipo === 'ritmo' ? 'Pulsa «Empezar» cuando estés listo.' : 'Escuchando… toca cuando quieras.')
                                          : 'Conecta la guitarra arriba para que pueda escucharte.';
    if (!e.conectada) return;

    this.quitar.push(e.on('cuadro', (c) => {
      this.nivel.firstChild.style.width = `${Math.min(100, Math.max(0, (20 * Math.log10(c.rms + 1e-9) + 60) / 60 * 100))}%`;
      if (this.p.tipo === 'bend' && c.hz && c.claridad > 0.75 && this.medidorBend && this.comp.bend.activo) {
        const semis = Math.max(0, Math.min(3, hzAMidi(c.hz) - this.p.midis[0]));
        this.medidorBend.querySelector('.mb-aguja').style.left = this.posBend(semis);
      }
      this.decidir(this.comp.cuadro(c));
    }));
    this.quitar.push(e.on('nota', (n) => {
      if (this.p.tipo === 'ritmo' || this.p.tipo === 'acorde' || this.comp.resultado) return;
      const chip = crear('span', 'chip', nombreCompleto(n.midi));
      this.oidas.append(chip);
      const r = this.comp.nota(n);
      if (r && !r.bien) chip.classList.add('mal'); else chip.classList.add('bien');
      this.decidir(r);
    }));
    this.quitar.push(e.on('golpe', (g) => {
      if (this.comp.resultado) return;
      if (this.p.tipo === 'ritmo') { this.comp.golpe(g); return; }
      if (this.p.tipo === 'acorde') {
        clearTimeout(this.esperaAcorde);
        this.esperaAcorde = setTimeout(() => {
          const c = croma(e.ultimas(8192), e.sampleRate);
          const a = reconocerAcorde(c, ['mayor', 'menor']);
          this.oidas.append(crear('span', 'chip', a.nombre));
          this.decidir(this.comp.acorde(a));
        }, 180);
      }
    }));
  }

  async tocarRitmo() {
    const p = this.p, e = this.op.escucha;
    if (!e.conectada) return;
    this.empezar();
    this.botonRitmo.disabled = true;
    this.estado.textContent = 'Entrada: 1, 2, 3, 4…';
    const ctx = await e.contexto();
    const beat = 60 / p.bpm, corchea = beat / 2;
    const t0 = ctx.currentTime + 0.3;
    const pat = p.patron.split(/\s+/);
    const compases = p.compases ?? 2;
    const total = 4 + compases * 4;                       // tiempos: 4 de entrada + los compases
    for (let b = 0; b < total; b++) clic(ctx, t0 + b * beat, b % 4 === 0 ? 1600 : 1100, b < 4 ? 0.45 : 0.3);
    const inicio = t0 + 4 * beat;
    const esperados = [];
    for (let m = 0; m < compases; m++) pat.forEach((s, k) => { if (s === 'x') esperados.push(inicio + m * 4 * beat + k * corchea); });
    // Luz que recorre las casillas
    const fin = inicio + compases * 4 * beat;
    const animar = () => {
      const t = ctx.currentTime;
      if (t > fin + 0.3) return;
      if (t >= inicio) {
        const k = Math.floor((t - inicio) / corchea) % 8;
        this.casillas.forEach((c, i) => c.classList.toggle('ahora', i === k));
        this.estado.textContent = `Compás ${Math.min(compases, Math.floor((t - inicio) / (4 * beat)) + 1)} de ${compases}`;
      }
      requestAnimationFrame(animar);
    };
    requestAnimationFrame(animar);
    setTimeout(() => {
      this.casillas.forEach((c) => c.classList.remove('ahora'));
      this.botonRitmo.disabled = false;
      this.decidir(this.comp.cerrarRitmo(esperados));
    }, (fin - ctx.currentTime + 0.35) * 1000);
  }

  decidir(r) {
    if (!r || this.mostrado === this.comp) return;
    this.mostrado = this.comp;
    const cambio = this.op.alResultado?.(r, this.primero);
    this.primero = false;
    this.estado.textContent = '';
    this.resultado.className = 'resultado ' + (r.bien ? 'bien' : 'mal');
    this.resultado.innerHTML = '';
    const linea = crear('div', 'resultado-texto', (r.bien ? '✔ ' : '✘ ') + r.mensaje);
    if (typeof cambio === 'number') linea.append(crear('span', 'cambio ' + (cambio >= 0 ? 'sube' : 'baja'), `${cambio >= 0 ? '+' : ''}${cambio}`));
    this.resultado.append(linea);
    if (r.detalle?.errores) this.resultado.append(pintarErroresRitmo(r.detalle.errores));
    if (r.bien && this.p.explicacion) this.resultado.append(crear('p', 'explicacion', this.p.explicacion));
    const botones = crear('div', 'acciones');
    if (!r.bien) {
      botones.append(boton('↺ Otra vez', () => { this.pintarVisual(false); this.empezar(); }));
      botones.append(boton('Ver solución', () => this.pintarVisual(true)));
    } else this.pintarVisual(true);
    if (this.op.alSiguiente && (r.bien || !this.op.soloSiguienteSiBien))
      botones.append(boton(this.op.textoSiguiente ?? 'Siguiente →', () => this.op.alSiguiente(), 'principal'));
    this.resultado.append(botones);
  }

  quitarOyentes() { this.quitar.forEach((f) => f()); this.quitar = []; clearTimeout(this.esperaAcorde); }
  destruir() { this.quitarOyentes(); this.metro?.parar(); }
}

function clic(ctx, t, f, vol) {
  const o = ctx.createOscillator(), g = ctx.createGain();
  o.frequency.value = f;
  g.gain.setValueAtTime(0, t); g.gain.linearRampToValueAtTime(vol, t + 0.001); g.gain.exponentialRampToValueAtTime(0.0001, t + 0.05);
  o.connect(g).connect(ctx.destination); o.start(t); o.stop(t + 0.06);
}

function midisDeAcorde(trastes) {
  const partes = trastes.includes('-') ? trastes.split('-') : [...trastes];
  return partes.map((v, i) => (v === 'x' ? null : CUERDAS_AIRE[6 - i] + Number(v))).filter((m) => m !== null);
}

function pintarErroresRitmo(errores) {
  const fila = crear('div', 'errores-ritmo');
  errores.forEach((e) => {
    const s = crear('span', 'punto-ritmo');
    if (e === null) { s.classList.add('falta'); s.title = 'Faltó'; }
    else {
      const ms = Math.round(e * 1000);
      s.style.setProperty('--desvio', `${Math.max(-1, Math.min(1, e / 0.12)) * 14}px`);
      s.classList.add(Math.abs(ms) <= 40 ? 'justo' : 'lejos');
      s.title = `${ms > 0 ? '+' : ''}${ms} ms`;
    }
    fila.append(s);
  });
  return fila;
}
