import { dibujarTab, dibujarAcorde } from './dibujo.js';
import { Metronomo } from './metronomo.js';

const $ = (id) => document.getElementById(id);
const BASE = 'practica/';
const MESES = ['enero', 'febrero', 'marzo', 'abril', 'mayo', 'junio', 'julio', 'agosto', 'septiembre', 'octubre', 'noviembre', 'diciembre'];
const TIPOS = { calentamiento: 'Calentamiento', acordes: 'Acordes', ritmo: 'Ritmo', escalas: 'Escalas', tecnica: 'Técnica',
                riff: 'Riff', oido: 'Oído y mástil', reto: 'Reto del día', repaso: 'Repaso' };

// Lo hecho se guarda en el navegador (envuelto en try: hay navegadores que lo bloquean).
const almacen = {
  leer() { try { return JSON.parse(localStorage.getItem('practica-hechos') || '{}'); } catch { return {}; } },
  guardar(d) { try { localStorage.setItem('practica-hechos', JSON.stringify(d)); } catch { /* sin almacenamiento */ } },
};
let hechos = almacen.leer();

const hoyISO = () => {
  const d = new Date();
  return `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
};
const fechaBonita = (iso) => { const [a, m, d] = iso.split('-').map(Number); return `${d} de ${MESES[m - 1]} de ${a}`; };
const crear = (tag, clase, texto) => { const e = document.createElement(tag); if (clase) e.className = clase; if (texto != null) e.textContent = texto; return e; };

let metronomoActivo = null;

async function iniciar() {
  let indice = [];
  try { indice = await (await fetch(BASE + 'indice.json', { cache: 'no-cache' })).json(); }
  catch { $('datos').textContent = 'No he podido cargar el índice de prácticas.'; return; }
  indice.sort((a, b) => b.fecha.localeCompare(a.fecha));

  const pedida = new URLSearchParams(location.search).get('d');
  const hoy = hoyISO();
  const entrada = indice.find((e) => e.fecha === pedida) ?? indice.find((e) => e.fecha === hoy) ?? indice[0];
  if (!entrada) { $('datos').textContent = 'Todavía no hay ninguna práctica.'; return; }

  if (!pedida && entrada.fecha !== hoy) {
    const aviso = crear('div', 'aviso', `La práctica de hoy aún no está (sale a las 7:40). Mientras, aquí tienes la del ${fechaBonita(entrada.fecha)}.`);
    $('avisos').append(aviso);
  }

  let dia;
  try { dia = await (await fetch(`${BASE}dias/${entrada.fecha}.json`, { cache: 'no-cache' })).json(); }
  catch { $('datos').textContent = 'No he podido cargar esta práctica.'; return; }

  pintarDia(dia);
  pintarDias(indice, dia.fecha);
}

function pintarDia(dia) {
  document.title = `Práctica · ${dia.tema}`;
  $('titulo').textContent = dia.fecha === hoyISO() ? 'Práctica de hoy' : `Práctica del ${fechaBonita(dia.fecha)}`;
  $('datos').textContent = `${fechaBonita(dia.fecha)} · Día ${dia.dia} · ${dia.tema} · ${dia.minutos} minutos`;
  $('resumen').textContent = dia.resumen;

  const cont = $('ejercicios');
  cont.innerHTML = '';
  dia.ejercicios.forEach((ej, i) => cont.append(pintarEjercicio(dia, ej, i)));
  actualizarProgreso(dia);
}

function pintarEjercicio(dia, ej, i) {
  const clave = `${dia.fecha}#${i}`;
  const tarjeta = crear('section', 'ejercicio' + (hechos[clave] ? ' hecho' : ''));

  const cabeza = crear('div', 'cabeza');
  cabeza.append(crear('div', 'num', String(i + 1)));
  const titulo = crear('div');
  titulo.append(crear('h2', null, ej.titulo));
  const etiquetas = crear('div', 'etiquetas');
  etiquetas.append(crear('span', 'etq tipo', TIPOS[ej.tipo] ?? ej.tipo));
  etiquetas.append(crear('span', 'etq', `${ej.minutos} min`));
  if (ej.sonido) etiquetas.append(crear('span', 'etq', `Ampli: ${ej.sonido}`));
  if (ej.bpm) etiquetas.append(crear('span', 'etq', `${ej.bpm.inicio}→${ej.bpm.objetivo} bpm · ${ej.bpm.subdivision ?? 'negras'}`));
  titulo.append(etiquetas);
  cabeza.append(titulo);
  tarjeta.append(cabeza);

  tarjeta.append(crear('p', 'objetivo', ej.objetivo));

  if (ej.patron) {
    const p = crear('div', 'patron');
    for (const s of ej.patron.split(/\s+/)) {
      const span = crear('span', s === '-' ? 'hueco' : null, s === '-' ? '·' : s);
      p.append(span, ' ');
    }
    tarjeta.append(p);
  }

  if (ej.acordes?.length) {
    const a = crear('div', 'acordes');
    ej.acordes.forEach((ac) => a.append(dibujarAcorde(ac)));
    tarjeta.append(a);
  }

  if (ej.tabs?.length) {
    const t = crear('div', 'tabs');
    ej.tabs.forEach((tab) => {
      if (tab.titulo) t.append(crear('div', 'tab-titulo', tab.titulo));
      t.append(dibujarTab(tab.lineas));
    });
    tarjeta.append(t);
  }

  const pasos = crear('ol');
  (ej.pasos ?? []).forEach((p) => pasos.append(crear('li', null, p)));
  tarjeta.append(pasos);
  if (ej.consejo) tarjeta.append(crear('div', 'consejo', ej.consejo));

  tarjeta.append(pintarControles(dia, ej, i, clave, tarjeta));
  return tarjeta;
}

