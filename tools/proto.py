"""Exact 480x480 frames from the approved prototype. proto.py OUT_DIR 'name|javascript' ...   (runs in parallel)
The page is held still; use __sim(steps, shake, tiltx, tilty), __stroke(x,y,dx,dy,n), __pick(name) and draw state as design/check.sh does."""
import base64, concurrent.futures as cf, os, re, subprocess, sys, tempfile
D = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'design', 'prototype')
CH = '/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'
def shot(out, name, js):
    s = open(D+'/index.html').read().replace('</body>', '''<script>window.__hold=1;addEventListener("load",()=>setTimeout(()=>{let r;try{r=JSON.stringify(eval(%r))}catch(e){r="ERR "+e.stack}
document.body.innerHTML='<pre id=dbg></pre><pre id=png>'+(window.__c||document.getElementById("c")).toDataURL("image/png")+'</pre>';document.getElementById("dbg").textContent=r},700))</script></body>''' % ('window.__c=document.getElementById("c");'+js))
    s = re.sub(r'<link rel="stylesheet"[^>]*>', '', s); t = f'{D}/_p_{name}.html'; open(t, 'w').write(s)
    try:
        with tempfile.TemporaryDirectory() as u:
            r = subprocess.run([CH, '--headless=new', '--disable-gpu', '--no-first-run', '--user-data-dir='+u, '--allow-file-access-from-files', '--virtual-time-budget=4000', '--dump-dom', 'file://'+os.path.abspath(t)], capture_output=True, text=True, timeout=90)
    finally: os.remove(t)
    m = re.search(r'<pre id="png">data:image/png;base64,([^<]+)', r.stdout); d = re.search(r'<pre id="dbg">([^<]*)', r.stdout)
    if not m: return name, 'no frame'
    os.makedirs(out, exist_ok=True); open(f'{out}/{name}.png', 'wb').write(base64.b64decode(m[1])); return name, d and d[1]
if __name__ == '__main__':
    with cf.ThreadPoolExecutor(4) as e:
        for r in e.map(lambda a: shot(sys.argv[1], *a.split('|', 1)), sys.argv[2:]): print(*r)
