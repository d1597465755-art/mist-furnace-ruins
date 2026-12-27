from pathlib import Path
import wave, math, struct
for name,notes in [('discovery',[659,988,1318]),('record',[523,659,784,1046,1568])]:
    path=Path(__file__).resolve().parents[1]/'Resources/assets/sfx'/(name+'.wav')
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,22050,0,'NONE',''))
        data=bytearray()
        for i in range(22050):
            sample=0
            for j,freq in enumerate(notes):
                age=i/22050-.085*j
                if age<0:continue
                a=age*math.tau*freq
                sample+=(math.sin(a)+.21*math.sin(a*2.01))*min(1,age*150)*math.exp(-6*age)
            data+=struct.pack('<h',int(sample*4900*min(1,(22050-i)/1200)))
        f.writeframes(data)
