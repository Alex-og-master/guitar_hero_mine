// Dibujo de tabs (desde texto ASCII) y diagramas de acordes, en SVG.

const NS = 'http://www.w3.org/2000/svg';
const el = (tag, attrs = {}, texto) => {
  const e = document.createElementNS(NS, tag);
  for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
  if (texto != null) e.textContent = texto;
  return e;
};

/** Tab de 6 líneas "e|--3--|" → SVG. Cada carácter es una columna. */
export function dibujarTab(lineas) {
  const cuerpo = lineas.map((l) => l.slice(2));          // quita "e|"
  const columnas = Math.max(...cuerpo.map((l) => l.length));
  const ancho = 11, alto = 16, margen = 22, arriba = 14;
  const W = margen + columnas * ancho + 8, H = arriba * 2 + alto * 5;
  const svg = el('svg', { viewBox: `0 0 ${W} ${H}`, width: W, height: H, class: 'tab', role: 'img' });
  const nombres = lineas.map((l) => l[0]);

  // Líneas de las cuerdas y sus nombres
  nombres.forEach((n, i) => {
    const y = arriba + i * alto;
    svg.append(el('text', { x: 4, y: y + 4, class: 'tab-cuerda' }, n));
    svg.append(el('line', { x1: margen - 4, y1: y, x2: W - 6, y2: y, class: 'tab-linea' }));
  });
  // Barras de compás (inicio y las que marca la tab)
  svg.append(el('line', { x1: margen - 4, y1: arriba, x2: margen - 4, y2: arriba + 5 * alto, class: 'tab-barra' }));
  [...cuerpo[0]].forEach((c, j) => {
    if (c === '|') {
      const x = margen + j * ancho + ancho / 2;
      svg.append(el('line', { x1: x, y1: arriba, x2: x, y2: arriba + 5 * alto, class: 'tab-barra' }));
    }
  });
  // Notas y símbolos
  cuerpo.forEach((l, i) => {
    const y = arriba + i * alto;
    for (let j = 0; j < l.length; j++) {
      const c = l[j];
      if (c === '-' || c === '|' || c === ' ') continue;
      let token = c;
      if (/\d/.test(c)) { while (/\d/.test(l[j + 1] ?? '')) token += l[++j]; }
      const x = margen + (j - token.length + 1) * ancho + (token.length * ancho) / 2;
      const esNumero = /\d/.test(token);
      const w = esNumero ? 7 * token.length + 5 : 9;
      svg.append(el('rect', { x: x - w / 2, y: y - 7, width: w, height: 14, class: 'tab-fondo' }));
      svg.append(el('text', { x, y: y + 4.5, class: esNumero ? 'tab-nota' : 'tab-simbolo', 'text-anchor': 'middle' }, token));
    }
  });
  return svg;
}

/** Acorde "x32010" (o "x-10-12-12-12-10") → diagrama SVG. */
export function dibujarAcorde({ nombre, trastes, cejilla }) {
  const partes = trastes.includes('-') ? trastes.split('-') : [...trastes];
  const valores = partes.map((p) => (p === 'x' ? null : Number(p)));
  const pisados = valores.filter((v) => v > 0);
  const maximo = Math.max(0, ...pisados);
  const base = maximo > 4 ? Math.min(...pisados) : 1;     // primer traste que se dibuja
  const sep = 14, trasteH = 18, y0 = 40, filas = 4;
  const W = Math.max(22 + sep * 5 + 18, nombre.length * 8 + 14), H = y0 + trasteH * filas + 10;
  const x0 = Math.round((W - sep * 5) / 2) + 2;            // rejilla centrada (deja sitio al número de traste)
  const svg = el('svg', { viewBox: `0 0 ${W} ${H}`, width: W, height: H, class: 'acorde', role: 'img' });
  svg.append(el('text', { x: x0 + sep * 2.5, y: 14, 'text-anchor': 'middle', class: 'acorde-nombre' }, nombre));

  // Cejuela (gruesa) o número del primer traste
  if (base === 1) svg.append(el('rect', { x: x0 - 1, y: y0 - 4, width: sep * 5 + 2, height: 4, class: 'acorde-cejuela' }));
  else svg.append(el('text', { x: x0 - 6, y: y0 + trasteH * 0.65, 'text-anchor': 'end', class: 'acorde-traste' }, `${base}`));
  for (let f = 0; f <= filas; f++)
    svg.append(el('line', { x1: x0, y1: y0 + f * trasteH, x2: x0 + sep * 5, y2: y0 + f * trasteH, class: 'acorde-linea' }));
  for (let s = 0; s < 6; s++)
    svg.append(el('line', { x1: x0 + s * sep, y1: y0, x2: x0 + s * sep, y2: y0 + filas * trasteH, class: 'acorde-linea' }));

  // Cejilla: barra sobre todas las cuerdas pisadas en ese traste
  if (cejilla) {
    const fila = cejilla - base;
    const enCejilla = valores.map((v, s) => (v === cejilla ? s : null)).filter((s) => s != null);
    if (enCejilla.length && fila >= 0 && fila < filas) {
      const xa = x0 + Math.min(...enCejilla) * sep, xb = x0 + Math.max(...enCejilla) * sep;
      svg.append(el('rect', { x: xa - 5, y: y0 + fila * trasteH + trasteH / 2 - 5, width: xb - xa + 10, height: 10, rx: 5, class: 'acorde-dedo' }));
    }
  }
  valores.forEach((v, s) => {
    const x = x0 + s * sep;
    if (v === null) svg.append(el('text', { x, y: y0 - 9, 'text-anchor': 'middle', class: 'acorde-marca' }, '×'));
    else if (v === 0) svg.append(el('circle', { cx: x, cy: y0 - 13, r: 4, class: 'acorde-aire' }));
    else if (!(cejilla && v === cejilla)) {
      const fila = v - base;
      svg.append(el('circle', { cx: x, cy: y0 + fila * trasteH + trasteH / 2, r: 5.5, class: 'acorde-dedo' }));
    }
  });
  return svg;
}

