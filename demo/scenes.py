from pathlib import Path
import re
d=Path('build/film')
def ex(n):return Path('examples/'+n+'.scene').read_text()
def scene(name,src,seconds):
    s=re.sub(r'duration [0-9.]+','duration '+str(seconds),src)
    s=re.sub(r'^(body \w+ )',r'\1../../examples/',s,flags=re.M)
    (d/(name+'.scene')).write_text(s)
scene('workshop',ex('workshop'),9)
scene('spin',ex('spin'),5.5)
scene('marble',ex('marble'),4)
scene('gong',ex('tam-tam'),4.75)
# The app's small-room B preset. Pass dimensions to both physics audio and renderer.
small='room 4.2 3.8 2.8 Stone Timber Timber'
scene('rack',small+'\n'+ex('xylophone'),5.75)
scene('stone',ex('stone-drag'),2.5)
scene('hide',ex('hide-drag'),2.5)
scene('counter',ex('countertop-roll'),2.5)
for n in ['dry','castle','cave']:
    key=ex('cave-return')
    if n=='castle':key=re.sub(r'^room .*$',small,key,flags=re.M)
    scene(n,key,3.25)
for n in ['pair','off']:scene(n,ex('impact-pair'),1.5)
scene('bounce','''duration 2
split_desk
desk_sound 1
body marble ball.obj Glass .030 10 -.42 -.10 .38 0
''',2)
scene('fork','''duration 3
split_desk
body fork fork.obj Brass .432 48 -.23 0 .022 18
''',4)
scene('orbit','''duration 10
split_desk
mallet_ms .18
listener 0 -.78 .56 0 -12 .0875 .065
body gong bronze.shell Bronze .46 32 0 -.69 .46 0
launch gong 90 0 0 0 0
suspend gong
at 0 orbit -45
at 1.48 impulse gong .83 .51 1 0 .72 0
at 2.15 orbit 45
at 4.80 impulse gong .83 .51 1 0 .72 0
at 5.38 orbit -45
at 8.0 impulse gong .83 .51 1 0 .72 0
''',10)

(d/'spin-listen.scene').write_text((d/'spin.scene').read_text().replace('duration 5.5','duration 5.5\nrolling_gain 190\ndesk_sound 1\npressure_gain 4'))
