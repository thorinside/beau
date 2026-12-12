"""Learn a periodic bridge incident characteristic and Player observations."""
import numpy as np
from run import manifest,folder,names,R


def cycles(group):
    waves,inputs,observed=[],[],[]
    for name in names(group):
        data=np.fromfile(folder/(name+'.trace'),'f').reshape(-1,8).astype(float)
        offset=0
        for n,hz,v,*_ in manifest[name]['events']:
            note=data[offset:offset+n]
            offset+=n
            if not v: continue
            for i in range(2400,n-2400,2400):
                x,s,l,b,p,f,d,w=note[i:i+2400].mean(0)
                if abs(s)<.045 or l<.12: continue
                inputs.append([1,b*10-1,l-.55,abs(s)-.14, hz/180-1, i<7200])
                observed.append([d-b,f*np.sign(s)/l])
            # Determine phase from the fundamental. Exclude second-register
            # solutions and mixed attacks when fitting the sustained orbit.
            for i in range(9600,n-4800,480):
                p=note[i,4]*.25
                s,b=note[i,1],note[i,3]
                if abs(s)<.05: continue
                y=np.interp(np.arange(192)*p/192,np.arange(550),note[i:i+550,0])
                y=(y-y.mean())*b/s
                fundamental=np.fft.rfft(y)[1]/96
                if not .19<abs(fundamental)<.45: continue
                angle=np.angle(fundamental/1j)
                waves.append(np.roll(y,round(angle*192/(2*np.pi))))
    return np.array(waves),np.array(inputs,float),np.array(observed)


def basis(x,knots):
    return np.array([np.ones_like(x),x]+[np.maximum(x-k,0) for k in knots]).T


def fit(waves,knots):
    phase=np.arange(192)/192
    # Place the wrap in the smooth middle of the stick interval.
    spectrum=np.fft.rfft(waves,axis=1)
    mag=np.sqrt((abs(spectrum)**2).mean(0))
    # An arithmetic mean cancels variable slip timing and loses the bridge hill.
    # Preserve mean harmonic power through the first 34 partials.
    phase_mean=np.angle(spectrum.mean(0))
    mag[35:]=0
    mag[25:35]*=np.linspace(1,0,10)
    mean=np.roll(np.fft.irfft(mag*np.exp(1j*phase_mean)),96)
    a=basis(phase,knots)
    a=np.vstack([a,50*(basis(np.array([1.]),knots)-a[0])])
    w=np.linalg.lstsq(a,np.r_[mean,0],rcond=None)[0]
    return w,mean-a[:-1]@w


def envelopes(w,knots):
    # A 1-D linear spline is the difference of two convex max-affine ALNs.
    result=[]
    for sign in [1,-1]:
        m,c=(w[1],w[0]) if sign==1 else (0.,0.)
        planes=[[float(m),float(c)]]
        for k,v in zip(knots,w[2:]):
            if sign*v>0:
                m+=sign*v
                c-=sign*v*k
                planes.append([float(m),float(c)])
        result.append(planes)
    return result


def observe(x,y):
    return np.linalg.solve(x.T@x+.01*np.eye(x.shape[1]),x.T@y).T.tolist()
