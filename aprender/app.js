import { Escucha } from './escucha.js';
import { Corredor } from './corredor.js';
import { cargarBiblioteca, leerProgreso, guardarProgreso, puntuar, elegirSiguiente, buscar, puntosGlobales, TEMAS } from './problemas.js';
import { dibujarTab, dibujarAcorde } from './dibujo.js';

const $ = (id) => document.getElementById(id);
const crear = (tag, clase, texto) => { const e = document.createElement(tag); if (clase) e.className = clase; if (texto != null) e.textContent = texto; return e; };
const boton = (texto, alClic, clase) => { const b = crear('button', clase, texto); b.onclick = alClic; return b; };

const escucha = new Escucha();
let biblioteca = [], clases = [], progreso = leerProgreso();
let corredor = null, temaElegido = 'todos', contrarreloj = null;

// ---------- Conexión con la guitarra ----------
async function conectar() {
  try {
    const lista = await escucha.dispositivos();
    const sel = $('dispositivo');
    sel.innerHTML = '';
    lista.forEach((d) => { const o = crear('option', null, d.label || 'Entrada'); o.value = d.deviceId; sel.append(o); });
    const scarlett = lista.find((d) => /scarlett|focusrite|analogue/i.test(d.label));
    if (scarlett) sel.value = scarlett.deviceId;
    sel.hidden = false; $('canal').hidden = false;
    await abrir();
  } catch (e) {
    $('estadoConexion').textContent = e.name === 'NotAllowedError' ? 'Sin permiso para usar la entrada' : 'Error: ' + e.message;
  }
}
async function abrir() {
  const ent = await escucha.conectar({ deviceId: $('dispositivo').value || undefined, canal: $('canal').value });
  const nombre = $('dispositivo').selectedOptions[0]?.textContent ?? 'entrada';
  $('estadoConexion').textContent = `Escuchando: ${nombre}` + (ent.canales < 2 && $('canal').value !== 'mezcla' ? ' (llega en mono)' : '');
  $('estadoConexion').className = 'conexion ok';
  $('conectar').textContent = 'Reconectar';
  corredor?.empezar();
}
$('conectar').onclick = conectar;
$('dispositivo').onchange = () => escucha.conectada && abrir();
$('canal').onchange = () => escucha.conectada && abrir();

function pintarMarcador() {
  $('puntos').textContent = puntosGlobales(progreso);
  $('racha').textContent = progreso.racha;
  document.querySelectorAll('.tema[data-tema] small').forEach((s) => {
    const t = s.parentElement.dataset.tema;
    s.textContent = ` ${t === 'todos' ? puntosGlobales(progreso) : progreso.puntos[t]}`;
  });
}

// ---------- Vistas ----------
function mostrar(vista) {
  corredor?.destruir(); corredor = null;
  contrarreloj && clearInterval(contrarreloj.reloj); contrarreloj = null;
  document.querySelectorAll('nav button').forEach((b) => b.classList.toggle('on', b.dataset.vista === vista.split('=')[0]));
  const cont = $('vista');
  cont.innerHTML = '';
  if (vista === 'problemas') vistaProblemas(cont);
  else if (vista.startsWith('clase=')) vistaClase(cont, vista.slice(6));
  else vistaClases(cont);
  pintarMarcador();
}
document.querySelectorAll('nav button').forEach((b) => (b.onclick = () => { location.hash = b.dataset.vista; }));
window.addEventListener('hashchange', () => mostrar(location.hash.slice(1) || 'problemas'));

// ----- Problemas -----
function vistaProblemas(cont) {
  const temas = crear('div', 'temas');
  const chip = (id, nombre, puntos) => {
    const b = boton(nombre, () => { temaElegido = id; mostrar('problemas'); }, 'tema' + (temaElegido === id ? ' on' : ''));
    b.dataset.tema = id;
    if (puntos != null) b.append(crear('small', null, ` ${puntos}`));
    return b;
  };
  temas.append(chip('todos', 'Todos', puntosGlobales(progreso)));
  for (const [id, nombre] of Object.entries(TEMAS)) temas.append(chip(id, nombre, progreso.puntos[id]));
  cont.append(temas);

  const modos = crear('div', 'modos');
  modos.append(boton(`⏱ Contrarreloj 3 min (récord: ${progreso.contrarreloj})`, () => empezarContrarreloj(cont)));
  modos.append(crear('span', 'ayuda', 'Solo el primer intento de cada problema cuenta para tu puntuación.'));
  cont.append(modos);

  const zona = crear('div', 'zona-problema');
  cont.append(zona);
  siguienteProblema(zona);
}

// ?problema=<id> abre ese problema primero (útil para compartir uno concreto)
let forzado = new URLSearchParams(location.search).get('problema');

