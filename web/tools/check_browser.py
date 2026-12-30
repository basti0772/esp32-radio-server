"""Opt-in 4r browser smoke test on loopback only. No packages downloaded."""
import argparse
import gzip
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
import subprocess
import tempfile
import threading
from build_web import resources, ROOT

CHECK = b"""
const doc=document.querySelector('iframe').contentDocument;
const by=id=>doc.getElementById(id);
function check(ok,msg) {if(!ok) throw Error(msg)}
check(doc.documentElement.scrollWidth<=doc.documentElement.clientWidth,'overflow');
check(by('station').textContent==='Nordwelle','initial');
check(doc.querySelectorAll('#keys button').length===6,'keys');
check([...doc.images].every(i=>i.naturalWidth>0),'svg');
by('next').click();
check(by('station').textContent==='Studio Rot','next');
by('heart').click();
check(by('keys').childElementCount===5,'favorites');
by('play').click();
check(by('state').textContent==='Gestoppt','stop');
by('volume').value=73;
by('volume').dispatchEvent(new Event('input'));
check(doc.querySelector('output').value==='73','slider');
const nav=doc.querySelectorAll('nav button');
check(nav.length===7,'nav');
for(let i=1;i<7;i++){
  nav[i].click();
  check(!by('other').hidden && by('results').childElementCount,'view');
  check(doc.documentElement.scrollWidth<=doc.documentElement.clientWidth,'view overflow');
}
nav[3].click();
by('query').value='Jazz';
by('query').dispatchEvent(new Event('input'));
check(by('results').childElementCount===1,'search');
by('results').firstChild.click();
check(!by('radio').hidden,'return');
document.body.dataset.result='pass';
"""

def run(browser, port, screenshots):
    assets={"/"+p:(m,d) for p,m,_,d in resources(ROOT/"web/src")}
    unexpected=[]
    class Handler(BaseHTTPRequestHandler):
        def log_message(self,*args):
            pass

        def do_GET(self):
            if self.path.startswith("/check/"):
                width=int(self.path.split("/")[-1])
                html=(f'<body style="margin:0;background:#0c1016"><iframe style="border:0" '
                      f'width="{width}" height="{1400 if width<500 else 940}" src="/index.html"></iframe>'
                      '<script>window.onload=()=>{try{'+CHECK.decode()+
                      '}catch(e){document.body.dataset.error=e.message}}</script></body>')
                mime,data="text/html; charset=utf-8",gzip.compress(html.encode())
            elif self.path=="/favicon.ico":
                self.send_response(204)
                self.end_headers()
                return
            elif self.path in assets:
                mime,data=assets[self.path]
            else:
                unexpected.append(self.path)
                self.send_error(404)
                return
            self.send_response(200)
            self.send_header("Content-Type",mime)
            self.send_header("Content-Length",str(len(data)))
            self.send_header("Content-Encoding","gzip")
            self.end_headers()
            for i in range(0,len(data),512):
                self.wfile.write(data[i:i+512])

    with ThreadingHTTPServer(("127.0.0.1",port),Handler) as server:
        threading.Thread(target=server.serve_forever,daemon=True).start()
        try:
            for width in (360,1280):
                with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
                    args=[browser,"--headless","--disable-gpu","--no-first-run",
                          "--disable-background-networking","--disable-extensions",
                          "--host-resolver-rules=MAP * ~NOTFOUND, EXCLUDE 127.0.0.1","--no-proxy-server",
                          "--hide-scrollbars","--user-data-dir="+profile,
                          "--window-size="+str(max(width,560))+",1400","--dump-dom",
                          f"http://127.0.0.1:{port}/check/{width}"]
                    result=subprocess.run(args,capture_output=True,timeout=180,check=True)
                    if b'data-result="pass"' not in result.stdout or unexpected:
                        raise RuntimeError((result.stdout[:300],unexpected,result.stderr[-500:]))
                    print(width,"CSS px OK",flush=True)
                    if screenshots:
                        target = screenshots.resolve()/f"radio-{width}.png"
                        args[-2]="--screenshot="+str(target)
                        subprocess.run(args,capture_output=True,timeout=180,check=True)
                        if not target.is_file():
                            raise RuntimeError("Missing browser screenshot")
        finally:
            server.shutdown()


if __name__=="__main__":
    cli=argparse.ArgumentParser()
    cli.add_argument("browser")
    cli.add_argument("--port",type=int,default=9000)
    cli.add_argument("--screenshots",type=Path)
    options=cli.parse_args()
    run(options.browser,options.port,options.screenshots)
