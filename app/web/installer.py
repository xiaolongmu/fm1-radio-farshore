"""Build the self-contained private FM-1 installer from a versioned package."""
import base64
import hashlib
import json
from pathlib import Path
import shutil
import sys
import tomllib

APP = Path(__file__).resolve().parents[1]
BASE = APP.parent / "base"
sys.path.insert(0, str(BASE / "tools"))
from make_site import product_of, strip_module


def build():
    conf = tomllib.loads((APP / "fm1.toml").read_text(encoding="utf-8"))
    version = conf["version"]
    package = APP / "build" / f"{conf['name']}-{version}.fwsc"
    data = package.read_bytes()
    product = conf["id_prefix"] + "".join(f"{int(n):02d}" for n in version.split("."))
    if product_of(data) != product or b"FELUCCA-LOADER-1" not in data:
        raise ValueError("Expected a matching release package with its update loader")
    meta = dict(version=version, product=product, size=len(data),
                sha256=hashlib.sha256(data).hexdigest())
    web = APP / "web"
    player = (web / "emu/index.html").read_text(encoding="utf-8")
    logo = player[player.index("<svg", player.index("<header>")):player.index("</svg>") + 6]
    lib = "\n".join(strip_module((BASE / "web" / f).read_text(encoding="utf-8"))
                    for f in ("fm1ports.js", "fm1pkg.js", "fm1ota.js"))
    html = (web / "installer.html").read_text(encoding="utf-8")
    for mark, value in {
        "{{LOGO}}": logo,
        "{{LCD}}": base64.b64encode((APP / "docs/img/analog.png").read_bytes()).decode(),
        "{{VERSION}}": version,
        "{{FWSC}}": base64.b64encode(data).decode(),
        "/*META*/": json.dumps(meta),
        "/*LIB*/": lib,
        "/*UI*/": (web / "installer.js").read_text(encoding="utf-8"),
    }.items():
        if html.count(mark) != 1:
            raise ValueError(mark)
        html = html.replace(mark, value)
    out = package.parent / "Radio-Farshore-Installer.html"
    out.write_text(html, encoding="utf-8")
    print(out, product, meta["sha256"])
    return out, package, meta


def site():
    """Assemble a new local site directory. Never publish or replace an existing site."""
    player = APP / "build/emu"
    if not (player / "app.wasm").is_file():
        raise SystemExit("Build the WebAssembly player first.")
    installer, package, meta = build()
    output = APP / "build/site"
    output.mkdir(exist_ok=False)
    (output / "install").mkdir()
    shutil.copyfile(installer, output / "install/index.html")
    shutil.copytree(player, output / "emu", ignore=shutil.ignore_patterns("web", "o2", "*.o", "*.obj"))
    (output / "firmware").mkdir()
    shutil.copyfile(package, output / "firmware" / package.name)
    (output / "firmware/SHA256SUMS").write_text(f"{meta['sha256']}  {package.name}\n", encoding="ascii")
    for folder in (BASE.parent, BASE, BASE / "bsp"):
        dest = output / "licenses" / folder.relative_to(BASE.parent)
        dest.mkdir(parents=True, exist_ok=True)
        for license_file in folder.glob("LICENS*"):
            if license_file.is_file():
                shutil.copy(license_file, dest)
            elif license_file.is_dir():
                shutil.copytree(license_file, dest / license_file.name)
    landing = (APP / "web/landing.html").read_text(encoding="utf-8")
    (output / "index.html").write_text(landing.replace("{{VERSION}}", meta["version"]), encoding="utf-8")
    (output / ".nojekyll").touch()
    print(output)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--site", action="store_true", help="also create a new app/build/site directory")
    if parser.parse_args().site:
        site()
    else:
        build()
