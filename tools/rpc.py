"""Remote test commands for the running app. One gateway session, many calls. One program at a time may do this.
usage: rpc.py METHOD [TEXT], or import call(). Settings as in tools/dev.sh."""
import base64, json, os, subprocess, sys
W = os.environ.get('MOSAICO_WORKSPACE', os.path.expanduser('~/esp/esp-mosaico-vibe'))
P = os.path.join(os.environ.get('LEBU_BUILD', os.path.expanduser('~/esp/lebu-build')), 'firmware')
ENV = dict(os.environ); ENV.setdefault('IDF_PATH', os.path.expanduser('~/esp/esp-idf-mosaico'))
if os.path.exists('/etc/ssl/cert.pem'): ENV.setdefault('SSL_CERT_FILE', '/etc/ssl/cert.pem'); ENV.setdefault('REQUESTS_CA_BUNDLE', '/etc/ssl/cert.pem')
def raw(*a):
    r = subprocess.run([sys.executable, W+'/mosaico.py', '--workspace', W, '--json', 'iris', *a, '--project', P], capture_output=True, text=True, env=ENV)
    return r.stdout, r.stderr
def call(method, text='', hexed=None):
    a = ['rpc', '7691', str(method)] + (['--payload-hex', hexed] if hexed else ['--payload', text])
    out, err = raw(*a)
    d = json.loads(out)
    if not d.get('ok'): raise RuntimeError(json.dumps(d)[:600])
    s = base64.b64decode(d['response'].get('payload_base64') or '').decode(errors='replace')
    try: return json.loads(s)
    except ValueError: return s
if __name__ == '__main__':
    a = sys.argv[1:]
    print(json.dumps(call(a[0], a[1] if len(a) > 1 else '')))
