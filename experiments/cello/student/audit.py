from compact import *
import json
import wave

listen=Path('../../../listening/cello-aln')
model=out/'selected.txt'


def acoustic(x,events):
    offset=0
    starts=[]
    for n,_,v,*_ in events:
        a=x[offset:offset+n]
        offset+=n
        if v:
            gate=.25*a[3840:7680].std()
            on=np.array([a[i:i+240].std() for i in range(0,4800,48)])
            assert np.any(on>gate)
            starts.append(int(np.argmax(on>gate)))
    return np.array(starts)


def measure(name):
    events=manifest[name]['events']
    teacher=np.load(folder/(name+'.npz'))['pcm']
    x=render(name,model)
    assert abs(x).max()<1 and np.isfinite(x).all()
    pcm=np.rint(32768*x).astype('<i2')
    a,b=[inspect(y,events) for y in (teacher,pcm)]
    result=compare(name,pcm)
    result.update(peak=ref.db(abs(x).max()),bad_teacher=a['win'][~a['good']].tolist(),
                  bad_student=b['win'][~b['good']].tolist())
    if name=='song50':
        w=b['win']
        result['weak']=w[np.argmin(abs(w[:,0]-2.55))].tolist()
    if name=='tone100':
        for i in range(4):
            z=x[5*i*R:]
            early,middle,end=[ref.db(z[j:j+R//2].std()) for j in (R//4,2*R,7*R//2)]
            assert middle>max(early,end)+2
            result.setdefault('swells',[]).append([middle-early,middle-end])
    for key in ['turns','bright','spread']:
        result[key+'_pair']=[a[key].tolist(),b[key].tolist()]
    errors={k:abs(a[k]-b[k]) for k in ['levels','turns','bright']}
    errors['onset']=abs(acoustic(teacher.astype(float),events)-acoustic(pcm.astype(float),events))
    return result,errors,teacher,pcm


def export(name,a,b):
    path=listen/(name+'.wav')
    samples=np.concatenate([a,np.zeros(R,'<i2'),b])
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,R,0,'NONE','not compressed'))
        f.writeframes(samples.tobytes())
    assert np.array_equal(ref.decode(path),samples)
    assert subprocess.check_output(['ffmpeg','-v','error','-i',str(path),'-f','s16le','-'])==samples.tobytes()
    print(name,ref.meter(a/32768),ref.meter(b/32768))


def main():
    subprocess.run(['shasum','-a','256','-c','locked.sha256'],check=True)
    build()
    listen.mkdir(exist_ok=True)
    verdict=[]
    for group in ['val','test','reg']:
        records={}
        pool={}
        keys=names(group)
        dataset=parallel(measure,keys)
        for name,(r,dist,a,b) in zip(keys,dataset):
            records[name]=r
            for k,v in dist.items(): pool.setdefault(k,[]).extend(v)
            print(name,r['windows'],r['teacher'],len(r['bad_student']),round(r['mae'],3),round(r['turns'],3),round(r['spread'],3))
            if name in ['tone100','song100','turn100']:
                prefix=dict(tone100='04',turn100='05',song100='06')[name]
                assert np.array_equal(ref.decode(next((listen.parent/'cello-v4').glob(prefix+'*'))),a)
            if name in ['tone100','turn100','song100','song50','slower','hot','quiet']:
                export(name,a,b)
            if name=='tone100': verdict.append(r['spread']<=.1)
            if name=='song50': print('weak',r['weak'])
        summary={k:[float(np.mean(v)),*np.percentile(v,[5,50,95,100]).tolist()] for k,v in pool.items()}
        print(group,summary)
        verdict.append(all(r['new']==0 and not r['bad_student'] and r['tail'] < -60 for r in records.values()))
        if group in ['val','test']:
            verdict.append(summary['levels'][0]<=1 and summary['turns'][2]<=1)
        save(Path(group+'.json'),dict(errors=summary,records=records))
        if group=='reg':
            parts=[dataset[keys.index(name)][3] for name in ['tone100','tone50','tone0']]
            turns=[dataset[keys.index(name)][3] for name in ['turn100','turn50','turn0']]
            takes=[np.r_[a[10*R:15*R],b] for a,b in zip(parts,turns)]
            export('player',takes[0],np.r_[takes[1],np.zeros(R,'<i2'),takes[2]])
    print('acceptance',verdict)
    assert all(verdict)


if __name__=='__main__':
    main()
