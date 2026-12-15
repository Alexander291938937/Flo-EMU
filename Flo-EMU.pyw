"""Avvio desktop con doppio clic su Windows."""

from pathlib import Path
import subprocess
import sys

if __name__ == "__main__":
    folder = Path(__file__).resolve().parent
    local = folder / ".venv" / "Scripts" / "pythonw.exe"
    if local.is_file() and Path(sys.prefix) != folder / ".venv":
        subprocess.Popen([str(local), "-m", "flo_emu"], cwd=folder)
    else:
        from flo_emu.__main__ import main

        main()
