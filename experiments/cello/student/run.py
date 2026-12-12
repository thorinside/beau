import json
import os
from pathlib import Path
import subprocess
from concurrent.futures import ThreadPoolExecutor
import numpy as np
import scores
from scores import R,ref

manifest=json.loads(Path('split.json').read_text())
folder=Path('.build')
fir=np.sinc(np.arange(-128,129)*40000/(4*R))*np.kaiser(257,10)
fir/=fir.sum()


def render(name,model=None):
    p=manifest[name]
    root=folder/name
    base=folder/(name+'-'+Path(model).stem) if model else root
    output=base.with_suffix('.npz')
    if not model and output.exists():
        return output
    env=os.environ.copy()
    if model:
        env['NETWORK']=str(model)
    else:
        env.update(TRACE=str(base)+'.trace', ROOTS=str(base)+'.samples')
    score=''.join(' '.join(map(str,e))+'\n' for e in p['events']).encode()
    result=subprocess.run(['.build/solver','--player',str(p['player'])],input=score,env=env,capture_output=True)
    if result.returncode:
        raise RuntimeError(name+' '+result.stderr.decode()[-500:])
    raw=np.frombuffer(result.stdout,'f')
    assert len(raw)==4*sum(e[0] for e in p['events']) and np.isfinite(raw).all()
    audio=np.convolve(raw,fir,'same')[::4]*10**(-4/20)
    pcm=np.rint(audio*32768)
    assert abs(pcm).max()<32767, name
    rows=result.stderr.decode().splitlines()
    counts=np.array(rows.pop().split()[1:],dtype=np.int64)
    stats=np.array([line.split() for line in rows],float)
    if not model:
        assert Path(str(base)+'.trace').stat().st_size==32*len(audio)
        assert Path(str(base)+'.samples').stat().st_size==48*(counts[0]//1559)
    np.savez(str(base)+'.tmp.npz',pcm=pcm.astype('<i2'),stats=stats,counts=counts)
    Path(str(base)+'.tmp.npz').replace(output)
    print(base,counts,flush=True)
    return output


def parallel(fn, names):
    with ThreadPoolExecutor(6) as pool:
        return list(pool.map(fn,names))


def names(*groups):
    return [k for k,v in manifest.items() if v['split'] in groups]


if __name__=='__main__':
    import sys
    parallel(render,names(*sys.argv[1:]))
