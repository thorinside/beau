"""Project the impulse of the full eight-port bridge onto shared damped modes."""
from pathlib import Path
import subprocess
import numpy as np
from run import fir,folder,R
import re


def project():
    subprocess.run(['c++','-O3','-ffp-contract=off','-std=c++17','bank.cpp','-o','.build/bank'],check=True)
    raw=np.frombuffer(subprocess.check_output(['.build/bank']),float).reshape(2,-1,2)
    # Delay-free decimation. Fold the very short anticausal FIR edge into sample zero.
    target=[]
    for x in raw.transpose(0,2,1).reshape(4,-1):
        h=4*np.convolve(x,fir)[::4]
        h[32]+=sum(h[:32])
        target.append(h[32:12032])
    target=np.array(target).T
    base=Path('../model.hpp').read_text().split('std::vector<Mode> modes{')[1].split('};')[0]
    modes=[(float(f),float(q)) for f,q in re.findall(r'{(\d+),(\d+),',base)]
    # Additional poles capture the bridge hill and high-frequency residual.
    modes.extend((f,30) for f in range(960,5000,125))
    t=np.arange(len(target))/R
    poles=np.array([np.exp((2j*np.pi*f-np.pi*f/q)/R) for f,q in modes])
    z=poles**np.arange(len(t))[:,None]
    a=np.stack((z.real,z.imag),axis=-1).reshape(len(t),-1)
    # Fit both quadratures. Discourage ill-conditioned pairs and constrain DC.
    gram=a.T@a+.02*np.eye(a.shape[1])+10*np.outer(a.sum(0),a.sum(0))
    coef=np.linalg.solve(gram,a.T@target)
    fit=a@coef
    print('modes',len(poles),'relative L2',np.linalg.norm(fit-target,axis=0)/np.linalg.norm(target,axis=0))
    print('energy',np.sum(target**2,axis=0),np.sum(fit**2,axis=0),'dc',fit.sum(0))
    response=np.fft.rfft(fit,65536,axis=0)
    print('peak mobility',abs(response[:,1::2]).max(),'peak reflection',abs(response[:,1::2]-1).max())
    # Two transposed direct-form II outputs on the same denominator.
    co=coef.reshape(-1,2,4)
    rows=np.c_[2*poles.real,-abs(poles)**2,co[:,0,:],co[:,1,:]*poles.imag[:,None]-co[:,0,:]*poles.real[:,None]]
    def fmt(a):
        return ','.join('%.9ef'%v for v in a)
    with open('body.inc','w') as f:
        for row in rows:
            print('{'+fmt(row[:2])+',{'+fmt(row[2:6])+'},{'+fmt(row[6:])+'}},',file=f)


if __name__=='__main__':
    project()
