"""Converts the exported PPM sheets in one folder to PNG files in another."""
import sys
from pathlib import Path

from PIL import Image

src, dst = Path(sys.argv[1]), Path(sys.argv[2])
for f in sorted(src.glob("*.ppm")):
    Image.open(f).save(dst / (f.stem + ".png"))
