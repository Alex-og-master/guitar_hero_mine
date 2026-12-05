import json
CU = {1:'e',2:'B',3:'G',4:'D',5:'A',6:'E'}
AIRE = {6:40,5:45,4:50,3:55,2:59,1:64}
def tab(notas, por_compas=8, sep=1):
    """notas: lista de (cuerda, traste) o (cuerda, traste, simbolo_siguiente). Una columna por nota."""
    lin = {c: CU[c]+'|' for c in CU}
    for i, n in enumerate(notas):
        c, f = n[0], str(n[1]); sim = n[2] if len(n) > 2 else ''
        w = max(2, len(f)+1)
        for k in CU:
            lin[k] += ('-'*(w-len(f)) + f) if k == c else '-'*w
            if sim: lin[k] += sim if k == c else '-'
        if (i+1) % por_compas == 0 and i+1 < len(notas):
            for k in CU: lin[k] += '-|'
    for k in CU: lin[k] += '-|'
    return [lin[c] for c in (1,2,3,4,5,6)]
def midis(notas): return [AIRE[n[0]]+n[1] for n in notas]
P = []
def add(**k): P.append(k)

# ---------- Frases y escalas (secuencia) ----------
penta_sube = [(6,5),(6,8),(5,5),(5,7),(4,5),(4,7),(3,5),(3,7),(2,5),(2,8),(1,5),(1,8)]
add(id='es-001', tipo='secuencia', tema='escalas', dificultad=800, titulo='Pentatónica de La menor, subiendo',
    enunciado='Toca la pentatónica de La menor en la 1.ª posición, de la 6.ª a la 1.ª cuerda, nota a nota.', tab=tab(penta_sube, 6),
    pista='Dedo 1 en el traste 5 y dedo 4 (meñique) en el 8. En la 4.ª, 3.ª y 2.ª, el dedo 3 hace el traste 7.',
    explicacion='Esta forma es la base de casi todos los solos de rock y blues en La.')
add(id='es-002', tipo='secuencia', tema='escalas', dificultad=850, titulo='Pentatónica de La menor, bajando',
    enunciado='Ahora de vuelta: de la 1.ª cuerda a la 6.ª.', tab=tab(list(reversed(penta_sube)), 6),
    pista='Empieza en el traste 8 de la 1.ª con el meñique.')
add(id='es-003', tipo='secuencia', tema='escalas', dificultad=1150, titulo='Pentatónica a 80 bpm',
    enunciado='La pentatónica de La menor subiendo, en corcheas a 80 bpm (2 notas por clic) o más rápido.', tab=tab(penta_sube, 6),
    bpm=80, bpm_minimo=80, notas_por_tiempo=2, pista='Púa alterna: abajo, arriba, abajo, arriba. Pon el metrónomo y sube poco a poco.')
do_mayor = [(5,3),(4,0),(4,2),(4,3),(3,0),(3,2),(2,0),(2,1)]
add(id='es-004', tipo='secuencia', tema='escalas', dificultad=900, titulo='Escala de Do mayor (una octava)',
    enunciado='Do Re Mi Fa Sol La Si Do, con cuerdas al aire, desde el Do de la 5.ª cuerda.', tab=tab(do_mayor, 8),
    pista='El Fa está en el traste 3 de la 4.ª cuerda y el Do final en el traste 1 de la 2.ª.')
mi_menor_penta = [(6,0),(6,3),(5,0),(5,2),(4,0),(4,2),(3,0),(3,2),(2,0),(2,3),(1,0),(1,3)]
add(id='es-005', tipo='secuencia', tema='escalas', dificultad=750, titulo='Pentatónica de Mi menor con cuerdas al aire',
    enunciado='La pentatónica más fácil: con cuerdas al aire, de la 6.ª a la 1.ª.', tab=tab(mi_menor_penta, 6))
blues_la = [(6,5),(6,8),(5,5),(5,6),(5,7),(4,5),(4,7),(3,5),(3,7),(3,8),(2,5),(2,8),(1,5)]
add(id='es-006', tipo='secuencia', tema='escalas', dificultad=1050, titulo='Escala de blues de La',
    enunciado='La pentatónica con la «blue note»: el traste 6 de la 5.ª cuerda y el 8 de la 3.ª.', tab=tab(blues_la, 7),
    explicacion='La blue note es la que da ese sabor tenso y triste del blues.')
