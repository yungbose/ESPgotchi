"""Contact sheet: sheet.py OUT.png COLUMNS WIDTH image... | sheet.py OUT.png COLUMNS WIDTH --video FILE FPS START END"""
import os, subprocess, sys, tempfile, glob
from PIL import Image, ImageDraw
o, c, w = sys.argv[1], int(sys.argv[2]), int(sys.argv[3]); a = sys.argv[4:]
if a[0] == '--video':
    d = tempfile.mkdtemp(); subprocess.run(['ffmpeg', '-loglevel', 'error', '-ss', a[3], '-to', a[4], '-i', a[1], '-vf', f'fps={a[2]}', d+'/%04d.png'], check=True); a = sorted(glob.glob(d+'/*.png'))
s = Image.new('RGB', (c*w, ((len(a)+c-1)//c)*w))
for i, f in enumerate(a): im = Image.open(f).convert('RGB').resize((w, w)); ImageDraw.Draw(im).text((4, 4), os.path.basename(f)[:-4], fill='white'); s.paste(im, (i % c*w, i//c*w))
s.save(o)
