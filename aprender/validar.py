#!/usr/bin/env python3
"""Comprueba los archivos de problemas (aprender/problemas/*.json) y las clases (aprender/clases.json).

Uso: python3 aprender/validar.py            → todo
     python3 aprender/validar.py ARCHIVO...  → solo esos (pero los id se comparan con toda la biblioteca)
"""
import json
import re
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parent
TIPOS = {"nota", "secuencia", "bend", "oido", "acorde", "ritmo"}
TEMAS = {"mastil", "acordes", "escalas", "frases", "tecnica", "ritmo", "oido"}
NOMBRES = ["Do", "Do♯", "Re", "Re♯", "Mi", "Fa", "Fa♯", "Sol", "Sol♯", "La", "La♯", "Si"]
CALIDADES = {"mayor": [0, 4, 7], "menor": [0, 3, 7]}
AIRE = {6: 40, 5: 45, 4: 50, 3: 55, 2: 59, 1: 64}
CUERDAS = ["e", "B", "G", "D", "A", "E"]
SONIDOS = {
    "Limpio / Cristalino", "Limpio / Cálido (jazz)", "Limpio / Funk", "Blues / Blues suave", "Blues / Blues sucio",
    "Rock / Rock clásico", "Rock / Estilo AC/DC", "Rock / Indie", "Hard rock / Hard rock", "Hard rock / Solos con sustain",
    "Metal / Metal clásico (80s)", "Metal / Metal moderno", "Metal / Nu metal",
}


def nombre_a_pc(n):
    n = n.replace("#", "♯")
    return NOMBRES.index(n) if n in NOMBRES else None


def notas_tab(lineas):
    """[(columna, cuerda, traste)] de una tab."""
    out = []
    for i, l in enumerate(lineas):
        cuerpo = l[2:]
        for m in re.finditer(r"\d+", cuerpo):
            out.append((m.start(), i + 1, int(m.group())))
    return sorted(out)


def errores_tab(lineas, donde, monofonica=True):
    e = []
    if not isinstance(lineas, list) or len(lineas) != 6:
        return [f"{donde}: la tab necesita 6 líneas (e B G D A E)"]
    largo = len(lineas[0])
    for i, (l, c) in enumerate(zip(lineas, CUERDAS)):
        if not l.startswith(c + "|"):
            e.append(f"{donde}: la línea {i + 1} debe empezar por '{c}|'")
        if len(l) != largo:
            e.append(f"{donde}: la línea {i + 1} mide {len(l)} y la primera {largo}")
        if not re.fullmatch(r"[0-9\-|hpbr/\\~x]*", l[2:]):
            e.append(f"{donde}: símbolos raros en la línea {i + 1}")
    barras = [{j for j, ch in enumerate(l) if ch == "|"} for l in lineas]
    if any(b != barras[0] for b in barras):
        e.append(f"{donde}: las barras '|' no coinciden en todas las cuerdas")
    ns = notas_tab(lineas)
    if not ns:
        e.append(f"{donde}: la tab no tiene notas")
    for col, cuerda, traste in ns:
        if traste > 22:
            e.append(f"{donde}: traste {traste} imposible")
    if monofonica:
        cols = [c for c, _, _ in ns]
        # Dos números que se solapan en columnas (p. ej. «10» en una cuerda y «2» debajo) cuentan como a la vez
        ocupadas = {}
        for col, cuerda, traste in ns:
            for k in range(col, col + len(str(traste))):
                if k in ocupadas and ocupadas[k] != cuerda:
                    e.append(f"{donde}: dos notas a la vez en la columna {k}; aquí las frases son de una nota cada vez")
                    break
                ocupadas[k] = cuerda
        if len(set(cols)) != len(cols):
            pass
    return e


def midis_acorde(trastes):
    partes = trastes.split("-") if "-" in trastes else list(trastes)
    if len(partes) != 6:
        return None
    out = []
    for i, p in enumerate(partes):
        if p == "x":
            continue
        if not p.isdigit():
            return None
        out.append(AIRE[6 - i] + int(p))
    return out


