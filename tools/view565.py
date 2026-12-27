"""RGB565 test images. view565.py IN.565 OUT.png [SCALE] | view565.py --goldens PNG_DIR OUT_DIR"""
import glob, os, sys
import numpy as np
from PIL import Image
def read(p, w=480):
    a = np.fromfile(p, '<u2').reshape(-1, w).astype(np.uint32); r, g, b = a >> 11, a >> 5 & 63, a & 31
    return Image.fromarray(np.dstack([r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2]).astype(np.uint8))
def write(im, p):
    a = np.asarray(im.convert('RGB')).astype(np.uint16); ((a[..., 0] >> 3) << 11 | (a[..., 1] >> 2) << 5 | a[..., 2] >> 3).astype('<u2').tofile(p)
if __name__ == '__main__':
    if sys.argv[1] == '--goldens':
        for f in glob.glob(sys.argv[2]+'/*.png'): write(Image.open(f), os.path.join(sys.argv[3], os.path.basename(f)[:-4]+'.565'))
    else:
        im = read(sys.argv[1]); k = float(sys.argv[3]) if len(sys.argv) > 3 else 1; im.resize((int(im.width*k), int(im.height*k)), Image.NEAREST).save(sys.argv[2])