function pintarControles(dia, ej, i, clave, tarjeta) {
  const c = crear('div', 'controles');

  // Metrónomo
  if (ej.bpm) {
    const boton = crear('button', null, '▶ Metrónomo');
    const caja = crear('span', 'bpm');
    const menos = crear('button', null, '−4');
    const mas = crear('button', null, '+4');
    const rango = document.createElement('input');
    rango.type = 'range';
    rango.min = Math.max(30, ej.bpm.inicio - 20);
    rango.max = Math.min(240, ej.bpm.objetivo + 30);
    rango.value = ej.bpm.inicio;
    const salida = crear('output', null, `${ej.bpm.inicio} bpm`);
    const luces = crear('span', 'luces');
    const puntos = [0, 1, 2, 3].map((k) => { const s = crear('span', k === 0 ? 'uno' : null); luces.append(s); return s; });
    const m = new Metronomo({
      bpm: ej.bpm.inicio, subdivision: ej.bpm.subdivision ?? 'negras',
      alPulso: (t) => { puntos.forEach((p, k) => p.classList.toggle('on', k === t)); },
    });
    const ponerBpm = (v) => {
      v = Math.max(+rango.min, Math.min(+rango.max, v));
      rango.value = v; m.bpm = v;
      salida.textContent = `${v} bpm${v >= ej.bpm.objetivo ? ' ✔' : ''}`;
    };
    rango.oninput = () => ponerBpm(+rango.value);
    menos.onclick = () => ponerBpm(+rango.value - 4);
    mas.onclick = () => ponerBpm(+rango.value + 4);
    boton.onclick = () => {
      if (m.sonando) { m.parar(); boton.textContent = '▶ Metrónomo'; boton.classList.remove('on'); puntos.forEach((p) => p.classList.remove('on')); return; }
      if (metronomoActivo && metronomoActivo !== m) metronomoActivo.detener?.();
      m.empezar(); boton.textContent = '■ Parar'; boton.classList.add('on');
      metronomoActivo = m;
      m.detener = () => { m.parar(); boton.textContent = '▶ Metrónomo'; boton.classList.remove('on'); puntos.forEach((p) => p.classList.remove('on')); };
    };
    caja.append(menos, rango, mas, salida);
    c.append(boton, caja, luces);
  }

  // Temporizador con los minutos del ejercicio
  const reloj = crear('span', 'reloj mono', `${ej.minutos}:00`);
  const botonReloj = crear('button', null, '⏱ Empezar');
  let fin = null, intervalo = null;
  const pintarReloj = () => {
    const resta = Math.max(0, Math.round((fin - Date.now()) / 1000));
    reloj.textContent = `${Math.floor(resta / 60)}:${String(resta % 60).padStart(2, '0')}`;
    if (resta === 0) { clearInterval(intervalo); intervalo = null; botonReloj.textContent = '⏱ Otra vez'; botonReloj.classList.remove('on'); reloj.textContent = '¡Tiempo!'; }
  };
  botonReloj.onclick = () => {
    if (intervalo) { clearInterval(intervalo); intervalo = null; botonReloj.textContent = '⏱ Empezar'; botonReloj.classList.remove('on'); reloj.textContent = `${ej.minutos}:00`; return; }
    fin = Date.now() + ej.minutos * 60000;
    intervalo = setInterval(pintarReloj, 250);
    botonReloj.textContent = '⏱ Parar'; botonReloj.classList.add('on');
    pintarReloj();
  };
  c.append(botonReloj, reloj);

  // Hecho
  const etiqueta = crear('label', 'hecho');
  const caja = document.createElement('input');
  caja.type = 'checkbox';
  caja.checked = !!hechos[clave];
  caja.onchange = () => {
    if (caja.checked) hechos[clave] = true; else delete hechos[clave];
    almacen.guardar(hechos);
    tarjeta.classList.toggle('hecho', caja.checked);
    actualizarProgreso(dia);
    pintarDias(window.__indice ?? [], dia.fecha);
  };
  etiqueta.append(caja, document.createTextNode('Hecho'));
  c.append(etiqueta);
  return c;
}

