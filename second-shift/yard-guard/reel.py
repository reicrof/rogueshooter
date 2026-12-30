"""Assemble the motion study from Fieldwork captures. All sounds are synthesized."""
from array import array
from math import exp, sin, pi, tau, tanh
import os
from pathlib import Path
from random import Random
from subprocess import run
from wave import open as wave_open

here = Path(__file__).resolve().parent
work = Path(os.environ.get("STUDY_OUTPUT", here.parents[1] / "zig-out/bin" / ("underfoot" if here.name == "underfoot" else "second-shift")))
reel = work/'guard-reel'
titles = ('Baggage Hound','Droplight','Turnstile','Bellman')
rate = 44100
samples = [0.] * (rate * 16)
rng = Random(142)


def hit(start, hz, volume, length, bend=0, noise=0, attack=.003, pan=1):
    """Pitch glide with a short transient, low-passed noise and exponential release."""
    offset = round(start*rate)
    grain = 0.
    for i in range(min(round(rate*length),len(samples)-offset)):
        t = i / rate
        grain += pan*(rng.uniform(-1.,1.)-grain)
        osc = sin(tau*t*(hz + .5*bend*t/length))
        amp = volume*min(1,t/attack)*exp(-5.8*t/length)
        samples[offset+i] += (osc*(1-noise)+noise*grain)*amp


def chime(at, f, v, length):
    for pitch, gain in [(1,.52),(1.006,.23),(2.09,.23),(2.793,.25),(4.21,.097),(6.15,.043)]:
        hit(at,pitch*f,gain*v,length*1.55/(pitch**.62))
    hit(at,470,v*.5,.061,-100,.74)


def audio():
    # Distant generators and gusts over the deck.
    air = 0.
    for i in range(len(samples)):
        t=i/rate
        air += .041*(rng.uniform(-1.,1.)-air)
        samples[i] = .118*air + .015*sin(tau*49*t) + .009*sin(tau*73.6*t+.7*sin(1.6*t))
    # The tug idles, warns twice, charges and snaps shut.
    for i in range(91):
        at=i*.043
        speed=max(0,1-abs(2.49-at)*1.55)
        hit(at,59+speed*34,.076+.066*speed,.164,-5,.229)
    for t in [1,1.51]:
        chime(t,491,.18,.219)
    hit(1.9,146,.24,1.71,439,.31,.38)
    hit(2.195,90,.87,1.35,-64,.87,.291,.19)
    for t in [2.586,2.639]:
        chime(t,138,.55,.24)
        hit(t,83,.47,.43,-56,.27)
    # Electrical buzz, contactor, cable running out, then the weight hits.
    for t in [4.35,4.82,5.27,5.61]:
        hit(t,113,.098,.65,75,.16)
    for i in range(7):
        chime(5.71+.052*i,740-i*61,.151,.086)
    hit(5.74,708,.161,.56,-584,.45,.06)
    hit(6.045,77,.7,.73,-104,.24)
    chime(6.067,187,.54,.73)
    hit(6.612,172,.154,1.51,224,.21,.37)
    for i in range(9):
        hit(6.69+i*.101,363,.146,.075,115,.72)
    # Crossing relay, two flashes and the blades moving through air.
    for t in [8.69,9.23]:
        chime(t,622,.305,.65)
    hit(9.66,109,.366,.34,24,.37)
    for t in [9.911,10.35,10.859]:
        hit(t,81,.7,.568,-51,.79,.095,.099)
    chime(11.17,153,.27,.348)
    # Rise, strike, and decay of the last bell.
    hit(12.431,125,.205,2.61,52,.27,.829)
    hit(13.64,90,.292,.63,-62,.73,.132,.085)
    chime(14,233,.661,3.62)
    hit(14,61,.37,2.06,-28,.12)
    # Short, asymmetric reflections. Leave headroom at impact.
    stereo=array('h')
    for i,v in enumerate(samples):
        amp = 26700*min(1,i/(rate*.16),(len(samples)-1-i)/(rate*.28))
        for delay in (2971,4073):
            echo = samples[i-delay] if i>=delay else 0.
            stereo.append(round(amp*tanh(1.15*(v+.172*echo))))
    with wave_open(str(work/'guard.wav'),'wb') as f:
        f.setparams((2,2,rate,0,'NONE','NONE'))
        f.writeframes(stereo.tobytes())


def ffmpeg(*args):
    run(['ffmpeg','-v','error','-y',*args],check=True)


def label(i,compact=False):
    name=titles[i]
    font='/usr/share/fonts/truetype/ubuntu/Ubuntu-M.ttf'
    size=19 if compact else 23
    width=[200,149,142,134][i] if compact else [238,177,172,165][i]
    return (f'drawbox=x=16:y=16:w={width}:h=38:color=0x1a182b@0.89:t=fill,'
            'drawbox=x=16:y=16:w=3:h=38:color=0xffc681:t=fill,'
            f'drawtext=fontfile={font}:text=0{i+1}:x=30:y=24:fontsize={size}:fontcolor=0xffbe7d,'
            f'drawtext=fontfile={font}:text={name}:x={61 if compact else 68}:y=24:fontsize={size}:fontcolor=0xfff2d7')


def film():
    assert all((reel/f'{i:04d}.png').exists() for i in range(384)), 'Incomplete motion capture'
    audio()
    labels=','.join(f"{op}:enable='between(n,{96*i},{96*i+95})'" for i in range(4)
                    for op in label(i).split(','))
    ffmpeg('-framerate','24','-i',str(reel/'%04d.png'),'-i',str(work/'guard.wav'),
           '-vf',labels,'-t','16','-c:v','libx264','-pix_fmt','yuv420p','-crf','16','-preset','fast',
           '-c:a','aac','-b:a','192k','-movflags','+faststart',str(here/'yard-guard.mp4'))


def sheet():
    shots=['hound1','droplight0','turnstile2','bellman2']
    inputs=[arg for shot in shots for arg in ('-i',str(work/(shot+'.png')))]
    labels=';'.join(f'[{i}:v]scale=704:396:flags=lanczos,{label(i,True)}[v{i}]' for i in range(4))
    stack=';[v0][v1][v2][v3]xstack=inputs=4:layout=0_0|708_0|0_400|708_400:fill=0x241e31'
    ffmpeg(*inputs,'-filter_complex',labels+stack,'-frames:v','1',str(here/'lineup.png'))


if __name__=='__main__':
    sheet()
    film()
