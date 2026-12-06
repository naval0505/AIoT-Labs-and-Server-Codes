import argparse
import collections
import json
import threading
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path

PORTS = {'SAT-01':'COM3','GND-01':'COM4'}
DEMO = False
lock = threading.Lock()
state = {n: {'port': p, 'connected': False, 'last_seen': 0, 'last_packet': 0, 'telemetry': {}, 'event': 'waiting'} for n,p in PORTS.items()}
logs = collections.deque(maxlen=100)
security_events = collections.Counter()
security_names = {'invalid_packet','sequence_gap','duplicate_or_out_of_order','link_timeout','link_restored','satellite_restarted','mac_mismatch','not_ready','queue_error','channel_error','espnow_error','callback_error'}


def ingest(node, data):
    if data.get('node') != node or not isinstance(data.get('event'),str): return
    now=time.time()
    with lock:
        s=state[node]; s.update(last_seen=now, event=data['event'])
        if data['event'] in ('rx','tx_queued'):
            s.update(last_packet=now,telemetry=data)
        if node=='GND-01' and data['event'] in security_names and data['event']!='not_ready': security_events[data['event']]+=1
        if data['event']!='heartbeat': logs.appendleft({'time':time.strftime('%H:%M:%S'),'node':node,'event':data['event'],'seq':data.get('seq')})

def reader(node, port):
    import serial
    while True:
        try:
            with serial.Serial(port,115200,timeout=1) as ser:
                with lock: state[node]['connected']=True
                buf=b''
                while True:
                    buf+=ser.read_until(b'\n',size=2048)
                    if len(buf)>4096: buf=b''
                    if not buf.endswith(b'\n'): continue
                    line,buf=buf,b''
                    try:
                        data=json.loads(line.decode('utf-8',errors='replace'))
                        if isinstance(data,dict): ingest(node,data)
                    except (ValueError,TypeError): pass
        except (serial.SerialException,OSError) as exc:
            with lock: state[node].update(connected=False,event=str(exc))
            time.sleep(2)

def snapshot():
    with lock:
        now=time.time(); out={}
        for n,s in state.items():
            out[n]={**s,'online':s['connected'] and now-s['last_seen']<6,'radio_fresh':now-s['last_packet']<5}
        return {'nodes':out,'logs':list(logs),'demo':DEMO,'security':{'host':'GND-01','counts':dict(security_events)}}

class Handler(BaseHTTPRequestHandler):
    def do_GET(self):
        if self.path=='/':
            data=Path(__file__).with_name('index.html').read_bytes(); typ='text/html; charset=utf-8'
        elif self.path=='/api/state':
            data=json.dumps(snapshot()).encode(); typ='application/json'
        else: self.send_error(404); return
        self.send_response(200); self.send_header('Content-Type',typ); self.send_header('Cache-Control','no-store'); self.send_header('Content-Length',str(len(data))); self.end_headers(); self.wfile.write(data)
    def log_message(self,*args): pass

if __name__=='__main__':
    parser=argparse.ArgumentParser(); parser.add_argument('--demo',action='store_true'); args=parser.parse_args()
    DEMO = args.demo
    if not args.demo:
        for n,p in PORTS.items(): threading.Thread(target=reader,args=(n,p),daemon=True).start()
    else:
        def demo():
            i=0
            while True:
                i+=1
                for n in PORTS:
                    with lock: state[n]['connected']=True
                    ingest(n,{'node':n,'event':'tx_queued' if n=='SAT-01' else 'rx','seq':i,'session':1,'battery':93.2,'temperature':31.1,'altitude':550,'received':i,'gaps':0})
                time.sleep(1)
        threading.Thread(target=demo,daemon=True).start()
    print('DEMO ONLY' if args.demo else 'Live hardware mode',flush=True)
    print('Open http://127.0.0.1:8000 (Ctrl+C to stop)',flush=True)
    server=ThreadingHTTPServer(('127.0.0.1',8000),Handler)
    try: server.serve_forever()
    except KeyboardInterrupt: pass
    finally: server.server_close()
