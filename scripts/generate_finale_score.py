"""Original score and foley. Render PCM for both speeds without changing pitch."""
from pathlib import Path
import numpy as np
import wave

out = Path(__file__).resolve().parents[1] / "Resources/assets/music"
out.mkdir(exist_ok=True)
rate = 44100

def render(speed, name):
    rng = np.random.default_rng(4109)
    t = np.arange(round(rate*8.8/speed)) / rate
    music = np.zeros_like(t)

    def note(start, hz, volume, decay, attack=.008, sweep=0, partial=0):
        x = np.maximum(t - start/speed, 0)
        env = (1-np.exp(-x/attack)) * np.exp(-x*speed/decay)
        phase = 2*np.pi*(hz*x+sweep*(1-np.exp(-x*11))/11)
        music[:] += volume * env * (np.sin(phase)+partial*np.sin(2.004*phase))

    def bell(at, hz, vol):
        for r,g,d in [(1,1,1.04),(2.005,.36,.57),(3.018,.18,.29),(4.09,.1,.11)]:
            note(at,hz*r,vol*g,d,.003)

    def noise(start, length, attack, vol, taps):
        x = np.maximum(t-start/speed,0)*speed
        y = np.convolve(rng.normal(size=len(t)), np.hanning(taps), 'same')
        music[:] += vol*y/y.std()*(1-np.exp(-x/attack))*np.exp(-x/length)

    # D minor tension, pressure valves and two slowing beats.
    for f in [73.416,110,146.83,174.614]:
        note(0,f,.104,2.13,.24,partial=.13)
    noise(0,1.74,.3,.15,304)
    for at in [.28,.47,1.14,1.36,1.87]:
        note(at,54,.55,.131,.004,63,.26)
        noise(at,.06,.005,.104,62)
    for i in range(9):
        at=.56+i*.153
        note(at,[587.33,880,1174.66][i%3],.047,.14,.003,170)
        noise(at,.038,.001,.084,9)
    noise(1.48,.56,.53,.145,21)
    # Fracture and reverberating fragments.
    note(2.12,44,.83,.39,.004,103,.22)
    noise(2.12,.23,.003,.25,12)
    noise(2.12,.58,.014,.32,182)
    for i in range(24):
        note(2.13+rng.uniform(0,.69),rng.uniform(460,2630),.054,.16,.002)
    # A single ember crosses the pass. Resolve into D major over the valley.
    bell(3.02,587.33,.18)
    for i,h in enumerate([293.66,440,493.88,659.26,739.99]):
        bell(3.5+.346*i,h,.098)
    noise(3.69,1.37,.91,.069,66)
    for at,chord in [(4.26,[98,146.83,196,246.94]),(5.53,[73.42,110,146.83,185,220,293.66])]:
        for f in chord:
            for detune in [.998,1.002]:
                note(at,f*detune,.078,2.1,.23,partial=.17)
    for at,h in [(5.53,293.66),(5.6,440),(5.72,587.33),(6.11,739.99),(6.51,880),(6.94,1174.66)]:
        bell(at,h,.179 if at<6 else .103)
    note(5.54,55,.29,.58,.044,35)
    noise(5.47,.52,.094,.061,8)
    music *= np.clip((8.8-t*speed)/.86,0,1)
    music = np.tanh(music*1.24)*.65
    stereo=[]
    for delay in [.161,.227]:
        a=round(rate*delay)
        channel=music.copy()
        channel[a:]+=.21*music[:-a]
        channel*=np.clip((8.8-t*speed)/.29,0,1)
        stereo.append(channel)
    with wave.open(str(out/name),"wb") as wav:
        wav.setparams((2,2,rate,0,"NONE","not compressed"))
        wav.writeframes((np.column_stack(stereo)*32767).astype('<i2').tobytes())
render(1,'finale.wav')
render(1.6,'finale-fast.wav')
