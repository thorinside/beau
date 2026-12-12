import numpy as np
from run import R,ref,manifest,folder


def level(x):
    return ref.db(x.std())


def inspect(pcm,events):
    x=pcm/32768.
    assert np.isfinite(x).all() and len(x)==sum(e[0] for e in events)
    win,levels,spread,turns,bright,tails=[],[],[],[],[],[]
    offset=0
    for i,(n,hz,v,*_,join) in enumerate(events):
        a=x[offset:offset+n]
        offset+=n
        if not v:
            tails.append(ref.db(abs(a[-2400:]).max()))
            continue
        for j in range(2400,n-7199,1200):
            b=a[j:j+4800]
            f,c=ref.pitch(b)
            win.append([(offset-n+j)/R,1200*np.log2(f/hz),c,level(b)])
        contour=[level(a[j:j+4800]) for j in range(0,n-4799,4800)]
        levels.extend(contour)
        if n>=3*R:
            inside=contour[4:-4]
            t=np.linspace(-1,1,len(inside))
            spread.append(np.std(inside-np.polyval(np.polyfit(t,inside,2),t)))
        if join:
            turn=x[offset-720:offset+720]
            turns.append(level(turn)-level(a[-7200:-2400]))
            spectrum=abs(np.fft.rfft(turn*np.hanning(len(turn))))**2
            bright.append(10*np.log10((1e-30+spectrum[90:300].sum())/(spectrum.sum()+1e-30)))
    w=np.array(win)
    good=(abs(w[:,1])<35)&(w[:,2]>.65)&(w[:,3]>-38)
    return dict(win=w,good=good,levels=np.array(levels),spread=np.array(spread),
                turns=np.array(turns),bright=np.array(bright),tail=max(tails,default=-240))


def compare(name,pcm):
    p=manifest[name]
    target=np.load(folder/(name+'.npz'))
    a,b=[inspect(x,p['events']) for x in [target['pcm'],pcm]]
    ok=a['good']
    err=ok & ~b['good']
    dist={k:abs(a[k]-b[k]) for k in ['turns','levels','bright']}
    dist['spread']=abs(b['spread']/a['spread']-1)
    return dict(windows=len(ok),teacher=int(sum(~ok)),new=int(sum(err)),
                failures=b['win'][err].round(4).tolist()[:5],
                worst=abs(b['win'][:,1]).max(),corr=b['win'][:,2].min(),
                floor=b['win'][:,3].min(),tail=b['tail'],
                **{k:v.max(initial=0.) for k,v in dist.items()},
                mae=np.mean(dist['levels']),rms=np.sqrt(np.mean(dist['levels']**2)))