const diaCompleto = (fecha, total) => total > 0 && [...Array(total).keys()].every((i) => hechos[`${fecha}#${i}`]);
const totalDe = (fecha) => Number(sessionCache[fecha] ?? 0);
const sessionCache = {};

function actualizarProgreso(dia) {
  sessionCache[dia.fecha] = dia.ejercicios.length;
  try { localStorage.setItem(`practica-total-${dia.fecha}`, String(dia.ejercicios.length)); } catch { /* nada */ }
  const n = dia.ejercicios.filter((_, i) => hechos[`${dia.fecha}#${i}`]).length;
  $('hechos').textContent = `${n}/${dia.ejercicios.length}`;
  $('racha').textContent = String(calcularRacha());
}

// Racha: días seguidos (hasta hoy o ayer) con al menos un ejercicio hecho.
function calcularRacha() {
  const conAlgo = new Set(Object.keys(hechos).map((k) => k.split('#')[0]));
  let racha = 0;
  const d = new Date();
  const iso = (x) => `${x.getFullYear()}-${String(x.getMonth() + 1).padStart(2, '0')}-${String(x.getDate()).padStart(2, '0')}`;
  if (!conAlgo.has(iso(d))) d.setDate(d.getDate() - 1);   // si hoy aún no, cuenta hasta ayer
  while (conAlgo.has(iso(d))) { racha++; d.setDate(d.getDate() - 1); }
  return racha;
}

function pintarDias(indice, actual) {
  window.__indice = indice;
  const cont = $('dias');
  cont.innerHTML = '';
  for (const e of indice.slice(0, 30)) {
    const a = crear('a', null, `${e.fecha.slice(8)}/${e.fecha.slice(5, 7)} · ${e.tema}`);
    a.href = `practica.html?d=${e.fecha}`;
    if (e.fecha === actual) a.classList.add('actual');
    let total = totalDe(e.fecha);
    if (!total) { try { total = Number(localStorage.getItem(`practica-total-${e.fecha}`) || 0); } catch { total = 0; } }
    if (diaCompleto(e.fecha, total)) a.classList.add('completo');
    cont.append(a);
  }
}

iniciar();
