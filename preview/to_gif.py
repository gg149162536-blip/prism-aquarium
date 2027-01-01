# python to_gif.py frames.raw out.gif sheet.png
import sys
import numpy as np
from PIL import Image
a = np.fromfile(sys.argv[1], dtype='>u2').reshape(-1, 240, 240).astype(np.uint32)
rgb = np.stack([(a >> 11) * 255 // 31, ((a >> 5) & 63) * 255 // 63, (a & 31) * 255 // 31], -1).astype(np.uint8)
im = [Image.fromarray(f) for f in rgb]
im[0].save(sys.argv[2], save_all=True, append_images=im[1:], duration=100, loop=0)
pick = [10, 35, 50, 70, 90, 170]
s = Image.new('RGB', (3 * 366, 2 * 366), (60, 60, 60))
for k, i in enumerate(pick):
    s.paste(im[i].resize((360, 360), Image.NEAREST), (k % 3 * 366 + 3, k // 3 * 366 + 3))
s.save(sys.argv[3])
