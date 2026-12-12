"""Greedily grow a convex max of supporting lines on sliding contact data."""
import json
import hashlib
from pathlib import Path
import numpy as np
from run import render,parallel,folder,names
from metrics import compare

out=Path('checkpoints')
out.mkdir(exist_ok=True)


def samples(split):
    for name in names(split):
        d,l,m,prev,slip,f=np.fromfile(folder/(name+'.samples')).reshape(-1,6).T
        k=slip!=0
        y=(abs(f[k])-.32*l[k])*m[k]/.08
        z=(1.2-.32)*l[k]*m[k]*np.exp(-((abs(d[k])-.32*m[k]*l[k])/.08))/.08
        use=(z<.35)&(y>1e-10)
        yield np.array([z[use],y[use]])


def error(z,y,lines):
    best=z.copy()
    for slope,bias in lines:
        best=np.maximum(best,z*slope+bias)
    return y-best


def grow(z,y,lines):
    # Split the leaf with highest integrated squared residual, near its worst point.
    e=error(z,y,lines)
    idx=np.zeros(len(z),int)
    for i,(m,b) in enumerate(lines):
        idx[z*m+b>=y-e-1e-15]=i+1
    group=np.bincount(idx,weights=e*e).argmax()
    i=np.argmax(np.where(idx==group,e,-1))
    m=np.exp(y[i])/(1-y[i])
    lines.append([float(m),float(y[i]-z[i]*m)])


def validate(name,model):
    result=np.load(render(name,model))
    d=compare(name,result['pcm'])
    ref=np.load(folder/(name+'.npz'))
    d['onset']=abs(result['stats'][:,1]-ref['stats'][:,1]).max()
    d['counts']=result['counts'].tolist()
    return d


def save(path,obj):
    tmp=path.with_suffix('.tmp')
    tmp.write_text(json.dumps(obj,indent=2)+'\n')
    tmp.replace(path)


def main():
    z,y=np.concatenate(list(samples('train')),1)
    u,v=np.concatenate(list(samples('val')),1)
    key=hashlib.sha256(Path('split.json').read_bytes()+Path('root.hpp').read_bytes()).hexdigest()
    lines=[]
    best=float('inf')
    stale=0
    for n in [2,4,8,16,32,48]:
        state=out/f'root{n}.json'
        model=out/f'root{n}.txt'
        if state.exists():
            obj=json.loads(state.read_text())
            assert obj['key']==key
            lines=obj['lines']
            np.savetxt(model,lines)
        else:
            while len(lines)<n:
                grow(z,y,lines)
            np.savetxt(model,lines)
            results=parallel(lambda name: validate(name,model),names('val'))
            train=np.sqrt(np.mean(error(z,y,lines)**2))
            val=np.sqrt(np.mean(error(u,v,lines)**2))
            score=sum(1000*(r['new']+(r['tail']>=-60))+r['turns']+r['levels']+
                      r['spread']*10+r['bright']*.1+r['onset']*.2 for r in results)
            obj=dict(key=key,lines=lines,train=train,val=val,score=score,
                     rows=[len(z),len(u)],results=dict(zip(names('val'),results)))
            save(state,obj)
        print(n,obj['train'],obj['val'],obj['score'],flush=True)
        if obj['score']<best:
            stale=0
            best=obj['score']
            save(out/'choice.json',dict(model=str(model),score=best))
        else:
            stale+=1
            if stale>=2: break


if __name__=='__main__':
    main()
