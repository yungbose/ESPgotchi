"""Record real hand movement on the device. Needs the running app.
usage: hand.py start | hand.py save FILE.csv     (columns as in firmware/tests/recordings)"""
import base64, json, struct, sys
from rpc import call, raw

if __name__ == "__main__":
    if sys.argv[1] == "start":
        print(call(9, "start"))
    else:
        total, rows = min(int(call(9, "stop")), 18000), []
        while len(rows) < total:
            d = json.loads(raw("rpc", "7691", "9", "--payload", str(len(rows)))[0])
            b = base64.b64decode(d["response"].get("payload_base64") or "")
            if not b:
                break
            rows += struct.iter_unpack("<6h", b)
        with open(sys.argv[2], "w") as f:
            f.write("t,ax,ay,az,gx,gy,gz\n")
            for i, r in enumerate(rows):
                f.write(f"{i / 100:.2f}," + ",".join(f"{v / 1000:.3f}" for v in r[:3]) + "," + ",".join(f"{v / 10:.1f}" for v in r[3:]) + "\n")
        print(len(rows), "of", total, "| recording again:", call(9, "start"))     # a save must never leave it off
