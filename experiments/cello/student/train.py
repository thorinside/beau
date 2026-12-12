"""Grow the bridge-wave ALN. Each checkpoint contains a complete deployable model."""
import hashlib
import json
from compact import *
from wavefit import basis


def calibrate(name,model):
    p=manifest[name]
    a=np.load(folder/(name+'.npz'))['pcm']/32768
    b=render(name,model)
    rows=[]
    offset=0
    for n,hz,v,*_ in p['events']:
        key=round(69+12*np.log2(hz/440))-43
        if v:
            for i in range(0,n-4799,4800):
                sl=slice(offset+i,offset+i+4800)
                err=ref.db(a[sl].std()/b[sl].std())
                rows.append((key,i//4800,n>2*R,err))
        offset+=n
    return rows


def adjust(net,model):
    write(net,model)
    rows=parallel(lambda n:calibrate(n,model),names('train'))
    k,i,long,err=np.concatenate(rows).T
    keys=np.unique(k)
    # Robust to occasional failed contact and to short subharmonic catches.
    bias=np.array([np.median(err[(i>=2)&(k==key)]) for key in keys])
    bias=np.interp(np.arange(18),keys,bias)
    attack=[np.median((err-bias[k.astype(int)])[(long==duration)&(i==j)])
            for duration in [0,1] for j in [0,1]]
    net['gain']=(np.array(net['gain'])*10**(.8*bias/20)).clip(.72,1.28).tolist()
    net['attack']=(np.array(net['attack'])*10**(.7*np.array(attack)/20)).clip(.4,1.2).tolist()
    return float(np.mean(abs(err)))


def selection(results):
    # Hard failures dominate. Rank sound by typical contour, turn, treble and sustain discrepancies.
    loss=0
    for r in results:
        loss+=1000*(r['new']+int(r['tail']>=-60)+int(r['peak']>=-3))
        loss+=r['mae']+.4*r['turns']+.08*r['bright']+3*r['spread']
    return loss


def main():
    build()
    waves,x,y=cycles('train')
    valid,_,_=cycles('val')
    knots=[.46,.49,.52,.58]
    best=float('inf')
    stale=0
    key=hashlib.sha256(b''.join(Path(p).read_bytes() for p in [
        'voice.hpp','body.inc','split.json','wavefit.py','rollout.cpp','train.py','metrics.py','compact.py'])).hexdigest()
    for n in range(4,33,4):
        state=out/f'wave{n}.json'
        model=folder/f'wave{n}.txt'
        if state.exists():
            obj=json.loads(state.read_text())
            assert key==obj['key']
            knots=obj['knots']
            write(obj['model'],model)
        else:
            while len(knots)<n:
                _,residual=fit(waves,knots)
                allowed=np.arange(1,192)/192
                mask=np.array([min(abs(k-t) for t in knots)>.005 for k in allowed])
                knots.append(float(allowed[np.argmax(abs(residual[1:])*mask)]))
                knots.sort()
            w,residual=fit(waves,knots)
            net=dict(aln=envelopes(w,knots),observer=observe(x,y),gain=[1.]*18,attack=[.58,.88,.79,1.])
            assert max(map(len,net['aln']))<=24
            curve=basis(np.arange(192)/192,knots)@w
            val=np.sqrt(np.mean((curve-np.roll(valid,96,axis=1))**2))
            train=adjust(net,model)
            write(net,model)
            results=parallel(lambda name:evaluate(name,model),names('val'))
            obj=dict(key=key,knots=knots,model=net,cycles=[len(waves),len(valid)],
                     training_mae_before_calibration=train,train_wave_rms=np.sqrt(np.mean(residual**2)),
                     val_cycle_rms=val,score=selection(results),results=dict(zip(names('val'),results)))
            save(state,obj)
        print(n,obj['train_wave_rms'],obj['val_cycle_rms'],obj['score'],flush=True)
        if obj['score']<best:
            stale=0
            best=obj['score']
            save(out/'selected.json',dict(model=str(state),score=best,key=key))
            write(obj['model'],out/'selected.txt')
        else:
            stale+=1
            if stale>=2: break


if __name__=='__main__':
    main()