sol_mayor_penta = [(6,3),(6,5),(5,2),(5,5),(4,2),(4,5),(3,2),(3,4),(2,3),(2,5),(1,3),(1,5)]
add(id='es-007', tipo='secuencia', tema='escalas', dificultad=1000, titulo='Pentatónica de Sol mayor',
    enunciado='Pentatónica mayor de Sol en la 2.ª posición, subiendo.', tab=tab(sol_mayor_penta, 6))

# Arpegios
for i, (nom, ns, d) in enumerate([
    ('Do mayor', [(5,3),(4,2),(3,0),(2,1),(1,0)], 850),
    ('Sol mayor', [(6,3),(5,2),(4,0),(3,0),(2,0),(1,3)], 850),
    ('La menor', [(5,0),(4,2),(3,2),(2,1),(1,0)], 800),
    ('Re mayor', [(4,0),(3,2),(2,3),(1,2)], 900),
    ('Mi menor', [(6,0),(5,2),(4,2),(3,0),(2,0),(1,0)], 750)], 1):
    add(id=f'ar-{i:03d}', tipo='secuencia', tema='acordes', dificultad=d, titulo=f'Arpegio de {nom}',
        enunciado=f'Pon el acorde de {nom} y toca sus cuerdas una a una, de grave a agudo.', tab=tab(ns, 8),
        pista='Deja el acorde pisado entero y que cada cuerda siga sonando.')

# Riffs originales
riffs = [
  ('Riff de rock en Mi', [(6,0),(6,0),(6,3),(6,0),(6,5),(6,3),(6,0)], 800, 'Rock / Estilo AC/DC'),
  ('Riff de blues en La', [(5,0),(5,0),(4,2),(5,0),(4,4),(5,0),(4,2),(5,3)], 950, 'Blues / Blues sucio'),
  ('Riff grave en Re', [(4,0),(4,0),(4,3),(4,5),(4,3),(4,0),(5,3),(5,5)], 950, 'Hard rock / Hard rock'),
  ('Melodía en Do', [(2,1),(2,3),(1,0),(2,3),(2,1),(3,2),(3,0),(3,2)], 1000, 'Limpio / Cristalino'),
  ('Riff metalero en Mi', [(6,0),(6,0),(6,1),(6,0),(6,0),(6,3),(6,2),(6,1)], 1050, 'Metal / Metal moderno'),
  ('Frase de solo en La', [(2,8),(2,5),(3,7),(3,5),(4,7),(4,5),(5,7),(5,5)], 1100, 'Hard rock / Solos con sustain'),
  ('Riff funky en Mi', [(4,2),(4,2),(3,2),(4,2),(5,2),(4,2),(3,4),(3,2)], 1150, 'Limpio / Funk'),
  ('Frase cruzando cuerdas', [(3,5),(2,5),(1,5),(2,5),(3,7),(2,8),(1,5),(2,8)], 1250, 'Rock / Indie'),
]
for i, (nom, ns, d, son) in enumerate(riffs, 1):
    add(id=f'fr-{i:03d}', tipo='secuencia', tema='frases', dificultad=d, titulo=nom,
        enunciado=f'Toca este riff nota a nota. Sonido sugerido en el Ampli: {son}.', tab=tab(ns, 8), sonido=son,
        pista='Ve despacio: aquí cuenta que todas las notas sean las correctas, no la velocidad.')

# Ligados
lig = [
  ('Ligado ascendente 5-7', [(3,5),(3,7)], 1000, 'h'),
  ('Ligado descendente 8-5', [(2,8),(2,5)], 1050, 'p'),
  ('Martillo y tirón 5-7-5', [(3,5),(3,7),(3,5)], 1150, 'hp'),
  ('Trino 5-7-5-7', [(1,5),(1,7),(1,5),(1,7)], 1300, 'hph'),
]
for i, (nom, ns, d, sims) in enumerate(lig, 1):
    notas = [(c, f, sims[k] if k < len(sims) else '') for k, (c, f) in enumerate(ns)]
    add(id=f'li-{i:03d}', tipo='secuencia', tema='tecnica', dificultad=d, titulo=nom,
        enunciado='Toca la primera nota con púa y las demás solo con la mano izquierda (h = martillo, p = tirón).',
        tab=tab(notas, 8), pista='Martillo: golpea fuerte con la punta del dedo. Tirón: tira de la cuerda hacia abajo al soltar.')

