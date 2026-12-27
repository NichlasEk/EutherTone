"""Loopback-only bridge to the SID CPU component. No firmware files served."""
import re
import subprocess
from pathlib import Path
from http.server import BaseHTTPRequestHandler, HTTPServer

ROOT=Path(__file__).resolve().parents[1]
MODEL=ROOT/'.local/model'
HTML=Path(__file__).with_name('index.html').read_text()
SWITCH='x^=[11,23,38,89,186,308,200,464,416][i]'
if HTML.count(SWITCH)!=1:
    raise ValueError('check web template')
HTML=HTML.replace("window.source||'LOKALT PROV'","'UBICOM32  /  SID-SIMULATOR'").replace(
    'function press(k){','''let queue=Promise.resolve()
function press(k){
 queue=queue.then(()=>apply(k)).catch(()=>{
 document.querySelector("pre").textContent="SIMULATORN SVARAR INTE"
 })
}
async function apply(k){''').replace(' h.push(x)\n '+SWITCH,''' const r=await fetch('/switch/'+x+'/'+k,{cache:'no-store'})
 if(!r.ok)throw Error()
 const n=await r.json()
 if(!Number.isInteger(n)||n<0||n>511)throw Error()
 h.push(x)
 x=n''')
if SWITCH in HTML:
    raise ValueError('unexpected host fallback')


class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.headers.get('Host') not in ('127.0.0.1:5160','localhost:5160'):
            return self.send_error(400)
        m=re.fullmatch(r'/switch/([0-9]{1,3})/([1-9])',self.path)
        if self.path=='/':
            payload=HTML.encode()
            mime='text/html; charset=utf-8'
        elif m and int(m[1])<=511:
            sim.stdin.write(f'{m[1]} {m[2]}\n')
            sim.stdin.flush()
            line=sim.stdout.readline()
            if not re.fullmatch(r'BOARD [0-9]{1,3}\n',line):
                return self.send_error(503)
            payload=line[6:].encode()
            mime='application/json'
        else:
            return self.send_error(404)
        self.send_response(200)
        self.send_header('Content-Type',mime)
        self.send_header('Content-Length',str(len(payload)))
        self.send_header('Cache-Control','no-store')
        self.end_headers()
        self.wfile.write(payload)

    def log_message(self,*args):
        pass


if __name__=='__main__':
    args=(MODEL/'addresses').read_text().split()
    with HTTPServer(('127.0.0.1',5160),Handler) as server, subprocess.Popen(
            [MODEL/'sim',ROOT/'.local/tone.bin',*args,'serve'],
            stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True) as sim:
        try:
            for _ in range(3):
                if sim.stdout.readline().strip()=='READY':
                    break
            else:
                raise RuntimeError('SID startup failed')
            print('SID ready at http://127.0.0.1:5160/',flush=True)
            server.serve_forever()
        finally:
            sim.terminate()
