"""Private host build, only indexed frames, PCM and button transitions cross the socket."""
import asyncio
import hashlib
import os
import signal
from pathlib import Path
from websockets.asyncio.server import serve
from websockets.exceptions import ConnectionClosed

root=Path(__file__).resolve().parents[1]
private=root/'private'
origin='http://127.0.0.1:5161'
allowed={9,13,27,160,161,162,163,172,173,174,175,182,121,110,*range(49,56)}
slots=asyncio.Semaphore(3)


def http(ws,req):
    if req.headers.get('Host')!='127.0.0.1:5161':
        return ws.respond(400,'Unknown host')
    if req.path=='/':
        r=ws.respond(200,Path(__file__).with_name('play.html').read_text())
        del r.headers['Content-Type']
        r.headers['Content-Type']='text/html; charset=utf-8'
        r.headers['Cache-Control']='no-store'
        r.headers['X-Frame-Options']='DENY'
        return r
    if req.path!='/play':
        return ws.respond(404,'Not found')


async def session(ws):
    if slots.locked():
        await ws.close(1013)
        return
    async with slots:
        proc=await asyncio.create_subprocess_exec(
            root/'.local/native/bridge','-iwad','e1m1.wad','-warp','1','1',
            '-skill','2','-nomusic','-mb','3','-nogui',
            cwd=private,env=dict(os.environ,HOME=str(private)),
            stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE,
            stderr=asyncio.subprocess.DEVNULL)
        async def controls():
            async for event in ws:
                if event in ('pause','resume'):
                    proc.send_signal(signal.SIGSTOP if event=='pause' else signal.SIGCONT)
                elif isinstance(event,bytes) and len(event)==2 and event[0]<2 and event[1] in allowed:
                    proc.stdin.write(event)
                    await proc.stdin.drain()
        async def frames():
            while True:
                header=await proc.stdout.readexactly(4)
                n=int.from_bytes(header[2:],'little')
                if header[:2]!=b'ET' or n>9600:
                    raise ValueError('bad frame')
                await ws.send(await proc.stdout.readexactly(65024+4*n))
        tasks=[asyncio.create_task(f()) for f in (controls,frames)]
        try:
            await asyncio.wait(tasks,return_when=asyncio.FIRST_COMPLETED)
        finally:
            for task in tasks:
                task.cancel()
            await asyncio.gather(*tasks,return_exceptions=True)
            if proc.returncode is None:
                try:
                    proc.kill()
                except ProcessLookupError:
                    pass
            await proc.communicate()


async def main():
    if hashlib.sha256((private/'e1m1.wad').read_bytes()).hexdigest()!='420af16f155d123c318f4a352d341b3fdce6acd8a65219bc7974b8b0bc5fe94e':
        raise ValueError('wrong E1M1 file')
    async with serve(session,'127.0.0.1',5161,process_request=http,origins=[origin],
                     compression=None,max_size=16,close_timeout=1) as server:
        await server.serve_forever()


if __name__=='__main__':
    os.umask(0o077)
    asyncio.run(main())
