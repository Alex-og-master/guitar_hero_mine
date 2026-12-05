// Biblioteca de problemas, generadores infinitos, elección del siguiente y puntuación tipo ELO.
import { CUERDAS_AIRE, NOMBRES } from './analisis.js';

export const TEMAS = {
  mastil:  'Notas del mástil',
  acordes: 'Acordes',
  escalas: 'Escalas',
  frases:  'Riffs y frases',
  tecnica: 'Técnica (ligados y bends)',
  ritmo:   'Ritmo',
  oido:    'Oído',
};

const BASE = 'aprender/problemas/';

export async function cargarBiblioteca() {
  const { archivos } = await (await fetch(BASE + 'indice.json', { cache: 'no-cache' })).json();
  const listas = await Promise.all(archivos.map(async (a) => {
    try { return await (await fetch(BASE + a, { cache: 'no-cache' })).json(); } catch { return []; }
  }));
  const vistos = new Set();
  return listas.flat().filter((p) => p && p.id && !vistos.has(p.id) && vistos.add(p.id));
}

// ---------- Generadores: problemas que no se acaban ----------
const NATURALES = [0, 2, 4, 5, 7, 9, 11];
const azar = (a) => a[Math.floor(Math.random() * a.length)];

/** «Toca un X en la cuerda N». opciones: { cuerda, naturales, trasteMax } */
export function generarMastil({ cuerda, naturales, trasteMax = 12 } = {}) {
  const c = cuerda ?? azar([6, 5, 4, 3, 2, 1]);
  const traste = Math.floor(Math.random() * (trasteMax + 1));
  const midi = CUERDAS_AIRE[c] + traste;
  const pc = midi % 12;
  if (naturales && !NATURALES.includes(pc)) return generarMastil({ cuerda, naturales, trasteMax });
  const sostenido = !NATURALES.includes(pc);
  const dificultad = 550 + (traste > 5 ? 200 : 0) + (traste > 9 ? 100 : 0) + (sostenido ? 150 : 0) + ([3, 4, 2].includes(c) ? 100 : 0);
  return {
    id: `gen-mastil-${c}-${traste}`, tipo: 'nota', tema: 'mastil', dificultad, generado: true,
    titulo: `Encuentra el ${NOMBRES[pc]}`,
    enunciado: `Toca un ${NOMBRES[pc]} en la ${c}.ª cuerda (entre el traste 0 y el ${trasteMax}).`,
    objetivo: { cuerda: c, nota: NOMBRES[pc] },
    pista: 'Cuenta desde la cuerda al aire: cada traste sube medio tono (Mi-Fa y Si-Do están pegadas, sin sostenido entre medias).',
  };
}

/** Oído: la página toca 1–3 notas y hay que repetirlas. */
export function generarOido({ notas = 1 } = {}) {
  // Notas cómodas: primeros 5 trastes de las 4 cuerdas agudas
  const posibles = [];
  for (const c of [4, 3, 2, 1]) for (let t = 0; t <= 5; t++) posibles.push(CUERDAS_AIRE[c] + t);
  let actual = azar(posibles.slice(4, 20));
  const midis = [actual];
  for (let k = 1; k < notas; k++) {
    const cerca = posibles.filter((m) => m !== actual && Math.abs(m - actual) <= 5);
    actual = azar(cerca);
    midis.push(actual);
  }
  return {
    id: `gen-oido-${midis.join('-')}`, tipo: 'oido', tema: 'oido', generado: true,
    dificultad: notas === 1 ? 900 : notas === 2 ? 1150 : 1350,
    titulo: notas === 1 ? 'Repite la nota' : `Repite las ${notas} notas`,
    enunciado: notas === 1 ? 'Escucha la nota y tócala en la guitarra (en la misma altura).'
                           : `Escucha las ${notas} notas y tócalas en el mismo orden.`,
    notas: midis,
    octavaLibre: notas === 1,          // con una sola nota vale en cualquier octava
    pista: 'Toca una cuerda al aire y escucha si la nota es más aguda o más grave; ve acercándote traste a traste.',
  };
}

