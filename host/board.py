"""Loopback HTTP adapter for the simulated NPA201E firmware's own VFS."""
import asyncio
import os
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]
port = 5162
host = f'127.0.0.1:{port}'
frame_name = re.compile(rb'/et[0-9a-f]{16}\.gif')
pages = {b'/tone.html': 'text/html; charset=utf-8', b'/test.shtml': 'text/html; charset=utf-8',
         b'/tone.txt': 'text/plain; charset=utf-8'}


class Board:
    def __init__(self):
        self.lock = asyncio.Lock()
        self.proc = None

    async def close(self):
        if self.proc is not None:
            if self.proc.returncode is None:
                self.proc.kill()
            await self.proc.communicate()
            self.proc = None

    async def fetch(self, path):
        async with self.lock:
            if self.proc is None or self.proc.returncode is not None:
                self.proc = await asyncio.create_subprocess_exec(
                    root/'.local/model/board-sim', '--serve', cwd=root,
                    stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
            try:
                async with asyncio.timeout(90):
                    self.proc.stdin.write(path+b'\n')
                    await self.proc.stdin.drain()
                    size = int.from_bytes(await self.proc.stdout.readexactly(4), 'big')
                    if not 0 < size < 90000:
                        raise ValueError('bad resource size')
                    return await self.proc.stdout.readexactly(size)
            except BaseException:
                await self.close()
                raise


board = Board()


async def handle(reader, writer):
    body, kind, status = b'', 'text/plain', '404 Not Found'
    try:
        headers = await asyncio.wait_for(reader.readuntil(b'\r\n\r\n'), 4)
        lines = headers.decode('ascii').split('\r\n')
        method, path, proto = lines[0].split()
        fields = {k.lower(): v.strip() for k,v in (s.split(':',1) for s in lines[1:] if ':' in s)}
        path = b'/tone.html' if path=='/' else path.encode()
        if (fields.get('host')!=host or fields.get('origin','http://'+host)!='http://'+host
                or fields.get('sec-fetch-site','none') not in ('same-origin','none')):
            status='403 Forbidden'
        elif method=='GET' and proto.startswith('HTTP/1.') and (path in pages or frame_name.fullmatch(path)):
            body = await board.fetch(path)
            kind = pages.get(path,'application/octet-stream')
            status='200 OK'
        writer.write((f'HTTP/1.1 {status}\r\nContent-Type: {kind}\r\n'
                      f'Content-Length: {len(body)}\r\nCache-Control: no-store\r\n'
                      'X-Frame-Options: DENY\r\nConnection: close\r\n\r\n').encode()+body)
        await writer.drain()
    except (TimeoutError,ConnectionError,asyncio.IncompleteReadError,asyncio.LimitOverrunError,ValueError):
        pass
    finally:
        writer.close()


async def main():
    os.umask(0o077)
    try:
        async with await asyncio.start_server(handle,'127.0.0.1',port,limit=8192) as server:
            await server.serve_forever()
    finally:
        await board.close()


if __name__=='__main__':
    asyncio.run(main())
