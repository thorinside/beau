from run import manifest,ref,folder,names,parallel,R
from metrics import inspect,compare
from wavefit import cycles,fit,observe,envelopes
from fit import save,out
from pathlib import Path
import subprocess
import numpy as np


def build():
    subprocess.run(['c++','-ffp-contract=off','-O3','-std=c++17','-Wall','-Wextra','rollout.cpp','-o','.build/rollout'],check=True)


def write(net,path):
    with open(path,'w') as f:
        for group in net['aln']:
            print(len(group),file=f)
            np.savetxt(f,group)
        np.savetxt(f,net['observer'])
        np.savetxt(f,net['gain'])
        np.savetxt(f,net['attack'])


def render(name,model):
    p=manifest[name]
    score=''.join(' '.join(map(str,e))+'\n' for e in p['events']).encode()
    raw=subprocess.check_output(['.build/rollout',str(model),str(p['player'])],input=score)
    return np.frombuffer(raw,'f').astype(float)


def evaluate(name,model,verbose=False):
    x=render(name,model)
    y=np.rint(x*32768)
    result=compare(name,y)
    result['peak']=ref.db(abs(x).max())
    if verbose:
        a=inspect(np.load(folder/(name+'.npz'))['pcm'],manifest[name]['events'])
        b=inspect(y,manifest[name]['events'])
        print(name,'new',result['new'],'peak',round(result['peak'],1),'corr',round(result['corr'],3),
              'worst',round(result['worst'],1),'level err mean/rms/peak',
              np.round([np.mean(b['levels']-a['levels']),result['rms'],result['levels']],2),
              'turns',b['turns'][:6].round(1),'bright',b['bright'][:6].round(1),'spread',b['spread'].round(2))
        if result['new']: print(result['failures'][:2])
    return result


if __name__=='__main__':
    build()
    waves,x,y=cycles('train')
    knots=[.25,.33,.39,.42,.44,.46,.48,.49,.50,.51,.52,.54,.56,.60,.65,.75]
    w,e=fit(waves,knots)
    net=dict(aln=envelopes(w,knots),observer=observe(x,y),gain=[1.]*18,attack=[.58,.88,.79,1.])
    model=folder/'trial.txt'
    write(net,model)
    for name in names('val')+['tone100','turn100','song50','song100','tone0']:
        evaluate(name,model,True)