def validar_problema(p, donde):
    e = []
    for campo in ("id", "tipo", "tema", "dificultad", "titulo", "enunciado"):
        if campo not in p:
            e.append(f"{donde}: falta '{campo}'")
    if e:
        return e
    if p["tipo"] not in TIPOS:
        e.append(f"{donde}: tipo {p['tipo']!r} no válido")
    if p["tema"] not in TEMAS:
        e.append(f"{donde}: tema {p['tema']!r} no válido")
    if not (400 <= p["dificultad"] <= 2000):
        e.append(f"{donde}: dificultad fuera de 400–2000")
    if p.get("sonido") and p["sonido"] not in SONIDOS:
        e.append(f"{donde}: sonido {p['sonido']!r} no existe en el Ampli")
    t = p["tipo"]
    o = p.get("objetivo", {})
    if t == "nota":
        if not (("cuerda" in o and ("traste" in o or "nota" in o)) or "nota" in o):
            e.append(f"{donde}: 'objetivo' necesita cuerda+traste, cuerda+nota o nota")
        if "nota" in o and nombre_a_pc(o["nota"]) is None:
            e.append(f"{donde}: nota {o['nota']!r} no válida (Do, Do♯, Re…)")
    if t == "secuencia":
        e += errores_tab(p.get("tab"), donde)
        if len(notas_tab(p.get("tab", []))) < 2:
            e.append(f"{donde}: una frase necesita al menos 2 notas")
    if t == "bend":
        if not all(k in o for k in ("cuerda", "traste", "semitonos")):
            e.append(f"{donde}: el bend necesita objetivo con cuerda, traste y semitonos")
        elif o["semitonos"] not in (1, 2):
            e.append(f"{donde}: semitonos tiene que ser 1 o 2")
        if "tab" in p:
            e += errores_tab(p["tab"], donde)
    if t == "oido":
        if "notas" in p:
            if not all(isinstance(m, int) and 40 <= m <= 88 for m in p["notas"]):
                e.append(f"{donde}: notas MIDI fuera del rango de la guitarra (40–88)")
        elif "tab" in p:
            e += errores_tab(p["tab"], donde)
        else:
            e.append(f"{donde}: un problema de oído necesita 'notas' (MIDI) o 'tab'")
    if t == "acorde":
        pc = nombre_a_pc(o.get("raiz", ""))
        if pc is None:
            e.append(f"{donde}: raíz {o.get('raiz')!r} no válida")
        if o.get("calidad") not in CALIDADES:
            e.append(f"{donde}: calidad tiene que ser 'mayor' o 'menor' (el reconocedor solo distingue esas)")
        ms = midis_acorde(str(o.get("trastes", "")))
        if ms is None:
            e.append(f"{donde}: 'trastes' no válido (6 valores de la 6.ª a la 1.ª)")
        elif pc is not None and o.get("calidad") in CALIDADES:
            esperadas = {(pc + iv) % 12 for iv in CALIDADES[o["calidad"]]}
            suenan = {m % 12 for m in ms}
            if suenan != esperadas:
                e.append(f"{donde}: los trastes {o['trastes']} no forman {o['raiz']} {o['calidad']} "
                         f"(suenan {sorted(NOMBRES[x] for x in suenan)})")
        if p.get("mostrar", "diagrama") not in ("diagrama", "oido"):
            e.append(f"{donde}: 'mostrar' tiene que ser 'diagrama' u 'oido'")
    if t == "ritmo":
        pat = str(p.get("patron", "")).split()
        if len(pat) != 8 or any(x not in ("x", "-") for x in pat):
            e.append(f"{donde}: el patrón son 8 casillas (corcheas) con 'x' o '-'")
        elif "x" not in pat:
            e.append(f"{donde}: el patrón no tiene ningún golpe")
        if not (50 <= p.get("bpm", 0) <= 160):
            e.append(f"{donde}: bpm fuera de 50–160")
        if not (1 <= p.get("compases", 2) <= 4):
            e.append(f"{donde}: compases tiene que estar entre 1 y 4")
    return e


def main(archivos):
    errores = []
    indice = json.loads((RAIZ / "problemas" / "indice.json").read_text(encoding="utf-8"))
    todos = {}
    for a in indice["archivos"]:
        ruta = RAIZ / "problemas" / a
        if not ruta.exists():
            errores.append(f"indice.json: falta el archivo {a}")
            continue
        try:
            lista = json.loads(ruta.read_text(encoding="utf-8"))
        except Exception as ex:  # noqa: BLE001
            errores.append(f"{a}: JSON no válido: {ex}")
            continue
        for p in lista:
            pid = p.get("id")
            if pid in todos:
                errores.append(f"{a}: id repetido {pid!r} (ya está en {todos[pid]})")
            todos[pid] = a
            if not archivos or any(Path(x).name == a for x in archivos):
                errores += validar_problema(p, f"{a} · {pid}")
    for x in archivos:
        if Path(x).name not in indice["archivos"]:
            errores.append(f"{x}: no está en problemas/indice.json")
    # Clases: que sus problemas existan
    clases = json.loads((RAIZ / "clases.json").read_text(encoding="utf-8"))
    for c in clases:
        for ref in c["problemas"]:
            if isinstance(ref, str) and ref not in todos:
                errores.append(f"clases.json · {c['id']}: el problema {ref!r} no existe")
    print(f"{len(todos)} problemas en {len(indice['archivos'])} archivos, {len(clases)} clases")
    for x in errores:
        print("  -", x)
    print("OK" if not errores else f"{len(errores)} ERRORES")
    return 1 if errores else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
