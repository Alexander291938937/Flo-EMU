"""Estrae dal file HTML del progetto il motore PC128 per Node.js."""
import json
from pathlib import Path
import sys

root = Path(__file__).resolve().parent
source = Path(sys.argv[1]) if len(sys.argv) > 1 else root.parent / "index.html"
html = source.read_text(encoding="utf-8")
profiles, _ = json.JSONDecoder().raw_decode(html.split("const profiles=", 1)[1])
start = html.index("var e=Object.defineProperty")
end = html.index("function Ot()", start)
core = html[start:end]
for marker in ("wt=class", "function Dt(", "runFrame(", "function Et("):
    if marker not in core:
        raise ValueError(f"Verificare il motore HTML. Simbolo mancante: {marker}")
hashes = json.dumps(profiles["pc128"]["hashes"])
module = f"""// Generato da sync_core.py con il motore di Florenzi 128.
const model = "pc128", isNR = false;
export const firmwareHashes = {hashes};
{core}
export {{ wt as Machine, Dt as startBinary, Et as parseBinary }};
"""
(root / "florenzi128" / "core.mjs").write_text(module, encoding="utf-8", newline="\n")
