"""Instrument private copies, leaving the approved renderer and flags alone."""
from pathlib import Path
import subprocess

build=Path('.build')
build.mkdir(exist_ok=True)


def patch(name, changes):
    source=(Path('..')/name).read_text()
    for before, after in changes:
        assert source.count(before)==1, before
        source=source.replace(before, after)
    (build/name).write_text(source)


patch('coupled.hpp',[])
patch('musician.hpp',[])
patch('model.hpp', [('namespace cello {','#include "../root.hpp"\nnamespace cello {'),
 ('double solve(double delta, double load, double mobility) {','''double solve(double delta, double load, double mobility) {
        int previous = slipping;
        double f = student::enabled ?
            student::predict(delta, load, mobility, slipping, [&]{ return exact(delta,load,mobility); }) :
            exact(delta,load,mobility);
        student::record(delta, load, mobility, previous, slipping, f);
        return f;
    }
    double exact(double delta, double load, double mobility) {''')])
patch('ribbon.hpp', [('double sound = body.step(g.out.read(half - width * .5), g.z, period, damp);',
    '''double incident = g.out.read(half - width * .5);
        double sound = body.step(incident, g.z, period, damp);
        student::incident = incident;''')])
patch('teacher.cpp', [('render(events, amount);','student::open(); render(events, amount); student::close();'),
 ('audio.push_back(y);','''audio.push_back(y);
            if (!(bowState.power >= -1e-12 && std::isfinite(maxHeat))) throw std::runtime_error("work");
            if (student::trace && i%4==0) {
                float row[] = {float(student::incident),float(speed),float(load),float(beta),
                    float(period),float(bowState.force),float(bowState.duty),float(bowState.power)};
                fwrite(row,sizeof row,1,student::trace);
            }''')])
subprocess.run(['c++','-std=c++17','-Wall','-Wextra','-Wpedantic','-ffp-contract=off',
                '-O3','.build/teacher.cpp','-o','.build/solver'],check=True)
