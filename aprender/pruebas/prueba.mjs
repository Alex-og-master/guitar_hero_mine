// Pruebas del motor de escucha con guitarra sintética: node aprender/pruebas/prueba.mjs
import { Analizador, croma, reconocerAcorde, nombreNota, notasDeTab } from '../analisis.js';
import { Comprobador } from '../comprobar.js';
import { FS, nota, ruido, vacio } from './sintetico.mjs';

let fallos = 0;
const ok = (cond, texto) => { console.log(`${cond ? '  ✔' : '  ✘'} ${texto}`); if (!cond) fallos++; };

function escuchar(audio) {
  const notas = [], cuadros = [];
  const an = new Analizador(FS, { alNota: (n) => notas.push(n), alCuadro: (c) => cuadros.push(c) });
  for (let i = 0; i < audio.length; i += 128) an.empujar(audio.subarray(i, i + 128), i / FS);
  return { notas, cuadros, an };
}
const nombres = (ns) => ns.map((n) => nombreNota(n.midi) + (Math.floor(n.midi / 12) - 1)).join(' ');

console.log('Frase con púa (incluye notas repetidas):');
{
  const midis = [57, 60, 62, 62, 64, 67, 64, 45];   // La3 Do4 Re4 Re4 Mi4 Sol4 Mi4 La2
  const a = vacio(midis.length * 0.4 + 0.5);
  midis.forEach((m, k) => nota(a, 0.2 + k * 0.4, 0.38, m, { semilla: k + 1 }));
  ruido(a);
  const { notas } = escuchar(a);
  ok(notas.map((n) => n.midi).join() === midis.join(), `esperado ${midis.length} notas, oído: ${nombres(notas)}`);
  const desfases = notas.map((n, k) => Math.abs(n.t - (0.2 + k * 0.4)) * 1000);
  ok(Math.max(...desfases) < 30, `inicio de cada nota a menos de 30 ms (peor ${Math.max(...desfases).toFixed(1)} ms)`);
}

console.log('Ligados (sin púa en la segunda nota):');
{
  const a = vacio(1.6);
  nota(a, 0.2, 1.2, (t) => (t < 0.4 ? 57 : t < 0.8 ? 59 : 60), { semilla: 3 });   // La – Si (hammer) – Do (hammer)
  const { notas } = escuchar(a);
  ok(notas.map((n) => n.midi).join() === '57,59,60', `La Si Do ligadas → ${nombres(notas)}`);
  ok(notas.slice(1).every((n) => n.legato), 'las dos últimas se marcan como ligado');
}

console.log('Bend de un tono:');
{
  const a = vacio(1.6);
  nota(a, 0.2, 1.3, (t) => 62 + 2 * Math.min(1, Math.max(0, (t - 0.25) / 0.3)), { semilla: 5 });
  const { cuadros, notas } = escuchar(a);
  const alturas = cuadros.filter((c) => c.hz && c.claridad > 0.75).map((c) => 69 + 12 * Math.log2(c.hz / 440));
  const max = Math.max(...alturas);
  ok(Math.abs(notas[0].midi - 62) < 0.5, `empieza en Re4 (${nombres(notas.slice(0, 1))})`);
  ok(Math.abs(max - 64) < 0.25, `llega a Mi4: máximo ${max.toFixed(2)} (debe ser ~64)`);
}

console.log('Acordes rasgueados (croma):');
{
  const acordes = {
    'Do': [48, 52, 55, 60, 64], 'Sol': [43, 47, 50, 55, 59, 67], 'La menor': [45, 52, 57, 60, 64],
    'Mi': [40, 47, 52, 56, 59, 64], 'Re': [50, 57, 62, 66], 'Mi menor': [40, 47, 52, 55, 59, 64], 'Fa': [41, 48, 53, 57, 60, 65],
  };
  for (const [nombre, midis] of Object.entries(acordes)) {
    const a = vacio(1.2);
    midis.forEach((m, k) => nota(a, 0.1 + k * 0.012, 1.0, m, { amp: 0.12, semilla: k + 11 }));
    ruido(a);
    const c = croma(a.subarray(Math.round(0.25 * FS), Math.round(0.25 * FS) + 8192), FS);
    const r = reconocerAcorde(c);
    ok(r.nombre === nombre, `${nombre} → ${r.nombre} (${r.parecido.toFixed(2)})`);
  }
}

console.log('Tab → notas:');
{
  const tab = ['e|-----0-|', 'B|---1---|', 'G|-------|', 'D|-2-----|', 'A|-------|', 'E|-------|'];
  const ns = notasDeTab(tab);
  ok(ns.map((n) => n.midi).join() === '52,60,64', `Mi3 Do4 Mi4 → ${ns.map((n) => n.midi).join(',')}`);
}

