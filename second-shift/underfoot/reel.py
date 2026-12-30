"""Encode the Underfoot camera studies. Sound cues are synthesized locally."""
import os
from pathlib import Path
from array import array
from math import sin, tau, tanh, exp
from random import Random
from subprocess import run
from wave import open as wave_open

here=Path(__file__).resolve().parent
work = Path(os.environ.get("STUDY_OUTPUT", here.parents[1] / "zig-out/bin" / ("underfoot" if here.name == "underfoot" else "second-shift")))
reel=work/'litter-reel'
names=['Cinderkit','Ragwing','Burrling','Guttermaw']
measures=['32 cm tall','46 cm span','23 cm tall','15 cm tall']
rate=44100
rng=Random(32)
sound=[0.]*(rate*16)


def voice(t,hz,end,level,duration,breath=.2,edge=.35):
    """Short chirp with a pitched attack and a filtered noise component."""
    sample=round(t*rate)
    n=0.
    for i in range(min(round(duration*rate),len(sound)-sample)):
        u=i/(duration*rate)
        env=sin(u*tau*.5)**.47*exp(-2.36*u)
        phase=tau*(hz+.5*(end-hz)*u)*i/rate
        n+=edge*(rng.uniform(-1,1)-n)
        v=.79*sin(phase)+.21*sin(phase*2.008)
        sound[sample+i]+=level*env*(breath*n+(1-breath)*v)


def audio():
    wind=0.
    for i in range(len(sound)):
        wind+=.027*(rng.uniform(-1.,1.)-wind)
        t=i/rate
        sound[i]=.129*wind+.007*sin(49*tau*t)+.006*sin(81*tau*t+.79*sin(1.46*t))
    for j in range(4):
        t=j*.219
        for k in range(6):
            voice(t+.15*k,244,93,.154,.08,.71)
        voice(t+1.38,1004+j*31,1685,.141,.171,.38)
        voice(t+1.50,1560+j*32,398,.171,.234,.49)
        voice(t+1.89,349,144,.442,.411,.95,.096)
        voice(t+2.53,157,55,.312,.179,.32)
        voice(t+2.57,379,270,.236,.119,.95)
    for j in range(5):
        t=4+j*.23
        for k in range(10):
            if 4<=k<6:continue
            voice(t+.326*k,205,69,.127,.189,.889,.22)
        voice(t+1.426,1830+j*121,2263,.063,.169,.321)
        voice(t+1.715,668,195,.381,.521,.94,.176)
    for j in range(4):
        for beat in (1.19,2.62):
            t=8.+beat+j*.327
            voice(t-.36,711,803,.115,.106,.27)
            voice(t-.203,823,771,.167,.106,.29)
            voice(t,342,993,.24,.185,.346)
            voice(t+.436,501,188,.343,.135,.55)
            voice(t+.501,186,71,.194,.113,.26)
    for k in range(92):
        voice(12+rng.random()*3.7,893,173,.083,.126,.8,.169)
    for j in range(4):
        t=12+j*.272
        voice(t+1.19,171,259,.19,.681,.671,.04)
        voice(t+1.82,291,85,.33,.436,.748,.09)
        voice(t+2.283,1011,136,.34,.072,.533)
        voice(t+2.363,355,176,.27,.142,.47)
    buf=array('h')
    for i,v in enumerate(sound):
        gain=29600*min(1,i/(.118*rate),(len(sound)-i)/(.39*rate))
        for delay in (1711,2713):
            buf.append(round(gain*tanh(1.83*(v+(.204*sound[i-delay] if i>=delay else 0)))))
    with wave_open(str(work/'underfoot.wav'),'wb') as f:
        f.setparams((2,2,rate,0,'NONE','NONE'))
        f.writeframes(buf.tobytes())


def ffmpeg(*args):
    run(['ffmpeg','-v','error','-y',*args],check=True)


def label(i):
    fonts='/usr/share/fonts/truetype/ubuntu/Ubuntu-'
    width=(210,208,202,228)[i]
    at=(121,119,110,139)[i]
    return (f'drawbox=x=15:y=15:w={width}:h=36:color=0x201931@0.87:t=fill,'
            'drawbox=x=15:y=15:w=3:h=36:color=0xffc481:t=fill,'
            f'drawtext=fontfile={fonts}M.ttf:text={names[i]}:x=29:y=23:fontsize=19:fontcolor=0xfff2d7,'
            f'drawtext=fontfile={fonts}R.ttf:text={measures[i]}:x={at}:y=26:fontsize=16:fontcolor=0xffc481')


def sheet():
    inputs=[arg for i,j in enumerate([2,3,3,2]) for arg in ('-i',str(work/(names[i]+str(j)+'.png')))]
    titles=';'.join(f'[{i}:v]scale=704:396:flags=lanczos,{label(i)}[v{i}]' for i in range(4))
    stack=';[v0][v1][v2][v3]xstack=inputs=4:layout=0_0|708_0|0_400|708_400:fill=0x241e31'
    ffmpeg(*inputs,'-filter_complex',titles+stack,'-frames:v','1',str(here/'lineup.png'))


def movie():
    assert all((reel/f'{i:04d}.png').exists() for i in range(384))
    audio()
    titles=','.join(f"{op}:enable='between(n,{96*i},{96*i+95})'" for i in range(4)
                    for op in label(i).split(','))
    ffmpeg('-framerate','24','-i',str(reel/'%04d.png'),'-i',str(work/'underfoot.wav'),
           '-vf',titles,'-t','16','-c:v','libx264','-pix_fmt','yuv420p','-crf','17','-preset','fast',
           '-c:a','aac','-b:a','192k','-movflags','+faststart',str(here/'underfoot.mp4'))


if __name__=='__main__':
    sheet()
    movie()
