"""Prepares a version of the port for the launcher's updates (src/launcher/update.hpp).

    python tools/make_release.py <folder> [--platform windows|linux] [files...]

Copies the files (by default build/bin/pixpang.exe and build/bin/pixpang-launcher.exe)
to <folder>/<version>/ and writes <folder>/<platform>.txt, the list the launcher reads.
The version is the one in CMakeLists.txt (PIXPANG_VERSION): bump it, build, run this,
and upload the folder's contents to where PIXPANG_UPDATE_URL points
(https://pix.toms3.cc/releases/port/ by default). Upload <version>/ first and the
.txt last, so nobody sees a version whose files are not there yet.
"""
import argparse
import hashlib
import pathlib
import re
import shutil
import sys

PORT = pathlib.Path(__file__).resolve().parent.parent


def version():
    text = (PORT / "CMakeLists.txt").read_text(encoding="utf-8")
    m = re.search(r'set\(PIXPANG_VERSION "([^"]+)"\)', text)
    if not m:
        sys.exit("PIXPANG_VERSION not found in CMakeLists.txt")
    return m.group(1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("--platform", default="windows", choices=["windows", "linux"])
    ap.add_argument("files", nargs="*")
    a = ap.parse_args()
    exe = ".exe" if a.platform == "windows" else ""
    files = [pathlib.Path(f) for f in a.files] or [PORT / "build/bin" / f"pixpang{exe}",
                                                   PORT / "build/bin" / f"pixpang-launcher{exe}"]
    v = version()
    out = pathlib.Path(a.folder)
    (out / v).mkdir(parents=True, exist_ok=True)
    lines = [f"version={v}"]
    for f in files:
        data = f.read_bytes()
        shutil.copyfile(f, out / v / f.name)
        lines.append(f"archivo={f.name} {len(data)} {hashlib.sha256(data).hexdigest()} {v}/{f.name}")
    (out / f"{a.platform}.txt").write_text("\n".join(lines) + "\n", encoding="utf-8", newline="\n")
    print("\n".join(lines))


main()