// ---------- Progreso guardado en el navegador ----------
const CLAVE = 'aprender-progreso';
export function leerProgreso() {
  let p;
  try { p = JSON.parse(localStorage.getItem(CLAVE) || 'null'); } catch { p = null; }
  p ??= {};
  p.puntos ??= {};                   // ELO por tema
  for (const t of Object.keys(TEMAS)) p.puntos[t] ??= 800;
  p.historial ??= [];                // [{id, tema, bien, fecha}]
  p.racha ??= 0; p.mejorRacha ??= 0;
  p.contrarreloj ??= 0;              // récord
  p.clases ??= {};                   // id de clase → true si completada
  p.latencia ??= null;               // calibración de ritmo (s)
  return p;
}
export function guardarProgreso(p) {
  try { localStorage.setItem(CLAVE, JSON.stringify(p)); } catch { /* sin almacenamiento */ }
}
export const puntosGlobales = (p) => Math.round(Object.values(p.puntos).reduce((a, b) => a + b, 0) / Object.keys(p.puntos).length);

/** Actualiza el ELO tras un intento (solo cuenta el primer intento de cada problema). Devuelve el cambio. */
export function puntuar(progreso, problema, bien) {
  const r = progreso.puntos[problema.tema] ?? 800;
  const esperado = 1 / (1 + Math.pow(10, (problema.dificultad - r) / 400));
  const cambio = Math.round(32 * ((bien ? 1 : 0) - esperado));
  progreso.puntos[problema.tema] = Math.max(100, r + cambio);
  progreso.historial.push({ id: problema.id, tema: problema.tema, bien, fecha: Date.now() });
  if (progreso.historial.length > 500) progreso.historial.shift();
  progreso.racha = bien ? progreso.racha + 1 : 0;
  progreso.mejorRacha = Math.max(progreso.mejorRacha, progreso.racha);
  guardarProgreso(progreso);
  return cambio;
}

/** Elige el siguiente problema: del tema pedido (o de todos), cerca de tu nivel y que no hayas visto hace poco. */
export function elegirSiguiente(biblioteca, progreso, tema = 'todos') {
  const temas = tema === 'todos' ? Object.keys(TEMAS) : [tema];
  const recientes = new Set(progreso.historial.slice(-15).map((h) => h.id));
  const candidatos = biblioteca.filter((p) => temas.includes(p.tema) && !recientes.has(p.id));
  // Siempre hay candidatos de los generadores
  for (let k = 0; k < 6; k++) {
    if (temas.includes('mastil')) candidatos.push(generarMastil({ naturales: progreso.puntos.mastil < 900, trasteMax: progreso.puntos.mastil < 1000 ? 5 : 12 }));
    if (temas.includes('oido')) candidatos.push(generarOido({ notas: progreso.puntos.oido < 1000 ? 1 : progreso.puntos.oido < 1250 ? 2 : 3 }));
  }
  if (!candidatos.length) return null;
  // Peso: más probable cuanto más cerca de tu puntuación en ese tema (un poco por encima es lo ideal)
  const pesos = candidatos.map((p) => {
    const objetivo = (progreso.puntos[p.tema] ?? 800) + 50;
    return Math.exp(-Math.pow((p.dificultad - objetivo) / 180, 2));
  });
  const total = pesos.reduce((a, b) => a + b, 0);
  let r = Math.random() * total;
  for (let i = 0; i < candidatos.length; i++) { r -= pesos[i]; if (r <= 0) return candidatos[i]; }
  return candidatos.at(-1);
}

export function buscar(biblioteca, ref) {
  if (typeof ref === 'string') return biblioteca.find((p) => p.id === ref);
  if (ref.generador === 'mastil') return generarMastil(ref);
  if (ref.generador === 'oido') return generarOido(ref);
  return null;
}
