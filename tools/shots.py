#!/usr/bin/env python3
"""shots.py folder: the tests' pictures of the Chat page (*.bgrx, 384 x 640, B G R x) as .png."""
import glob, os, sys
from PIL import Image
for f in sorted(glob.glob(os.path.join(sys.argv[1], '*.bgrx'))):
    Image.frombytes('RGB', (384, 640), open(f, 'rb').read(), 'raw', 'BGRX').save(f[:-5] + '.png'); os.remove(f); print(f[:-5] + '.png')
