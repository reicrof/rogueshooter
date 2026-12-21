"""Bake original 48 kHz mono one-shots for Second Shift. Standard library only."""
from array import array
from math import exp, sin, sqrt, tanh, tau
from pathlib import Path
from random import Random
import sys
import wave

ROOT = Path(__file__).resolve().parents[1]
RATE = 48000
OUTPUT = ROOT / "assets/audio/yard"
PREVIEW = ROOT / "examples/yard-sounds.wav"


def samples(seconds):
    return int(RATE * seconds + .5)


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    pcm = array('h', (round(v * 32767) for v in data))
    if sys.byteorder != 'little':
        pcm.byteswap()
    with wave.open(str(path), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', ''))
        f.writeframes(pcm.tobytes())


class Take:
    def __init__(self, name, length):
        self.name = name
        self.rng = Random(name)
        self.audio = [0.] * samples(length)

    def band(self, t, seconds, amp, lo, hi, rise=.0003, decay=5.):
        # Difference of two low passes. Keep low bands audible at the same gain.
        i = samples(t)
        n = min(len(self.audio) - i, samples(seconds))
        fast, slow = [1 - exp(-tau * f / RATE) for f in (hi, lo)]
        gain = amp * sqrt(2 / fast)
        a = b = 0.
        for j in range(n):
            v = self.rng.random() * 2 - 1
            a += fast * (v - a)
            b += slow * (v - b)
            self.audio[i+j] += gain * (a-b) * min(1, j/(RATE*rise)) * exp(-decay*j/n)

    def ring(self, t, seconds, amp, pitch, sweep=0.):
        i = samples(t)
        n = min(len(self.audio)-i, samples(seconds))
        phase = 0.
        for j in range(n):
            u = j/n
            phase += tau * (pitch + sweep * exp(-18*u)) / RATE
            self.audio[i+j] += amp * sin(phase) * exp(-6*u) * min(1, j/7)

    def clack(self, t, amp, pitch, length=.08):
        self.band(t, .013, amp, 900, 13500)
        self.band(t+.001, .035, amp*.8, 180, 1400)
        for f, strength in ((1, .72), (2.67, .53), (4.31, .23), (6.5, .13)):
            self.ring(t, length, strength*amp, pitch*f*self.rng.uniform(.96,1.04))

    def space(self, gain):
        # Early reflections from the canopy and platform wall, then a diffuse tail.
        direct = self.audio.copy()
        for delay, level in ((.019,.39), (.036,-.27), (.063,.25), (.094,.14), (.141,-.085), (.208,.052)):
            i = samples(delay*self.rng.uniform(.92,1.09))
            low = 0.
            for j in range(len(direct)-i):
                low += .39*(direct[j]-low)
                self.audio[i+j] += low*gain*level

    def bake(self, drive=1.3):
        # AC coupling, transient saturation and a short ramp to zero.
        out = []
        dc = 0.
        for i, v in enumerate(self.audio):
            dc += .004 * (v - dc)
            out.append(.93*tanh(drive*(v-dc))*min(1, (len(self.audio)-i)/560))
        write(OUTPUT / (self.name+'.wav'), out)
        return out


def report(name, f, duration, edge, weight, mechanism, version):
    take = Take(name+str(version), duration+.37)
    r = take.rng.uniform
    f *= r(.955,1.045)
    # Muzzle crack, short asymmetric pressure wave, low turbulent gas and hard slap.
    take.band(0,.021,edge,1100,15700,.00009)
    take.ring(.0002,.057,.92, f*1.7, f*5.3)
    take.band(.001,duration*.38,1.5,230,5400,.00045,8)
    take.band(.0018,duration*.74,1.2*weight,55,440,.001,7)
    take.ring(.002,duration*.54,weight,f,f*.9)
    take.ring(.008,duration*.61,.5*weight,f*.74,f*.53)
    for i in range(5):
        take.band(.003+i*r(.002,.005),r(.016,.052),r(.32,.84),300,r(2600,8200))
    take.band(.018,duration+.22,.53*weight,75,1250,.013,6)
    take.band(.026,duration,.18,560,4600,.028)
    if mechanism:
        take.clack(.032,.41,mechanism)
        take.clack(r(.066,.086),.32,mechanism*1.6)
    take.space(.94)
    return take.bake(1.62)


def metal(name, pitch, slide, latch, scatter):
    take = Take(name, .26)
    take.clack(0,.62,pitch)
    if slide:
        take.band(.004, slide, .52, 850, 7600, .011, 2.1)
        for i in range(10):
            take.clack(.006 + slide*i/11, .065, pitch*1.7, .022)
    take.clack(.009+slide,.92,pitch*latch,.13)
    for i in range(scatter):
        take.clack(.022+slide+take.rng.uniform(0,.052), .32, take.rng.uniform(740,1740), .102)
    take.space(.45)
    return take.bake(1.35)


def strike(kind, version):
    take = Take(kind+str(version), .39)
    r = take.rng.uniform
    take.band(0,.056,1.12,470,9800)
    take.band(.002,.135,1.35,90,1300)
    if kind == 'steel':
        for f in (585,1037,1745,2602,4770):
            take.ring(.001,r(.19,.39),.33,r(.96,1.04)*f)
        take.clack(.013,.56,456)
    elif kind == 'wood':
        take.ring(.001,.18,.93,r(140,213),91)
        for _ in range(12):
            take.band(.008+r(0,.12)**1.3,.03,r(.13,.46),600,7800)
    elif kind in ('flesh','hurt'):
        take.ring(.002,.27,1.1,56 if kind=='hurt' else 102,204)
        take.band(.018,.23,.65,40,500,.003)
        for _ in range(19):
            take.ring(r(.003,.064),r(.016,.059),.21,r(260,680),r(580,1340))
    else:
        for _ in range(14):
            take.clack(r(.005,.17),r(.04,.16),r(600,2200),.027)
    take.space(.45)
    return take.bake()


def bake():
    bank = {}
    # Fundamental, duration, high-frequency crack, low-end weight, bolt resonance.
    for name, params in {
        'pistol': (132,.27,2.1,.62,1050), 'wheel': (81,.47,1.95,1.21,0),
        'rifle': (103,.39,2.45,1.05,620), 'long': (65,.68,2.75,1.26,480),
        'auto': (151,.19,1.6,.7,1360), 'scatter': (58,.56,1.42,1.76,0),
        'patrol': (73,.41,1.73,1.29,746), 'blast': (39,.86,.85,2.35,0)
    }.items():
        for i in range(3):
            bank[name+str(i)] = report(name,*params,i)
    for kind in ('flesh','hurt','steel','stone','wood'):
        for i in range(2):
            bank[kind+str(i)] = strike(kind,i)
    # Independently triggered pieces of foley, so swapping cancels a reload.
    for name, params in {
        'catch': (1070,.009,.72,0), 'withdraw': (418,.085,1.38,1),
        'seat': (207,.019,2.37,1), 'bolt': (695,.071,.58,1),
        'open': (353,.044,1.43,2), 'shells': (916,.026,1.24,6),
        'close': (234,.011,1.78,1), 'cylinder': (1245,.047,.79,5),
        'index': (893,0,1.25,1), 'pump': (247,.093,1.74,1),
        'lever': (563,.065,.68,2), 'pin': (1831,.057,.69,3)
    }.items():
        bank[name]=metal(name,*params)
    for name, pitch in [('swing',3400), ('pouch',6800)]:
        take=Take(name,.32)
        take.band(0,.28,1.2,55,pitch/4,.09,3.6)
        take.band(.043,.22,.65,430,pitch,.067,3)
        if name=='pouch':
            take.clack(.124,.23,1334)
        bank[name]=take.bake(2)
    return bank


def demo(bank):
    reel=[0.]*samples(10.4)
    for t, name, gain in [
        (0,'pistol0',.64),(.32,'pistol1',.64),(.37,'steel0',.38),
        (.85,'catch',.37),(1.02,'withdraw',.34),(1.39,'seat',.46),(1.55,'bolt',.4),
        (2.05,'scatter1',.72),(2.12,'wood0',.43),(2.48,'pump',.44),(2.76,'close',.4),
        (3.26,'scatter2',.72),(3.37,'flesh0',.44),(3.92,'open',.44),
        (4.12,'shells',.33),(4.58,'shells',.39),(4.81,'close',.53),
        (5.4,'wheel2',.66),(5.8,'index',.33),(6.01,'wheel0',.66),
        (6.23,'cylinder',.39),(6.41,'shells',.31),(6.84,'seat',.4),(7.06,'close',.52),
        (7.71,'auto1',.54),(7.81,'auto0',.54),(7.91,'auto2',.54),(8.01,'auto1',.54),
        (8.09,'stone1',.28),(8.81,'long1',.68),(8.91,'steel1',.42),(9.13,'lever',.39),(9.42,'close',.4)
    ]:
        for i,v in enumerate(bank[name],samples(t)):
            reel[i]+=v*gain
    write(PREVIEW, (.95*tanh(v) for v in reel))


if __name__ == '__main__':
    bank = bake()
    print('Generated',len(bank),'effects in',OUTPUT)
    if '--demo' in sys.argv:
        demo(bank)
