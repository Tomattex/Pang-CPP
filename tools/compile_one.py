"""Runs the compiler command CMake recorded for each given file, writing the
object to a temporary folder. Called by compile.bat (inside the MSVC env)."""
import json
import os
import shlex
import subprocess
import sys
import tempfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
DB = os.path.join(ROOT, "build", "compile_commands.json")


def main(files):
    if not os.path.exists(DB):
        sys.exit("Falta build/compile_commands.json: ejecuta build.bat una vez.")
    with open(DB, encoding="utf-8") as f:
        entries = {os.path.normcase(os.path.abspath(e["file"])): e for e in json.load(f)}
    failed = 0
    out_dir = tempfile.mkdtemp(prefix="fxcompile_")
    for name in files:
        path = os.path.normcase(os.path.abspath(name))
        entry = entries.get(path)
        if not entry:
            print(f"{name}: no esta en compile_commands.json (vuelve a configurar con build.bat)")
            failed += 1
            continue
        args = shlex.split(entry["command"], posix=False)
        obj = os.path.join(out_dir, os.path.basename(name) + ".obj")
        args = [a for a in args if not a.startswith(("/Fo", "-Fo", "/Fd", "-Fd", "/FS"))]
        args += ["/Fo" + obj, "/Fd" + os.path.join(out_dir, "vc.pdb"), "/FS"]
        r = subprocess.run(" ".join(args), cwd=entry["directory"], shell=True)
        failed += r.returncode != 0
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main(sys.argv[1:])