function siguienteProblema(zona) {
  corredor?.destruir();
  const p = (forzado && buscar(biblioteca, forzado)) || elegirSiguiente(biblioteca, progreso, temaElegido);
  forzado = null;
  if (!p) { zona.textContent = 'No hay problemas de este tema todavía.'; return; }
  if (p.tipo === 'ritmo' && progreso.latencia == null) return calibrar(zona, () => siguienteProblema(zona), p);
  corredor = new Corredor(zona, p, {
    escucha, progreso,
    alResultado: (r, primero) => {
      if (contrarreloj && r.bien) { contrarreloj.aciertos++; pintarContrarreloj(); }
      if (!primero) return null;
      const cambio = puntuar(progreso, p, r.bien);
      pintarMarcador();
      return cambio;
    },
    alSiguiente: () => siguienteProblema(zona),
  });
  corredor.montar();
}

function empezarContrarreloj(cont) {
  if (!escucha.conectada) { alertaConexion(); return; }
  mostrar('problemas');
  contrarreloj = { fin: Date.now() + 180000, aciertos: 0 };
  const caja = crear('div', 'contrarreloj');
  cont.querySelector('.modos').replaceWith(caja);
  contrarreloj.caja = caja;
  pintarContrarreloj();
  contrarreloj.reloj = setInterval(() => {
    pintarContrarreloj();
    if (Date.now() >= contrarreloj.fin) {
      clearInterval(contrarreloj.reloj);
      const n = contrarreloj.aciertos;
      const record = n > progreso.contrarreloj;
      if (record) { progreso.contrarreloj = n; guardarProgreso(progreso); }
      corredor?.destruir();
      const zona = cont.querySelector('.zona-problema');
      zona.innerHTML = '';
      const fin = crear('section', 'problema');
      fin.append(crear('h2', null, `¡Tiempo! ${n} problema${n === 1 ? '' : 's'} resuelto${n === 1 ? '' : 's'}`),
                 crear('p', null, record ? '¡Nuevo récord!' : `Tu récord es ${progreso.contrarreloj}.`),
                 boton('Volver a los problemas', () => mostrar('problemas'), 'principal'));
      zona.append(fin);
      contrarreloj = null;
    }
  }, 250);
}
function pintarContrarreloj() {
  if (!contrarreloj) return;
  const resta = Math.max(0, Math.ceil((contrarreloj.fin - Date.now()) / 1000));
  contrarreloj.caja.textContent = `⏱ ${Math.floor(resta / 60)}:${String(resta % 60).padStart(2, '0')} · ${contrarreloj.aciertos} resueltos · récord ${progreso.contrarreloj}`;
}

function alertaConexion() {
  $('estadoConexion').classList.add('parpadeo');
  setTimeout(() => $('estadoConexion').classList.remove('parpadeo'), 1500);
}

// ----- Calibración del ritmo -----
function calibrar(zona, despues, problema) {
  corredor?.destruir();
  zona.innerHTML = '';
  const t = crear('section', 'problema');
  t.append(crear('h2', null, 'Antes del ritmo: calibrar'),
           crear('p', 'enunciado', 'Tu ordenador tarda un poco en oír la guitarra. Para que ese retraso no cuente como fallo tuyo, toca una nota (o un rasgueo apagado) justo en cada clic: 4 de entrada y 8 para medir.'));
  const estado = crear('div', 'estado-escucha', escucha.conectada ? '' : 'Conecta la guitarra arriba.');
  const b = boton('▶ Calibrar', async () => {
    if (!escucha.conectada) { alertaConexion(); return; }
    b.disabled = true;
    const ctx = await escucha.contexto();
    const beat = 60 / 80, t0 = ctx.currentTime + 0.3;
    const clics = [];
    for (let k = 0; k < 12; k++) {
      const tk = t0 + k * beat;
      const o = ctx.createOscillator(), g = ctx.createGain();
      o.frequency.value = k % 4 === 0 ? 1600 : 1100;
      g.gain.setValueAtTime(0, tk); g.gain.linearRampToValueAtTime(0.4, tk + 0.001); g.gain.exponentialRampToValueAtTime(0.0001, tk + 0.05);
      o.connect(g).connect(ctx.destination); o.start(tk); o.stop(tk + 0.06);
      if (k >= 4) clics.push(tk);
    }
    const golpes = [];
    const quitar = escucha.on('golpe', (g) => golpes.push(g.t));
    estado.textContent = 'Toca en cada clic…';
    setTimeout(() => {
      quitar();
      const desfases = clics.map((c) => {
        const cerca = golpes.filter((g) => Math.abs(g - c - 0.08) < 0.3).sort((a, b2) => Math.abs(a - c) - Math.abs(b2 - c))[0];
        return cerca === undefined ? null : cerca - c;
      }).filter((d) => d !== null).sort((a, c2) => a - c2);
      b.disabled = false;
      if (desfases.length < 6) { estado.textContent = `Solo he oído ${desfases.length} de 8. Prueba otra vez, tocando un poco más fuerte.`; return; }
      const mediana = desfases[Math.floor(desfases.length / 2)];
      progreso.latencia = mediana;
      guardarProgreso(progreso);
      estado.textContent = `Listo: tu retraso es de ${Math.round(mediana * 1000)} ms. Ya no contará como fallo.`;
      t.append(boton(problema ? 'Al problema →' : 'Hecho', despues, 'principal'));
    }, (t0 + 12 * beat - ctx.currentTime + 0.5) * 1000);
  }, 'principal');
  t.append(crear('div', 'acciones'), estado);
  t.querySelector('.acciones').append(b);
  zona.append(t);
}

