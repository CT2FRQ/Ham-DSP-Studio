#!/usr/bin/env python3
"""Gera os .ts (e, com lrelease, os .qm) a partir de Traducoes/catalog.json.

Cada entrada: texto original -> {lingua: tradução}. Se faltar uma língua,
usa-se en_GB e, se também faltar, o próprio texto original.
Uso: python3 gerar_traducoes.py [caminho/para/lrelease]
"""
import json, os, subprocess, sys
from xml.sax.saxutils import escape
HERE = os.path.dirname(os.path.abspath(__file__))
LANGS = ["pt_PT", "en_GB", "fr_FR", "es_ES", "de_DE", "it_IT", "nl_NL", "pl_PL"]
cat = json.load(open(os.path.join(HERE, "catalog.json"), encoding="utf-8"))
for lang in LANGS:
    out = ['<?xml version=\'1.0\' encoding=\'utf-8\'?>', f'<TS version="2.1" language="{lang}" sourcelanguage="en_GB">']
    for ctx in ("MainWindow", "ScopeWidget"):
        out.append("  <context>"); out.append(f"    <name>{ctx}</name>")
        for src in sorted(cat):
            e = cat[src]
            tr = e.get(lang) or (e.get("en_GB") if lang != "pt_PT" else None) or src
            out += ["    <message>", f"      <source>{escape(src)}</source>", f"      <translation>{escape(tr)}</translation>", "    </message>"]
        out.append("  </context>")
    out.append("</TS>")
    path = os.path.join(HERE, lang + ".ts")
    open(path, "w", encoding="utf-8").write("\n".join(out) + "\n")
    if len(sys.argv) > 1:
        subprocess.run([sys.argv[1], "-silent", path, "-qm", os.path.join(HERE, lang + ".qm")], check=True)
print(len(cat), "textos;", "qm gerados" if len(sys.argv) > 1 else "só .ts (passar o lrelease para gerar .qm)")
