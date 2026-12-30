"""Exercise the panel scripts and compare documented images to the host LCD."""
import os
from pathlib import Path
import subprocess
import tempfile

from PIL import Image

app = Path(__file__).resolve().parent
exe = app / "build" / "host" / ("radio-farshore_host.exe" if os.name == "nt" else "radio-farshore_host")
env = {k: v for k, v in os.environ.items() if not k.startswith("RADIO_")}
env.update(RADIO_SEED="12345", RADIO_DIAL="1")
with tempfile.TemporaryDirectory(dir=app / "build") as folder:
    out = Path(folder)
    for script in sorted((app / "panel").glob("*.txt")):
        subprocess.run([exe, script, out], env=env, check=True, timeout=30)
        for line in script.read_text().splitlines():
            if line.startswith("shot "):
                with Image.open(out / line.split()[1]) as frame:
                    assert frame.size == (240, 240) and frame.getbbox(), line
    for ref in (app / "docs" / "img").glob("*.png"):
        with Image.open(ref) as original, Image.open(out / ref.name) as current:
            assert original.convert("RGB").tobytes() == current.convert("RGB").tobytes(), ref
    print(len(list(out.glob("*.png"))), "LCD captures verified")