# ---------- Bends ----------
bends = [
  ((2,8,1), 900, 'medio tono'), ((3,7,2), 1000, 'un tono'), ((2,10,2), 1100, 'un tono'),
  ((3,9,2), 1150, 'un tono'), ((1,8,1), 1000, 'medio tono'), ((3,5,1), 950, 'medio tono'),
]
NOMB = ['Do','Do♯','Re','Re♯','Mi','Fa','Fa♯','Sol','Sol♯','La','La♯','Si']
for i, ((c, f, s), d, txt) in enumerate(bends, 1):
    destino = AIRE[c] + f + s
    add(id=f'be-{i:03d}', tipo='bend', tema='tecnica', dificultad=d, titulo=f'Bend de {txt} (cuerda {c}, traste {f})',
        enunciado=f'Toca el traste {f} de la {c}.ª cuerda y estírala {txt} hasta que suene {NOMB[destino % 12]}. Aguanta arriba un momento.',
        objetivo={'cuerda': c, 'traste': f, 'semitonos': s}, tab=tab([(c, f, 'b')], 8),
        pista='Empuja con 2 o 3 dedos a la vez (el 3 apoyado por el 2 y el 1) y gira la muñeca, no solo el dedo.')

# ---------- Acordes ----------
acordes = [
  ('Mi menor','Mi','menor','022000',600), ('Mi mayor','Mi','mayor','022100',650), ('La menor','La','menor','x02210',650),
  ('La mayor','La','mayor','x02220',700), ('Re mayor','Re','mayor','xx0232',750), ('Do mayor','Do','mayor','x32010',750),
  ('Sol mayor','Sol','mayor','320003',750), ('Re menor','Re','menor','xx0231',800), ('Fa con cejilla','Fa','mayor','133211',1100),
  ('Si menor con cejilla','Si','menor','x24432',1200),
]
for i, (nom, raiz, cal, tr, d) in enumerate(acordes, 1):
    o = {'raiz': raiz, 'calidad': cal, 'trastes': tr}
    if tr == '133211': o['cejilla'] = 1
    if tr == 'x24432': o['cejilla'] = 2
    add(id=f'ac-{i:03d}', tipo='acorde', tema='acordes', dificultad=d, titulo=f'Toca {nom}',
        enunciado=f'Pon el acorde de {nom} y rasguea una vez, que suenen todas las cuerdas que tocan.', objetivo=o, mostrar='diagrama',
        pista='Si no sale, toca cuerda a cuerda y busca la que suena apagada.')
for i, (nom, raiz, cal, tr, d) in enumerate([('Do mayor','Do','mayor','x32010',1450),('La menor','La','menor','x02210',1400),('Sol mayor','Sol','mayor','320003',1500),('Mi menor','Mi','menor','022000',1350)], 1):
    add(id=f'ao-{i:03d}', tipo='acorde', tema='oido', dificultad=d, titulo='¿Qué acorde suena?',
        enunciado='Escucha el acorde y tócalo. Es un acorde abierto de los básicos (mayor o menor).',
        objetivo={'raiz': raiz, 'calidad': cal, 'trastes': tr}, mostrar='oido',
        pista='Primero decide si suena alegre (mayor) o triste (menor). Luego busca la nota más grave.')

# ---------- Ritmo (patrón en corcheas, 8 casillas por compás, x = tocar) ----------
ritmos = [
  ('Negras a 70', 'x - x - x - x -', 70, 700), ('Negras a 90', 'x - x - x - x -', 90, 800),
  ('Corcheas a 70', 'x x x x x x x x', 70, 900), ('Blanca y negras', 'x - - - x - x -', 80, 850),
  ('Negra con corcheas', 'x - x x x - x x', 80, 1000), ('Galope', 'x - x x x - x x', 100, 1150),
  ('Contratiempo', '- x - x - x - x', 75, 1300), ('Síncopa', 'x - x - - x x -', 85, 1400),
]
for i, (nom, pat, bpm, d) in enumerate(ritmos, 1):
    add(id=f'ri-{i:03d}', tipo='ritmo', tema='ritmo', dificultad=d, titulo=nom,
        enunciado=f'Después de 4 clics de entrada, toca el patrón 2 veces (2 compases) a {bpm} bpm. Rasgueo apagado o una cuerda al aire, lo que prefieras.',
        patron=pat, bpm=bpm, compases=2, pista='Cuenta en voz alta «1 y 2 y 3 y 4 y»: cada casilla es una de esas sílabas.')

json.dump(P, open('aprender/problemas/base.json','w'), ensure_ascii=False, indent=1)
print(len(P), 'problemas')
from collections import Counter; print(Counter(p['tema'] for p in P))