// ---- Comprobador de punta a punta: audio sintético → análisis → corrección ----
function corregir(problema, audio, { latencia = 0, esperados } = {}) {
  const c = new Comprobador(problema, { latencia });
  let res = null;
  const an = new Analizador(FS, {
    alNota: (n) => { res = res ?? c.nota(n); },
    alCuadro: (q) => { res = res ?? c.cuadro(q); },
    alGolpe: (g) => {
      c.golpe(g);
      if (problema.tipo === 'acorde' && !res) {
        // como en la página: 180 ms después del rasgueo, mirar qué acorde suena
        pendiente = g.t + 0.18;
      }
    },
  });
  let pendiente = null;
  for (let i = 0; i < audio.length; i += 128) {
    an.empujar(audio.subarray(i, i + 128), i / FS);
    if (pendiente !== null && i / FS >= pendiente) {
      res = res ?? c.acorde(reconocerAcorde(croma(an.ultimas(8192), FS)));
      pendiente = null;
    }
  }
  if (problema.tipo === 'ritmo') res = c.cerrarRitmo(esperados);
  return res ?? { bien: null, mensaje: 'sin decidir' };
}

console.log('Comprobador:');
{
  const a = vacio(1); nota(a, 0.2, 0.6, 43);   // Sol2 = 6.ª cuerda traste 3
  let r = corregir({ tipo: 'nota', objetivo: { cuerda: 6, nota: 'Sol' } }, a);
  ok(r.bien === true, `nota: Sol en la 6.ª → ${r.mensaje}`);
  r = corregir({ tipo: 'nota', objetivo: { cuerda: 4, nota: 'Sol' } }, a);
  ok(r.bien === false, `nota: Sol en la 4.ª tocando Sol2 → ${r.mensaje}`);
}
{
  const tab = ['e|-----------|', 'B|-----------|', 'G|-----------|', 'D|-------2-4-|', 'A|-0-2-3-----|', 'E|-----------|'];
  const midis = [45, 47, 48, 52, 54];
  const a = vacio(2.6); midis.forEach((m, k) => nota(a, 0.2 + k * 0.4, 0.38, m, { semilla: k + 2 }));
  let r = corregir({ tipo: 'secuencia', tab }, a);
  ok(r.bien === true, `secuencia correcta → ${r.mensaje}`);
  const b = vacio(2.6); [45, 47, 49, 52, 54].forEach((m, k) => nota(b, 0.2 + k * 0.4, 0.38, m, { semilla: k + 2 }));
  r = corregir({ tipo: 'secuencia', tab }, b);
  ok(r.bien === false && r.detalle.fallo === 2, `secuencia con la 3.ª mal → ${r.mensaje}`);
}
{
  const bend = (llega) => { const a = vacio(1.8); nota(a, 0.2, 1.4, (t) => 62 + llega * Math.min(1, Math.max(0, (t - 0.25) / 0.3)), { semilla: 4 }); return a; };
  const p = { tipo: 'bend', objetivo: { cuerda: 3, traste: 7, semitonos: 2 } };
  let r = corregir(p, bend(2)); ok(r.bien === true, `bend de un tono → ${r.mensaje}`);
  r = corregir(p, bend(1.4)); ok(r.bien === false, `bend corto → ${r.mensaje}`);
  r = corregir(p, bend(3)); ok(r.bien === false, `bend pasado → ${r.mensaje}`);
}
{
  const p = { tipo: 'acorde', objetivo: { raiz: 'Sol', calidad: 'mayor' } };
  const a = vacio(1.2); [43, 47, 50, 55, 59, 67].forEach((m, k) => nota(a, 0.1 + k * 0.012, 1.0, m, { amp: 0.12, semilla: k + 11 }));
  let r = corregir(p, a); ok(r.bien === true, `acorde de Sol → ${r.mensaje}`);
  const b = vacio(1.2); [45, 52, 57, 60, 64].forEach((m, k) => nota(b, 0.1 + k * 0.012, 1.0, m, { amp: 0.12, semilla: k + 11 }));
  r = corregir(p, b); ok(r.bien === false, `La menor cuando pedía Sol → ${r.mensaje}`);
}
{
  const bpm = 80, beat = 60 / bpm, lat = 0.04;
  const esperados = [0, 1, 2, 3, 4, 5, 6, 7].map((k) => 0.5 + k * beat);
  const tocar = (desvio) => { const a = vacio(6); esperados.forEach((t, k) => nota(a, t + lat + desvio(k), 0.25, 52, { semilla: k })); return a; };
  let r = corregir({ tipo: 'ritmo' }, tocar(() => 0), { latencia: lat, esperados });
  ok(r.bien === true, `ritmo a tiempo → ${r.mensaje}`);
  r = corregir({ tipo: 'ritmo' }, tocar(() => -0.09), { latencia: lat, esperados });
  ok(r.bien === false && r.detalle.media < 0, `ritmo adelantado → ${r.mensaje}`);
}

console.log(fallos ? `\n${fallos} FALLOS` : '\nOK');
process.exit(fallos ? 1 : 0);
