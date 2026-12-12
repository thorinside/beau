"""Listen to the actual dynamic-library performance, including MIDI and CV."""
import sys
from pathlib import Path
import numpy as np

sys.path.insert(0,'../experiments/cello/student')
from scores import ref,R

x=np.fromfile('.build/midi.f32','<f4').astype(float)/5
assert len(x)==17*R
events=[]
for key,n,count in [(52,4*R,1),(50,R,6)]:
    events.extend([ref.stroke(n,440*2**((key-69)/12),.8)]*count)
    events.append(ref.stroke(R,147,0))
events.extend([ref.stroke(R//2,440*2**((key-69)/12),.8) for key in [48,50,52,55,57,59,60,57]])
events.append(ref.stroke(R,220,0))
ref.check(x,events)
ref.save(Path('../listening/cello-aln'),'midi',np.rint(32768*x).astype('<i2'))
