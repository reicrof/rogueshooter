"""Mix the recorded fixed-frame cues independently of GPU readback speed."""
from array import array
from pathlib import Path
import sys
import wave

from sound import RATE, write


def mix(build, folder='stock', frames=540):
    folder = build / folder
    events = (folder/'cues.txt').read_text().splitlines()
    assert events and RATE % 60 == 0
    count = frames * (RATE // 60)
    output = [0.] * count
    stop = {}
    for line in reversed(events):
        tick, slot, gain, name = line.split()
        start = int(tick) * (RATE // 60)
        end = stop.get(slot, count)
        stop[slot] = start
        with wave.open(str(build/name), 'rb') as f:
            assert (f.getframerate(), f.getnchannels(), f.getsampwidth()) == (RATE, 1, 2)
            samples = array('h', f.readframes(end - start))
        if sys.byteorder != 'little':
            samples.byteswap()
        scale = float(gain) / 32768
        for i, sample in enumerate(samples, start):
            output[i] += scale * sample
    peak = max(map(abs, output))
    assert peak > .05
    write(folder/'mix.wav', (v * .95 / peak for v in output))


if __name__ == '__main__':
    if len(sys.argv) == 4:
        mix(Path(sys.argv[1]), sys.argv[2], int(sys.argv[3]))
    else:
        mix(Path(sys.argv[1]))
