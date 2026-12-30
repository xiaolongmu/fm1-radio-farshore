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


def guide(package, version):
    """Use the same instructions and illustrations online and offline."""
    import markdown
    readme = (BASE.parent / "README.md").read_text(encoding="utf-8")
    text = readme[readme.index("## First listen"):readme.index("## Development")]
    screens = next(line for line in readme.splitlines() if line.startswith("![Analog receiver]"))
    text = text.replace("## Listening\n", f"## Listening\n\n{screens}\n")
    html = markdown.markdown(text, extensions=["tables", "toc", "sane_lists"])
    html = html.replace(' id="', ' id="manual-').replace('href="#', 'href="#manual-')
    for image in (APP / "docs/img").glob("*.png"):
        data = base64.b64encode(image.read_bytes()).decode()
        html = html.replace(f'src="app/docs/img/{image.name}"', f'src="data:image/png;base64,{data}"')
    template = (APP / "web/guide.html").read_text(encoding="utf-8")
    return (template.replace("{{PACKAGE}}", package.name)
            .replace("{{VERSION}}", version).replace("{{MANUAL}}", html))


def combined(installer, package, version):
    """Mount the standalone installer in a scoped panel beside the live player."""
    from offline import player_html
    web = APP / "web"
    html = installer.read_text(encoding="utf-8")
    css = html.split("<style>")[1].split("</style>")[0]
    css = css.replace(":root{", ":host{").replace("body{", ":host{")
    panel = html[html.index("<main>"):html.index('<script type="module">')]
    module = html[html.index('<script type="module">'):html.index("</body>")]
    tabs = (web / "tabs.html").read_text(encoding="utf-8")
    tabs += guide(package, version)
    script = (web / "tabs.js").read_text(encoding="utf-8")
    extra = f"""
<div id="install-view" role="tabpanel" aria-labelledby="install-tab" hidden></div>
<template id="installer-content"><style>{css}
:host{{display:block;background:none;min-height:0}}
main,footer{{width:100%;max-width:1240px}}
</style>{panel}</template>
<script>{script}</script>
{module}
"""
    page = player_html()
    end = page.index("</aside>", page.index('<aside id="scope"')) + len("</aside>")
    page = page[:end] + "</div>" + page[end:]
    for marker, replacement in [
        ('<div class="model">M-VAVE FM-1<small>VIRTUAL RECEIVER</small></div>', tabs),
        ('<main>', '<div id="play-view" role="tabpanel" aria-labelledby="play-tab"><main>'),
        ('</body>', extra + '</body>'),
    ]:
        if page.count(marker) != 1:
            raise ValueError("Check player template marker " + marker)
        page = page.replace(marker, replacement)
    out = APP / "build/Radio-Farshore.html"
    out.write_text(page, encoding="utf-8")
    print(out)
    return out


def site(output=None):
    """Refresh generated site files without publishing."""
    installer, package, meta = build()
    entry = combined(installer, package, meta["version"])
    output = output or APP / "build/site"
    output.mkdir(exist_ok=True)
    shutil.copyfile(entry, output / "index.html")
    for folder, tab in (("install", "install"), ("emu", "play")):
        (output / folder).mkdir(exist_ok=True)
        (output / folder / "index.html").write_text(
            f'<!doctype html><meta http-equiv="refresh" content="0;url=../index.html#{tab}">'
            f'<a href="../index.html#{tab}">Radio Farshore</a>', encoding="utf-8")
    (output / "firmware").mkdir(exist_ok=True)
    shutil.copyfile(package, output / "firmware" / package.name)
    (output / "firmware/SHA256SUMS").write_text(f"{meta['sha256']}  {package.name}\n", encoding="ascii")
    for folder in (BASE.parent, BASE, BASE / "bsp"):
        dest = output / "licenses" / folder.relative_to(BASE.parent)
        dest.mkdir(parents=True, exist_ok=True)
        for license_file in folder.glob("LICENS*"):
            if license_file.is_file():
                shutil.copy(license_file, dest)
            elif license_file.is_dir():
                shutil.copytree(license_file, dest / license_file.name, dirs_exist_ok=True)
    (output / ".nojekyll").touch()
    print(output)


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--site", action="store_true", help="also refresh the app/build/site directory")
    parser.add_argument("--pages", action="store_true", help="stage the static site in docs/ for GitHub Pages")
    args = parser.parse_args()
    if args.pages:
        site(BASE.parent / "docs")
    elif args.site:
        site()
    else:
        build()
