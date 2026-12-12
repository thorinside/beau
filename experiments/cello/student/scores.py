"""Write the complete partition before running any forward passes."""
import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
sys.path.insert(0, str(Path(__file__).resolve().parents[2]/"compression"))
import listen_cello as ref

R = ref.RATE


def event(key, duration, level, join=False, beta=None, force=None, speed=.17):
    hz = 440*2**((key-69)/12)
    beta = beta or (.115 if key == 59 else .109 if key >= 55 else .106)
    force = force or (.75 if key == 59 else .74 if key >= 55 else .65)
    n, hz, v, b, _, f, j = ref.stroke(round(R*duration), hz, level, join, beta, force)
    return n, hz, v, b, speed, f, j


def sequence(key, durations, levels, **kw):
    return [event(key, d, levels[i % len(levels)], i+1 < len(durations), **kw)
            for i, d in enumerate(durations)] + [event(key, .8, 0)]


def parts():
    data = {}
    def add(split, name, player, events):
        assert name not in data and not events[-1][-1]
        data[name] = dict(split=split, player=player, events=events)

    for i, k in enumerate([43, 45, 48, 50, 52, 53, 55, 57, 59, 60]):
        add('train', f'marcato{k}', [0, .25, .5, .75, 1][i % 5],
            sequence(k, [.46, .46, .46, .46, .46, .46, .46, .46], [.79, .91, .86, .75]))
        add('train', f'held{k}', [1, .5, 0, .75][i % 4],
            sequence(k, [3.75], [.82 if k < 55 else .9]))
    for i, p in enumerate([0, .25, .5, .75, 1]):
        add('train', f'arc{i}', p, sequence(50, [.8]*9, [.94, .79, .86],
                                            beta=.104+.002*i, force=.62+.024*i))
        add('train', f'catch{i}', p, [event(k, .42, a) for k, a in
            [(52,.87),(50,.74),(48,.83),(55,.9),(52,.78),(50,.71),(50,.88),(50,.0)]])

    # Accelerando, then detached jumps. No training on these tuples.
    add('val','faster',.375,sequence(50,[.86,.65,.51,.39,.31,.25],[.82,.89],beta=.1085,force=.67))
    add('val','leaps',.5,[event(k,.4,a) for k,a in [(55,.86),(50,.725),(52,.84),(48,.78),(48,0)]])
    add('val','slow',.875,sequence(52,[3.9],[.865],beta=.105,force=.68))
    add('val','down',0,sequence(57,[.62]*4,[.94,.86,.8,.76],speed=.168))
    # Withhold entire rallentando, hot long-to-short, and rest-interrupted families,
    # two pitches, and three intermediate Player settings.
    add('test','slower',.625,sequence(50,[.27,.35,.44,.56,.73,.93,1.2],[.88,.815,.93],beta=.1075,force=.664))
    add('test','hot',1,sequence(48,[3.6,.45,.35,.45,.35],[.835,.81],beta=.107,force=.66))
    add('test','return',.125,[event(k,d,v) for k,d,v in
        [(47,.7,.835),(47,.8,0),(47,.55,.755),(54,.5,.87),(54,.8,0),(54,.55,.795),(54,1,0)]])
    add('test','quiet',.5,sequence(50,[.54]*7,[.772,.727,.795],speed=.166,force=.642))
    add('test','hold',.925,sequence(55,[4.35],[.872],beta=.11,force=.733))
    add('test','high',0,sequence(60,[.37,.41,.37,.41,.37],[.925,.895],speed=.171))
    suite = ref.scores()
    for p in [0,.25,.5,.75,1]:
        for tag,key in [('song',ref.NEW),('turn',ref.REV),('tone',ref.LONG)]:
            add('reg',tag+str(int(100*p)),p,suite[key])
    return data


if __name__ == '__main__':
    path = Path('split.json')
    manifest = json.dumps(parts(), separators=(",", ":")).replace("]},", "]},\n")+'\n'
    if path.exists():
        assert path.read_text() == manifest, 'split changed'
    else:
        path.write_text(manifest)
