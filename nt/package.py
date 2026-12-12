"""Bundle the inspected hardware plugin and playing guide for a GitHub release."""
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import zipfile


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


version = Path("../VERSION").read_text().strip()
if not re.fullmatch(r"\d+\.\d+\.\d+(?:-[\w.-]+)?", version):
    raise SystemExit("Invalid VERSION")
commit = output("git", "rev-parse", "HEAD")
release = Path(".build/release")
with tempfile.TemporaryDirectory(dir=".build") as directory:
    stage = Path(directory)
    obj = stage / "Beau.o"
    shutil.copyfile(".build/Beau.o", obj)
    archive = stage / f"Beau-v{version}.zip"
    name = "programs/plug-ins/Beau.o"
    with zipfile.ZipFile(archive, "w") as package:
        entry = zipfile.ZipInfo(name)
        entry.external_attr = 0o100644 << 16
        package.writestr(entry, obj.read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(archive) as package:
        if package.namelist() != [name] or package.read(name) != obj.read_bytes():
            raise SystemExit("Invalid SD archive")

    pdf = stage / f"Beau-Manual-v{version}.pdf"
    html = output("pandoc", "-f", "gfm", "-t", "html5", "README.md")
    header = f'<html lang="en"><meta charset="utf-8"><title>BEAU v{version} | Playing guide</title>'
    header += f'<style>@page {{ @top-left {{ content: "BEAU    /    v{version}" }} }}</style>'
    subprocess.run(["weasyprint", "-s", "manual.css", "-", pdf], check=True,
                   input=header + "<body>" + html + "</body></html>", text=True)
    pages = output("pdftotext", pdf, "-").split("\f")
    headings = ["Getting started", "Bow", "Routing", "Body and outputs", "MIDI and expression"]
    if "0–100%" not in pages[1] or "±5 V" not in pages[3]:
        raise SystemExit("Check the manual text encoding")
    if len(pages) != len(headings) or any(h not in p for p, h in zip(pages, headings)):
        raise SystemExit("Check the manual pagination")

    provenance = dict(version=version, commit=commit, guid="ThBo",
                      sdk=Path("api-revision").read_text().strip(),
                      compiler=output("arm-none-eabi-g++", "--version").splitlines()[0],
                      objectBytes=obj.stat().st_size, objectSha256=digest(obj))
    (stage / "provenance.json").write_text(json.dumps(provenance, indent=2) + "\n")
    sums = "".join(f"{digest(f)}  {f.name}\n" for f in sorted(stage.iterdir()))
    (stage / "SHA256SUMS").write_text(sums)
    if release.exists():
        shutil.rmtree(release)
    stage.rename(release)
