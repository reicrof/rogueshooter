"""Encode both death outcomes and a four-colour frame study."""
from array import array
from math import sin,tau,tanh,exp
from random import Random
from wave import open as wave_open

from reel import ffmpeg,fonts,here,title,work,rate,colors
frames=work/'ends'


def audio():
    rng=Random(93)
    sound=[.006*sin(tau*57*j/rate)+.004*sin(tau*113*j/rate) for j in range(20*rate)]
    def voice(t,d,hz,end,volume,noise=.4,filtering=.19):
        offset=round(t*rate)
        prev=0
        for j in range(min(round(d*rate),len(sound)-offset)):
            u=j/(d*rate)
            env=sin(u*tau*.5)**.32*exp(-3.84*u)
            prev+=filtering*(rng.uniform(-1,1)-prev)
            wave=sin(tau*(hz+.5*(end-hz)*u)*j/rate)
            sound[offset+j]+=volume*env*(prev*noise+(1-noise)*wave)
    for i,pitch in enumerate([1,.84,1.37,1.16]):
        t=i*5+.4
        voice(t,.21,325,77,.57,.58,.54)
        voice(t+.032,.41,821*pitch,123*pitch,.163,.24)
        voice(t+.457,.209,146,74,.352,.28)
        for dt in [.465,.502,.641,.922,1.026]:
            voice(t+dt,.084,1165*pitch,278,.18,.75,.69)
        b=t+2+4/30
        voice(b-.13,.147,383*pitch,995*pitch,.14,.28)
        voice(b,.388,147,29,.645,.31)
        voice(b,.242,372,91,.668,.921,.62)
        voice(b+.017,.613,212,64,.69,.955,.047)
        for j in range(63):
            k=rng.random()**1.75
            h=230+rng.random()*911
            voice(b+k*.877,.059+.08*rng.random(),h*.35,h,.166*(1-k*.7),.67,.38)
        for j in range(13):
            voice(b+.52+rng.random()*.384,.086,856,164,.17,.67,.52)
        for j in range(3):
            voice(b+.711+j*.196,.123,184,89,.173*.55**j,.34)
    out=array('h')
    for i,v in enumerate(sound):
        peak=29100*min(1,i/(.12*rate),(len(sound)-i)/(.18*rate))
        for lag in (2017,2603):
            out.append(round(peak*tanh(1.44*(v+(.16*sound[i-lag] if i>=lag else 0)))))
    with wave_open(str(work/'burst.wav'),'wb') as f:
        f.setparams((2,2,rate,0,'NONE','NONE'))
        f.writeframes(out.tobytes())


def preview():
    inputs=[arg for i,j in enumerate([83,84,82,83]) for arg in ('-i',str(frames/f'{i*150+j:04d}.png'))]
    titles=';'.join(f'[{i}:v]scale=704:396:flags=lanczos,{title(i)}[v{i}]' for i in range(4))
    stack=';[v0][v1][v2][v3]xstack=inputs=4:layout=0_0|708_0|0_400|708_400:fill=0x190e21'
    ffmpeg(*inputs,'-filter_complex',titles+stack,'-frames:v','1',str(here/'bursts.png'))


def encode():
    ops=[]
    for i in range(4):
        f=i*150
        ops.extend(f"{op}:enable='between(n,{f},{f+149})'" for op in title(i).split(','))
        for a,b,text in [(0,59,'K   /   Death'),(60,149,'G   /   Burst')]:
            ops.append(f'drawtext=fontfile={fonts}M.ttf:text={text}:x=26:y=h-46:fontsize=20:'
                       f'fontcolor=0x{colors[i]}:box=1:boxborderw=8:boxcolor=0x21182b@0.91:'
                       f"enable='between(n,{f+a},{f+b})'")
    ffmpeg('-framerate','30','-i',str(frames/'%04d.png'),'-i',str(work/'burst.wav'),
           '-vf',','.join(ops),'-t','20','-c:v','libx264','-pix_fmt','yuv420p','-crf','17',
           '-preset','fast','-c:a','aac','-b:a','192k','-movflags','+faststart',str(here/'deaths.mp4'))


if __name__=='__main__':
    assert all((frames/f'{i:04d}.png').exists() for i in range(600))
    preview()
    audio()
    encode()