// ----- Clases -----
const claseDesbloqueada = (c) => c.orden === 1 || clases.some((o) => o.tema === c.tema && o.orden === c.orden - 1 && progreso.clases[o.id]);

function vistaClases(cont) {
  for (const [tema, nombre] of Object.entries(TEMAS)) {
    const delTema = clases.filter((c) => c.tema === tema).sort((a, b) => a.orden - b.orden);
    if (!delTema.length) continue;
    const grupo = crear('section', 'grupo-clases');
    const hechas = delTema.filter((c) => progreso.clases[c.id]).length;
    grupo.append(crear('h2', null, `${nombre} · ${hechas}/${delTema.length}`));
    const fila = crear('div', 'fila-clases');
    for (const c of delTema) {
      const abierta = claseDesbloqueada(c);
      const tarjeta = crear('a', 'clase' + (progreso.clases[c.id] ? ' hecha' : '') + (abierta ? '' : ' cerrada'));
      tarjeta.append(crear('small', null, `Clase ${c.orden}`), crear('b', null, c.titulo),
                     crear('span', null, progreso.clases[c.id] ? '✔ completada' : abierta ? `${c.problemas.length} problemas` : '🔒 acaba la anterior'));
      if (abierta) tarjeta.href = `#clase=${c.id}`;
      fila.append(tarjeta);
    }
    grupo.append(fila);
    cont.append(grupo);
  }
}

function vistaClase(cont, id) {
  const c = clases.find((x) => x.id === id);
  if (!c) { cont.textContent = 'Esta clase no existe.'; return; }
  const cab = crear('section', 'clase-texto');
  cab.append(boton('← Clases', () => { location.hash = 'clases'; }), crear('small', 'tema-clase', `${TEMAS[c.tema]} · clase ${c.orden}`),
             crear('h2', null, c.titulo));
  c.texto.forEach((t) => cab.append(crear('p', null, t)));
  if (c.acordes?.length) { const a = crear('div', 'acordes'); c.acordes.forEach((x) => a.append(dibujarAcorde(x))); cab.append(a); }
  (c.tabs ?? []).forEach((t) => { cab.append(crear('div', 'tab-titulo', t.titulo)); const d = crear('div', 'tabs'); d.append(dibujarTab(t.lineas)); cab.append(d); });
  cont.append(cab);

  const avance = crear('div', 'avance');
  const zona = crear('div', 'zona-problema');
  cont.append(avance, zona);
  let i = 0;
  const siguiente = () => {
    corredor?.destruir();
    if (i >= c.problemas.length) {
      progreso.clases[c.id] = true;
      guardarProgreso(progreso);
      zona.innerHTML = '';
      const fin = crear('section', 'problema');
      const sig = clases.find((o) => o.tema === c.tema && o.orden === c.orden + 1);
      fin.append(crear('h2', null, '✔ ¡Clase completada!'));
      if (sig) fin.append(boton(`Siguiente: ${sig.titulo} →`, () => { location.hash = `clase=${sig.id}`; }, 'principal'));
      fin.append(boton('Volver a las clases', () => { location.hash = 'clases'; }));
      zona.append(fin);
      avance.textContent = `${c.problemas.length} de ${c.problemas.length}`;
      return;
    }
    avance.textContent = `Problema ${i + 1} de ${c.problemas.length}`;
    const p = buscar(biblioteca, c.problemas[i]);
    if (p.tipo === 'ritmo' && progreso.latencia == null) return calibrar(zona, siguiente, p);
    corredor = new Corredor(zona, p, {
      escucha, progreso, soloSiguienteSiBien: true,
      textoSiguiente: i + 1 < c.problemas.length ? 'Siguiente problema →' : 'Terminar la clase →',
      alResultado: (r, primero) => {
        if (!primero) return null;
        const cambio = puntuar(progreso, p, r.bien);
        pintarMarcador();
        return cambio;
      },
      alSiguiente: () => { i++; siguiente(); },
    });
    corredor.montar();
  };
  siguiente();
}

// ---------- Arranque ----------
(async () => {
  try {
    [biblioteca, clases] = await Promise.all([cargarBiblioteca(), (await fetch('aprender/clases.json', { cache: 'no-cache' })).json()]);
  } catch (e) {
    $('vista').textContent = 'No he podido cargar los problemas: ' + e.message;
    return;
  }
  $('ajustes').onclick = () => {
    const zona = $('vista');
    corredor?.destruir(); corredor = null;
    zona.innerHTML = '';
    const z = crear('div', 'zona-problema');
    zona.append(z);
    calibrar(z, () => mostrar('problemas'));
  };
  mostrar(location.hash.slice(1) || 'problemas');
})();
