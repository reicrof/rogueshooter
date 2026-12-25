"""Contact sheet and sound edit from Fieldwork captures. Requires FFmpeg."""
from array import array
import os
from pathlib import Path
from math import exp,sin,tau,tanh
from random import Random
from subprocess import run
from wave import open as wave_open

here=Path(__file__).resolve().parent
work = Path(os.environ.get("STUDY_OUTPUT", here.parents[1] / "zig-out/bin" / ("underfoot" if here.name == "underfoot" else "second-shift")))
reel=work/'eye-reel'
names=['Briar','Ripsaw','Hoarfrost','Nightbloom']
colors=['ffcf70','ff9561','80f5ff','ff91b5']
# Per-shot in points in frames at 30 Hz. The end of each shot is frame 210.
edit=[
    [(0,'Watch'),(60,'Scuttle'),(96,'Glare'),(138,'Snap'),(162,'Skewer')],
    [(0,'Glare'),(42,'Sprint'),(87,'Pounce'),(123,'Hit'),(141,'Shear'),(189,'Watch')],
    [(0,'Scuttle'),(72,'Dodge'),(99,'Snap'),(123,'Pounce'),(159,'Focus'),(207,'Watch')],
    [(0,'Snap'),(24,'Hit'),(42,'Wither'),(90,'Sprout'),(114,'Glare'),(156,'Bloom'),(204,'Watch')]]
fonts='/usr/share/fonts/truetype/ubuntu/Ubuntu-'
rate=44100
rng=Random(41)


def soundtrack():
    # Short, pitched seed clicks, thorn scrapes, wind and a quiet two-note
    # station ambience. These sounds are mixed into the reel only.
    sound=[0.]*(rate*28)
    low=0.
    for i in range(len(sound)):
        t=i/rate
        low+=.011*(rng.uniform(-1.,1.)-low)
        sound[i]=.096*low+.008*sin(54*tau*t)+.007*sin(82*tau*t+.51*sin(1.21*t))
    def call(t,start,end,duration,vol,noise=.24,cut=.32,decay=1.91):
        n=0.
        first=round(t*rate)
        for j in range(min(len(sound)-first,round(duration*rate))):
            u=j/(duration*rate)
            env=sin(u*tau*.5)**.39*exp(-decay*u)
            phase=tau*(start+.5*(end-start)*u)*j/rate
            n+=cut*(rng.uniform(-1,1)-n)
            tone=.71*sin(phase)+.19*sin(phase*2.073)+.1*sin(phase*3.944)
            sound[first+j]+=vol*env*(noise*n+(1-noise)*tone)
    def click(t,v=1.):
        call(t,rng.uniform(990,1520),240,.058,.245*v,.64,.545,3.8)
        call(t+.009,320,155,.08,.16*v,.43,.19,3.8)
    def rush(t,d):
        call(t,459,127,d,.38,.964,.074,1.05)
    for i,shot in enumerate(edit):
        for pos,action in shot:
            t=7*i+pos/30
            pitch=[1.,.755,1.39,1.17][i]
            if action in ['Scuttle','Sprint']:
                step=.25 if action=='Sprint' else .6
                for j in range(6 if action=='Sprint' else (4 if i==2 else 2)):
                    for k in range(3):click(t+step*j+k*.024,.38+.24*rng.random())
            elif action=='Watch':
                click(t+.14,.36)
                click(t+.19,.25)
            elif action=='Glare':
                for j in range(12):
                    call(t+.121+.057*j,(391+22*j)*pitch,(287+27*j)*pitch,.12,.103,.37)
                rush(t+.18,.65)
            elif action=='Pounce':
                rush(t+.315,.451)
                click(t+.417)
                call(t+.925,196,61,.226,.38,.29)
                for j in range(4):click(t+.93+j*.021,.7)
            elif action=='Dodge':
                for j in (0,.441):
                    rush(t+j,.314)
                    click(t+j+.301,.77)
            elif action in ('Snap','Shear','Skewer'):
                for lag in {'Snap':[.41],'Shear':[.578,1.10],'Skewer':[.704]}[action]:
                    rush(t+lag-.214,.24)
                    click(t+lag,1.26)
                    click(t+lag+.041,.879)
                    call(t+lag,173,81,.174,.27,.52)
            elif action=='Hit':
                call(t+.014,340,84,.24,.48,.66)
                call(t+.051,1014,377,.215,.23,.44)
            elif action in ('Wither','Sprout'):
                for j in range(12):click(t+j*.049,.575)
                a,b=(605,127) if action=='Wither' else (182,751)
                call(t,a,b,.677,.18,.641)
            elif action=='Focus':
                call(t+.056,377,1287,.847,.113,.29,.12,.23)
                call(t+.935,1756,219,.349,.23,.53)
                click(t+.941)
            elif action=='Bloom':
                rush(t+.282,.677)
                for j in range(8):
                    call(t+.392+j*.062,367+j*104,272+j*74,.391,.104,.388)
    audio=array('h')
    for i,v in enumerate(sound):
        peak=29100*min(1,i/(.1*rate),(len(sound)-i)/(.167*rate))
        for delay in [1749,2897]:
            audio.append(round(peak*tanh(2.1*(v+(.19*sound[i-delay] if i>=delay else 0)))))
    with wave_open(str(work/'eye.wav'),'wb') as f:
        f.setparams((2,2,rate,0,'NONE','NONE'))
        f.writeframes(audio.tobytes())


def ffmpeg(*args):
    run(['ffmpeg','-v','error','-y',*args],check=True)


def title(i):
    width=(78,102,129,151)[i]
    return (f'drawbox=x=16:y=16:w={width}:h=37:color=0x21182b@0.92:t=fill,'
            f'drawbox=x=16:y=16:w=3:h=37:color=0x{colors[i]}:t=fill,'
            f'drawtext=fontfile={fonts}M.ttf:text={names[i]}:x=31:y=25:fontsize=20:fontcolor=0xfff3e8')


def sheet():
    inputs=[arg for i,j in enumerate([4,2,2,10]) for arg in ('-i',str(work/(names[i]+str(j)+'.png')))]
    titles=';'.join(f'[{i}:v]scale=736:414:flags=lanczos,{title(i)}[v{i}]' for i in range(4))
    stack=';[v0][v1][v2][v3]xstack=inputs=4:layout=0_0|740_0|0_418|740_418:fill=0x190e21'
    ffmpeg(*inputs,'-filter_complex',titles+stack,'-frames:v','1',str(here/'lineup.png'))


def movie():
    assert all((reel/f'{i:04d}.png').exists() for i in range(840))
    filters=[]
    for i,shot in enumerate(edit):
        first=i*210
        filters.extend(f"{op}:enable='between(n,{first},{first+209})'" for op in title(i).split(','))
        for (a,clip),(b,_) in zip(shot,shot[1:]+[(210,'')]):
            if b-a<10:continue
            filters.append(f'drawtext=fontfile={fonts}M.ttf:text={clip}:x=26:y=h-46:fontsize=20:'
                          f'fontcolor=0x{colors[i]}:box=1:boxborderw=8:boxcolor=0x21182b@0.91:'
                          f"enable='between(n,{first+a},{first+b-1})'")
    ffmpeg('-framerate','30','-i',str(reel/'%04d.png'),'-i',str(work/'eye.wav'),
           '-vf',','.join(filters),'-t','28','-c:v','libx264','-pix_fmt','yuv420p','-crf','17',
           '-preset','fast','-c:a','aac','-b:a','192k','-movflags','+faststart',str(here/'burrlings.mp4'))


if __name__=='__main__':
    sheet()
    soundtrack()
    movie()
