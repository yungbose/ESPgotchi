"""What the chip can draw, measured on the device: runs each case for 300 frames and prints one line per case."""
import sys, time
from rpc import call
for c in sys.argv[1:] or ['present', 'jpeg', 'blocks1', 'blocks', 'hair1', 'hair']:
    call(2, c)
    for _ in range(40):
        time.sleep(.6); r = call(3)
        if r['frames'] >= 300 and r['case'] == c: break
    v = call(1)
    print(f"{c:8} err={r['err']} quads={r['quads']:5} draw mean/p95/max {r['draw_ms']}  shown fps {v['fps']} mean/p95/max {v['mean_ms']}/{v['p95_ms']}/{v['max_ms']}  send {v['transfer_ms']}  parts {r['parts_ms']}", flush=True)
