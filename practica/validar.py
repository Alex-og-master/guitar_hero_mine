#!/usr/bin/env python3
"""Comprueba que un día de práctica (practica/dias/AAAA-MM-DD.json) cumple el formato de GUIA.md."""
import json
import re
import sys
from pathlib import Path

TIPOS = {"calentamiento", "acordes", "ritmo", "escalas", "tecnica", "riff", "oido", "reto", "repaso"}
SUBDIVISIONES = {"negras", "corcheas", "tresillos", "semicorcheas"}
CUERDAS = ["e", "B", "G", "D", "A", "E"]
SONIDOS = {
    "Limpio / Cristalino", "Limpio / Cálido (jazz)", "Limpio / Funk",
    "Blues / Blues suave", "Blues / Blues sucio",
    "Rock / Rock clásico", "Rock / Estilo AC/DC", "Rock / Indie",
    "Hard rock / Hard rock", "Hard rock / Solos con sustain",
    "Metal / Metal clásico (80s)", "Metal / Metal moderno", "Metal / Nu metal",
}
SIMBOLOS_TAB = re.compile(r"^[0-9\-|hpbr/\\~x.() ]*$")


def errores_tab(tab, donde):
    errs = []
    lineas = tab.get("lineas")
    if not isinstance(lineas, list) or len(lineas) != 6:
        return [f"{donde}: una tab necesita exactamente 6 líneas"]
    largo = len(lineas[0])
    for i, (linea, cuerda) in enumerate(zip(lineas, CUERDAS)):
        if not linea.startswith(cuerda + "|"):
            errs.append(f"{donde}: la línea {i + 1} debe empezar por '{cuerda}|' (orden e B G D A E)")
        if len(linea) != largo:
            errs.append(f"{donde}: la línea {i + 1} mide {len(linea)} y la primera {largo}; deben medir lo mismo")
        if not SIMBOLOS_TAB.match(linea[2:]):
            raros = sorted(set(c for c in linea[2:] if not SIMBOLOS_TAB.match(c)))
            errs.append(f"{donde}: símbolos no válidos en la línea {i + 1}: {''.join(raros)}")
    # Las barras de compás deben coincidir en todas las cuerdas
    barras = [{j for j, c in enumerate(l) if c == "|"} for l in lineas]
    if any(b != barras[0] for b in barras):
        errs.append(f"{donde}: las barras de compás '|' no están en la misma columna en todas las cuerdas")
    if not any(re.search(r"\d", l[2:]) for l in lineas):
        errs.append(f"{donde}: la tab no tiene ninguna nota")
    return errs


def errores_acorde(ac, donde):
    errs = []
    if not ac.get("nombre"):
        errs.append(f"{donde}: falta el nombre del acorde")
    t = str(ac.get("trastes", ""))
    partes = t.split("-") if "-" in t else list(t)
    if len(partes) != 6:
        errs.append(f"{donde}: 'trastes' necesita 6 valores (6.ª a 1.ª), tiene {len(partes)}: {t!r}")
    for p in partes:
        if p != "x" and not (p.isdigit() and 0 <= int(p) <= 22):
            errs.append(f"{donde}: valor de traste no válido {p!r}")
    return errs


def validar(ruta):
    errs = []
    try:
        d = json.loads(Path(ruta).read_text(encoding="utf-8"))
    except Exception as e:  # noqa: BLE001
        return [f"no es un JSON válido: {e}"]

    for campo in ("fecha", "dia", "tema", "minutos", "resumen", "ejercicios"):
        if campo not in d:
            errs.append(f"falta el campo '{campo}'")
    if errs:
        return errs
    if not re.fullmatch(r"\d{4}-\d{2}-\d{2}", d["fecha"]):
        errs.append("'fecha' debe ser AAAA-MM-DD")
    if Path(ruta).stem != d["fecha"]:
        errs.append(f"el archivo se llama {Path(ruta).name} pero la fecha es {d['fecha']}")
    if not isinstance(d["ejercicios"], list) or not 3 <= len(d["ejercicios"]) <= 5:
        errs.append("tiene que haber entre 3 y 5 ejercicios")
        return errs

    total = 0
    for n, ej in enumerate(d["ejercicios"], 1):
        donde = f"ejercicio {n} ({ej.get('titulo', 'sin título')})"
        for campo in ("titulo", "tipo", "minutos", "objetivo", "pasos"):
            if campo not in ej:
                errs.append(f"{donde}: falta '{campo}'")
        if ej.get("tipo") not in TIPOS:
            errs.append(f"{donde}: tipo {ej.get('tipo')!r} no válido ({', '.join(sorted(TIPOS))})")
        if ej.get("sonido") and ej["sonido"] not in SONIDOS:
            errs.append(f"{donde}: sonido {ej['sonido']!r} no existe en el Ampli")
        total += ej.get("minutos", 0)
        if "bpm" in ej:
            b = ej["bpm"]
            if not (30 <= b.get("inicio", 0) <= 240 and 30 <= b.get("objetivo", 0) <= 240):
                errs.append(f"{donde}: bpm fuera de rango (30–240)")
            if b.get("subdivision", "negras") not in SUBDIVISIONES:
                errs.append(f"{donde}: subdivisión no válida")
        for k, tab in enumerate(ej.get("tabs", []), 1):
            errs += errores_tab(tab, f"{donde}, tab {k}")
        for k, ac in enumerate(ej.get("acordes", []), 1):
            errs += errores_acorde(ac, f"{donde}, acorde {k}")
    if abs(total - d["minutos"]) > 3:
        errs.append(f"los ejercicios suman {total} min y el día dice {d['minutos']}")
    return errs


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("uso: validar.py practica/dias/AAAA-MM-DD.json [...]")
        sys.exit(2)
    mal = False
    for ruta in sys.argv[1:]:
        e = validar(ruta)
        if e:
            mal = True
            print(f"{ruta}: FALLO")
            for x in e:
                print("  -", x)
        else:
            print(f"{ruta}: OK")
    sys.exit(1 if mal else 0)
