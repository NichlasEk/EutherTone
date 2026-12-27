"""Exercise the UI through a simulated cable or an independent libslirp DHCP
server and real Firefox HTTP requests to loopback. Neither touches the LAN."""
from contextlib import contextmanager
import os
import subprocess
import sys
from urllib.parse import urlsplit
from playwright.sync_api import sync_playwright
from test_link import board, Client

@contextmanager
def connection():
    reset='--reset' in sys.argv
    if '--router' in sys.argv:
        args=['.local/model/lan-sim','--router']
        if reset: args.append('--reset')
        proc=subprocess.Popen(args,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,text=True)
        try:
            for line in proc.stderr:
                print(line,end='',flush=True)
                if 'DHCP 192.0.2.15 announced' in line: break
            else: raise RuntimeError('No DHCP announcement from libslirp test')
            yield None
        finally:
            if proc.poll() is None: proc.terminate()
            _,report=proc.communicate(timeout=10)
            print(report,end='',flush=True)
            assert proc.returncode==0 and 'drops 0 underruns 0' in report
        return
    with board(reset=reset) as b:
        b.dhcp()
        b.mdns()
        yield Client(b)

def run():
    with connection() as client,sync_playwright() as pw:
        browser=pw.firefox.launch(executable_path=os.getenv('FIREFOX_BIN'))
        page=browser.new_page(viewport={'width':1366,'height':768},service_workers='block')
        errors=[]
        page.on('pageerror',lambda e: errors.append(str(e)))
        page.set_default_timeout(160000)
        def local(route):
            url=urlsplit(route.request.url)
            if url.netloc!='euthertone.local' or route.request.method!='GET':
                route.abort()
                return
            status,headers,body=client.request(url.path)
            headers.pop('Connection',None)
            route.fulfill(status=status,headers=headers,body=body)
        if client:
            page.route('**/*',local)
            page.goto('http://euthertone.local/')
            assert page.evaluate('board && !sim')
        else:
            origin='http://127.0.0.1:5163'
            info=page.goto(origin+'/tone.txt')
            assert info.status==200 and b'IP5100U' in info.body()
            assert page.goto(origin+'/Basic/Network.shtml').status==404
            assert page.goto(origin+'/').status==200 and page.evaluate('board && sim')
        assert page.get_by_text('By Apothic TECH and Astra',exact=True).is_visible()
        page.click('#start')
        page.wait_for_function('frames && audio.state==="running"')
        initial=page.evaluate('state')
        print('Firefox first frame',initial,flush=True)
        assert initial['map']==65537 and initial['ammo']==50
        page.keyboard.down('5')
        page.wait_for_function('state.ammo<50 && peak>0.01')
        page.keyboard.up('5')
        page.keyboard.down('2')
        page.wait_for_function('state.y!=='+str(initial['y']))
        page.keyboard.up('2')
        page.keyboard.down('4')
        page.wait_for_function('state.angle!=='+str(initial['angle']))
        page.keyboard.up('4')
        page.click('#recipe')
        page.wait_for_function('paused && document.querySelector("dialog").open')
        assert page.locator('dialog h3').text_content()=='Växeltoast'
        print('Firefox movement, sound effects, pause, toast',page.evaluate('[frames,state,peak]'),flush=True)
        page.set_viewport_size({'width':375,'height':750})
        assert page.evaluate('document.documentElement.scrollWidth<=375')
        print('Mobile width OK,',client.packets if client else 'libslirp','errors',errors,flush=True)
        assert not errors
        browser.close()
if __name__=='__main__': run()
