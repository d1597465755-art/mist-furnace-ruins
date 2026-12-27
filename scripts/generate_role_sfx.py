"""Deterministic original sound cues for the six basic-card motions."""
from pathlib import Path
import wave
import numpy as np

out = Path(__file__).resolve().parents[1] / "Resources/assets/sfx"
rng = np.random.default_rng(7461)
rate = 22050
t = np.arange(rate) / rate
mix = t * 0


def tone(at, freq, decay, amplitude, sweep=0):
    x = np.maximum(t - at, 0)
    env = (1 - np.exp(-x * 800)) * np.exp(-x / decay)
    mix[:] += amplitude * np.sin(2*np.pi*x*(freq+sweep*x/2)) * env


def hiss(at, attack, decay, amplitude, width):
    noise = np.convolve(rng.normal(size=len(t)), np.ones(width)/np.sqrt(width), "same")
    x = np.maximum(t - at, 0)
    mix[:] += noise * amplitude * (1 - np.exp(-x/attack)) * np.exp(-x/decay)


def bubbles(start, duration, count):
    for at in np.sort(rng.uniform(start, start + duration, count)):
        tone(at, rng.uniform(280, 930), .023, .24, 9200)


def save(name):
    y = mix * np.clip((1-t)*15, 0, 1)
    with wave.open(str(out / (name+".wav")), "wb") as f:
        f.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        f.writeframes((y * (11900/max(abs(y)))).astype("<i2").tobytes())
    mix.fill(0)


hiss(.025,.09,.165,.53,23)
hiss(.13,.055,.08,.42,5)
tone(.07,415,.09,.15,-1060)
hiss(.295,.002,.062,.66,6)
tone(.295,140,.078,1,-418)
for hz in (725,1542,2321):
    tone(.296,hz,.13,.22)
save("greatsword")

tone(.02,1680,.063,.21)
hiss(.03,.09,.14,.22,12)
hiss(.36,.001,.074,.39,2)
tone(.36,192,.055,.53,-510)
for n in range(13):
    tone(.36+.009*n,rng.uniform(1700,5300),.05,.19)
bubbles(.38,.34,18)
save("flask")

hiss(.02,.04,.08,.42,28)
tone(.13,117,.105,.8,-116)
hiss(.13,.001,.035,.52,4)
for hz,amp in [(377,.49),(812,.31),(1398,.22),(2706,.13)]:
    tone(.13,hz,.18,amp)
save("bulwark")

bubbles(.015,.34,16)
tone(.045,166,.14,.35,510)
for i,hz in enumerate((492,738,984)):
    tone(.12+i*.05,hz,.18,.17)
save("bubble")

hiss(.04,.056,.21,.29,22)
for at in rng.uniform(.06,.6,35):
    hiss(at,.0005,.004,.24,4)
for at,hz in ((.17,440),(.32,660)):
    tone(at,hz,.152,.32)
    tone(at,hz*2.14,.12,.15)
save("forge")

tone(.03,1210,.083,.25)
tone(.135,1590,.09,.24)
hiss(.15,.12,.14,.21,11)
bubbles(.18,.44,24)
for i,hz in enumerate((660,830,988)):
    tone(.39+i*.065,hz,.137,.197)
save("brew")

# Higher tier cards use a delayed impact at the corresponding animation contact.
for name,at,base in [('dash',.27,185),('cleave',.32,112),('pierce',.39,244),('shatterstrike',.39,134)]:
    hiss(.024,.083,.152,.39,19)
    tone(.016,255,.13,.19,860 if name=='pierce' else -480)
    if name=='shatterstrike':
        for i in range(6):
            tone(.049+i*.033,685+i*187,.06,.27)
    if name=='cleave':
        hiss(.112,.07,.122,.45,8)
    hiss(at,.002,.07,.53,4)
    tone(at,base,.09,.93,-base*3)
    tone(at,base*.55,.145,.54,-60)
    for mult in (4,7.3,10.6):
        tone(at,base*mult,.124,.22)
    save(name)

for name,at,key in [('sporerain',.36,990),('needle',.27,1420),('extract',.295,730),
                    ('ignite',.39,262),('catalyze',.36,550),('twin',.39,826)]:
    tone(.018,key,.094,.207,610)
    if name=='needle':
        hiss(.02,.045,.065,.34,5)
        tone(.08,2250,.084,.13,-4320)
    else:
        bubbles(.03,at-.05,14)
    if name=='twin':
        tone(.04,key*1.5,.163,.17,-695)
        tone(at,1236,.216,.22)
    if name=='ignite':
        hiss(at,.002,.069,.69,11)
        tone(at,122,.107,.94,-270)
    if name=='sporerain':
        hiss(.09,.14,.17,.26,4)
    tone(at,key*.4,.076,.46,-190)
    tone(at,key*1.27,.128,.26,201)
    bubbles(at,.31,22 if name=='sporerain' else 10)
    save(name)
