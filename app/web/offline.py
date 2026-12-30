"""Bundle the built emulator for local use without a web server."""
from base64 import b64encode
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1] / "build"
emu = root / "emu"


def inline(path):
    path = path.resolve()
    path.relative_to(emu)
    if path.suffix == ".wasm":
        return "data:application/wasm;base64," + b64encode(path.read_bytes()).decode()
    # Resolve relative module imports recursively, including the worklet parts.
    def module(match):
        return match[1] + inline(path.parent / match[2]) + '"'
    code = re.sub(r'((?:from |import )")([.]/[^"]+[.]js)"', module, path.read_text(encoding="utf-8"))
    return "data:text/javascript;base64," + b64encode(code.encode()).decode()


def player_html():
    page = (emu / "index.html").read_text(encoding="utf-8")
    for asset in ("app.wasm", "app_worklet.js", "worklet.js", "./app.js"):
        marker = '"' + asset + '"'
        if page.count(marker) != 1:
            raise ValueError("Check emulator asset link: " + asset)
        page = page.replace(marker, '"' + inline(emu / asset) + '"')
    return page


if __name__ == "__main__":
    page = player_html()
    out = root / "Radio-Farshore-Player.html"
    out.write_text(page, encoding="utf-8")
    print(out, out.stat().st_size)
