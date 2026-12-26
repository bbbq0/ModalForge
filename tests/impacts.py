"""Collision transients and cave returns. Run from the root with a Release build."""
import argparse
import csv
from pathlib import Path
import re
import subprocess
import wave

import numpy as np

parser = argparse.ArgumentParser()
parser.add_argument('--previous', type=Path, help='optional pre-change ForgeScene.exe for the cave A/B')
args = parser.parse_args()
exe = Path('build/Release/ForgeScene.exe')
tmp = Path('build/test/impacts')
tmp.mkdir(parents=True, exist_ok=True)
out = Path('output')
out.mkdir(exist_ok=True)
rate = 48000


def render(name, scene, *options, binary=exe):
    wav = tmp / (name + '.wav')
    p = subprocess.run([binary, scene, '--render', wav, *options],
                       capture_output=True, text=True, timeout=120)
    assert p.returncode == 0, p.stdout + p.stderr
    with wave.open(str(wav)) as f:
        assert (f.getframerate(), f.getnchannels(), f.getsampwidth()) == (rate, 2, 2)
        x = np.frombuffer(f.readframes(f.getnframes()), '<i2').reshape(-1, 2).astype(float)
    assert abs(x).max() < 32760
    return x, p.stdout


def save(name, *parts):
    # The comparison has a single fixed gain across conditions and ears.
    x = np.vstack(parts)
    with wave.open(str(out / name), 'wb') as f:
        f.setparams((2, 2, rate, 0, 'NONE', ''))
        f.writeframes(np.rint(x * (20000 / abs(x).max())).astype('<i2').tobytes())


def ratio(x, y):
    return 10 * np.log10(np.mean(x*x) / np.mean(y*y))


def span(start, end):
    return slice(round(start * rate), round(end * rate))


pair = Path('examples/impact-pair.scene')
on, log = render('both', pair, '--dry', '--contacts', tmp/'on.csv', '--feedback', tmp/'on-forces.csv')
off, silent = render('off', pair, '--dry', '--no-acceleration',
                     '--contacts', tmp/'off.csv', '--feedback', tmp/'off-forces.csv')
for suffix in ('.csv', '-forces.csv'):
    assert (tmp/('on'+suffix)).read_bytes() == (tmp/('off'+suffix)).read_bytes()
with (tmp/'on.csv').open() as f:
    hits = [p for p in csv.DictReader(f) if p['sounding'] == '1']
t = float(hits[0]['time_s'])
assert .10 < t < .16 and hits[0]['tick'] == hits[1]['tick']
assert {(h['body'], h['other']) for h in hits[:2]} == {('wood', 'metal'), ('metal', 'wood')}
assert float(hits[2]['time_s']) > .28
assert 'object pairs hit 1' in log
for body in ('wood', 'metal'):
    n = sum(p['body'] == body for p in hits)
    assert n > 0 and re.search(rf'{body} contacts {n}, .*acceleration pulses {n}\b', log)
assert silent.count('acceleration pulses 0') == 2
change = on - off
assert not np.any(change[:int(t*rate)]) and not np.any(change[span(.16,.28)])
attack = span(t, t+.020)
assert abs(change[attack]).max() > 100 and not np.any(change[-4800:])
print(f'Pair at {1000*t:.2f} ms. Attack 20 ms on/off {ratio(on[attack],off[attack]):+.3f} dB, '
      f'difference/off {ratio(change[attack],off[attack]):+.3f} dB. Full clip {ratio(on,off):+.3f} dB')
save('impact-pair-ab.wav', off, on)
# End the excerpt before the desk contact. Fade the cut, then leave room for comparison.
isolated = []
for x in (off, on, change):
    y = x[span(0,.28)].copy()
    y[-960:] *= np.linspace(1, 0, 960)[:,None]
    isolated.extend([y, np.zeros((14400,2))])
save('impact-attack.wav', *isolated)

# A completely silent FEM pair still emits a finite pressure transient.
source = pair.read_text().replace('bar.obj','../../../examples/bar.obj').replace('duration 1.6','duration .20')
source += '\npair_gain wood metal 0 0\n'
muted = tmp/'isolated.scene'
for backend in ('--dry','--legacy-audio'):
    for mode in (0,1):
        muted.write_text(source + f'acceleration {mode}\n')
        x, _ = render(f'isolated-{backend[2:]}-{mode}', muted, backend, '--no-rolling', '--one-way')
        assert (abs(x).max() > 100 if mode else not np.any(x))
        assert not np.any(x[-2400:])

# A force couple has zero net impulse. With a non-spherical mass distribution
# the torque still radiates off axis. Moving both forces to the centre cancels it.
couple = tmp/'couple.scene'
for lever in (0., .4):
    couple.write_text('duration .2\nbody bar ../../../examples/bar.obj Wood .36 24 .5 0 .65 0\n'
                      f'at .04 impulse bar {0.5-lever} .5 .5 0 .04 0\n'
                      f'at .04 impulse bar {0.5+lever} .5 .5 0 -.04 0\n')
    ctrl, _ = render(f'couple-{lever}-off', couple, '--dry', '--no-acceleration')
    test, _ = render(f'couple-{lever}-on', couple, '--dry')
    peak = abs(test-ctrl).max()
    print(f'Opposing impulses, offset {lever:.1f} lengths, peak change {peak:.0f}')
    assert (peak > 10 if lever else peak <= 1)
    assert np.array_equal(ctrl[span(.06,.2)], test[span(.06,.2)])

# Compare the room with an identical source. There are no other impacts.
cave = Path('examples/cave-return.scene')
key, log = render('key', cave, '--dry')
dry, _ = render('dry', cave, '--dry', '--no-acceleration')
assert 'acceleration pulses 1' in log and np.any(key != dry)
assert np.array_equal(key[span(.19,1)], dry[span(.19,1)])
dry_stone, _ = render('dry-stone', cave, '--dry', '--wall','Stone', '--no-acceleration')
assert np.array_equal(dry_stone, dry)
room, _ = render('cave', cave, '--no-acceleration')
castle, _ = render('castle', cave, '--wall', 'Stone', '--no-acceleration')
late = span(.80,1.6)
assert not np.any(dry[late]) and not np.any(room[-4800:])
assert ratio(room[late],castle[late]) > 3
assert np.array_equal(dry[:7680],room[:7680]) and np.any(dry[:7680])
print(f'Cave vs castle at 0.8-1.6 s {ratio(room[late],castle[late]):+.2f} dB')
save('castle-cave.wav', castle[:3*rate], room[:3*rate])
if args.previous:
    old, _ = render('original', cave, binary=args.previous)
    assert np.array_equal(old[:7680],room[:7680])
    print(f'Cave vs previous at 0.8-1.6 s {ratio(room[late],old[late]):+.2f} dB')
    save('cave-ab.wav', old[:3*rate], room[:3*rate])
switch = tmp/'switch.scene'
switch.write_text(cave.read_text().replace('xylophone.obj','../../../examples/xylophone.obj') +
                  '\nat .8 finish Dry\nat 1.1 finish Cave\n')
switched, _ = render('switch',switch,'--no-acceleration')
assert np.array_equal(switched[:38400],room[:38400])
assert not np.any(switched[span(.81,3)])
print('PASS')