/**
 * Mástil (trastes 0–12) visto como en una tab: 1.ª cuerda arriba.
 * opciones: { resaltar: nº de cuerda a destacar, marcas: [{cuerda, traste, texto, color}] }
 */
export function dibujarMastil({ resaltar = null, marcas = [], trastes = 12 } = {}) {
  const sep = 54, alto = 16, x0 = 34, y0 = 16;
  const W = x0 + sep * trastes + 16, H = y0 * 2 + alto * 5 + 12;
  const svg = el('svg', { viewBox: `0 0 ${W} ${H}`, width: W, height: H, class: 'mastil', role: 'img' });
  // Puntos de referencia del mástil
  for (const t of [3, 5, 7, 9]) svg.append(el('circle', { cx: x0 + (t - 0.5) * sep, cy: y0 + 2.5 * alto, r: 5, class: 'mastil-punto' }));
  svg.append(el('circle', { cx: x0 + 11.5 * sep, cy: y0 + 1.5 * alto, r: 5, class: 'mastil-punto' }));
  svg.append(el('circle', { cx: x0 + 11.5 * sep, cy: y0 + 3.5 * alto, r: 5, class: 'mastil-punto' }));
  // Trastes
  svg.append(el('rect', { x: x0 - 4, y: y0, width: 5, height: alto * 5, class: 'mastil-cejuela' }));
  for (let t = 1; t <= trastes; t++) {
    svg.append(el('line', { x1: x0 + t * sep, y1: y0, x2: x0 + t * sep, y2: y0 + alto * 5, class: 'mastil-traste' }));
    svg.append(el('text', { x: x0 + (t - 0.5) * sep, y: H - 4, 'text-anchor': 'middle', class: 'mastil-numero' }, String(t)));
  }
  // Cuerdas
  ['e', 'B', 'G', 'D', 'A', 'E'].forEach((n, i) => {
    const y = y0 + i * alto, c = i + 1;
    svg.append(el('text', { x: 4, y: y + 4, class: 'mastil-nombre' + (resaltar === c ? ' resaltada' : '') }, `${c} ${n}`));
    svg.append(el('line', { x1: x0, y1: y, x2: x0 + trastes * sep, y2: y, class: 'mastil-cuerda' + (resaltar === c ? ' resaltada' : ''),
                            'stroke-width': 0.8 + i * 0.35 }));
  });
  for (const m of marcas) {
    const cx = m.traste === 0 ? x0 - 16 : x0 + (m.traste - 0.5) * sep, cy = y0 + (m.cuerda - 1) * alto;
    svg.append(el('circle', { cx, cy, r: 8, class: 'mastil-marca', style: m.color ? `fill:${m.color}` : '' }));
    if (m.texto) svg.append(el('text', { x: cx, y: cy - 11, 'text-anchor': 'middle', class: 'mastil-etiqueta' }, m.texto));
  }
  return svg;
}
