"""Promote two matching dumps into a local archival copy without overwrites."""
import hashlib
import os
from pathlib import Path


def preserve(root):
    os.umask(0o077)
    reads=[root/'read1.bin',root/'read2.bin']
    if any(p.is_symlink() or not p.is_file() or p.stat().st_size != 4194304 for p in reads):
        raise ValueError('expected two full images')
    if reads[0].samefile(reads[1]):
        raise ValueError('same file')
    a,b=[p.read_bytes() for p in reads]
    digest=hashlib.sha256(a).hexdigest()
    if a!=b or digest!=hashlib.sha256(b).hexdigest():
        raise ValueError('read mismatch')
    if len(set(a))<4 or a[:2097152]==a[2097152:]:
        raise ValueError('suspicious image')
    archive=root/'original.bin'
    work=root/'work.bin'
    manifest=root/'SHA256SUMS'
    if any(p.exists() or p.is_symlink() for p in (archive,work,manifest)):
        raise FileExistsError('refusing to overwrite')
    for p in (archive,work):
        with p.open('xb') as f:
            f.write(a)
            f.flush()
            os.fsync(f.fileno())
        if p.read_bytes()!=a:
            raise IOError('readback failed')
    with manifest.open('x') as f:
        for p in [*reads,archive]:
            p.chmod(0o400)
            f.write(f'{digest}  {p.name}\n')
        f.flush()
        os.fsync(f.fileno())
    manifest.chmod(0o400)
    print('4194304 bytes verified',digest)


if __name__=='__main__':
    preserve(Path('private'))
