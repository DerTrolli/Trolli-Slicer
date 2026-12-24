# replays recorded answers: http + websocket on 7125, static site on 8081
import http.server,json,base64,hashlib,struct,threading,sys,os,time,functools,urllib.parse
R=json.load(open(sys.argv[1])); SITE=sys.argv[2]; seen={}
def note(k):
    if k not in seen: seen[k]=1; print('ask',k,flush=True)
def answer(m,p):
    note(m+(' MISSING' if m not in R and not m.startswith(('server.database','printer.objects','server.connection')) else ''))
    if m=='server.connection.identify': return {'connection_id':1}
    if m=='server.database.get_item':
        ns=p.get('namespace'); d=R['__db'].get(ns)
        if d is None: raise KeyError(ns)
        v=d.get('value')
        if p.get('key'):
            for k in str(p['key']).split('.'): v=v[k]
        return {'namespace':ns,'key':p.get('key'),'value':v}
    if m=='server.database.post_item': return p
    if m in('printer.objects.subscribe','printer.objects.query'):
        o=p.get('objects') or {}; s=R['__objects']['status']
        return {'eventtime':1.0,'status':{k:v for k,v in s.items() if k in o}}
    return R[m]
class H(http.server.SimpleHTTPRequestHandler):
    protocol_version='HTTP/1.1'
    def log_message(self,*a): pass
    def end_headers(self):
        self.send_header('Access-Control-Allow-Origin',self.headers.get('Origin') or '*'); self.send_header('Access-Control-Allow-Headers','*, content-type, x-api-key, authorization'); self.send_header('Access-Control-Allow-Private-Network','true'); super().end_headers()
    def js(self,o,c=200):
        b=json.dumps(o).encode(); self.send_response(c); self.send_header('Content-Type','application/json'); self.send_header('Content-Length',str(len(b))); self.end_headers(); self.wfile.write(b)
    def do_OPTIONS(self): self.send_response(204); self.send_header('Access-Control-Allow-Methods','*'); self.send_header('Content-Length','0'); self.end_headers()
    def do_POST(self): self.js({'result':'ok'})
    def do_GET(self):
        u=urllib.parse.urlparse(self.path); q=dict(urllib.parse.parse_qsl(u.query,keep_blank_values=True))
        if u.path=='/websocket': return self.ws()
        if u.path=='/access/oneshot_token': return self.js({'result':'TEST'})
        m=u.path.strip('/').replace('/','.'); m={'server.database.item':'server.database.get_item','server.files.directory':'server.files.get_directory'}.get(m,m)
        if m.split('.')[0] in('server','printer','machine','access'):
            try: return self.js({'result':answer(m,q)})
            except Exception as e: return self.js({'error':{'code':404,'message':str(e)}},404)
        super().do_GET()
    def ws(self):
        print(time.strftime('%T'),'WEBSOCKET CONNECTED',flush=True); k=base64.b64encode(hashlib.sha1((self.headers['Sec-WebSocket-Key']+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').encode()).digest()).decode()
        self.wfile.write(('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: '+k+'\r\n\r\n').encode()); self.wfile.flush(); self.close_connection=True
        L=threading.Lock()
        def send(o):
            b=json.dumps(o).encode(); n=len(b); h=b'\x81'+(bytes([n]) if n<126 else b'\x7e'+struct.pack('>H',n) if n<65536 else b'\x7f'+struct.pack('>Q',n))
            with L: self.wfile.write(h+b); self.wfile.flush()
        def tick():
            try:
                i=0
                while True:
                    time.sleep(1); i+=1
                    s=R['__objects']['status']; send({'jsonrpc':'2.0','method':'notify_status_update','params':[{k:s[k] for k in s if k in('extruder','heater_bed','toolhead','virtual_sdcard','print_stats','display_status','motion_report','gcode_move')},1.0+i]})
                    send({'jsonrpc':'2.0','method':'notify_proc_stat_update','params':[R['machine.proc_stats']]})
            except Exception: pass
        threading.Thread(target=tick,daemon=True).start()
        def rd(n):
            b=self.rfile.read(n)
            if len(b)<n: raise EOFError
            return b
        try:
            while True:
                a,b=rd(2); n=b&127
                if n==126: n=struct.unpack('>H',rd(2))[0]
                elif n==127: n=struct.unpack('>Q',rd(8))[0]
                mk=rd(4); d=bytes(x^mk[i%4] for i,x in enumerate(rd(n)))
                if a&15==8: return
                if a&15!=1: continue
                j=json.loads(d)
                for x in (j if isinstance(j,list) else [j]):
                    if 'id' not in x: continue
                    try: send({'jsonrpc':'2.0','id':x['id'],'result':answer(x['method'],x.get('params') or {})})
                    except Exception as e: send({'jsonrpc':'2.0','id':x['id'],'error':{'code':404,'message':str(e)}})
        except Exception: pass
H.extensions_map={**http.server.SimpleHTTPRequestHandler.extensions_map,'.js':'text/javascript','.mjs':'text/javascript','.wasm':'application/wasm'}
def start(): 
    for port in (7125,8081):
        s=http.server.ThreadingHTTPServer(('127.0.0.1',port),functools.partial(H,directory=SITE)); s.daemon_threads=True; threading.Thread(target=s.serve_forever,daemon=True).start()
if __name__=='__main__':
    start(); print('up',flush=True)
    while True: time.sleep(1)
