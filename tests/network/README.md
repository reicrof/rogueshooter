# Fieldwork LAN check

Run `python3 tests/network/lan.py` for a Linux loopback check with two compilers.
Run `python3 tests/network/lan.py charles@neo.local` to test with the Mac.
Add `--seconds 60` to run for one minute per host. Each leg accepts 1 to
600 seconds. The counts below describe the ten-second default and scale with
the duration. The output includes counts over 16 and 50 ms. Consecutive slow
sends no more than 100 ms apart are grouped into bursts. The first send in
each burst is reported in seconds relative to the start of its leg.

The remote host serves first, then the local host serves on a fresh socket.
Each client initiates both TCP and UDP. SSH starts the remote test and carries
setup information and results. The measured traffic runs directly over IPv4.

Both machines need Python 3.9+, a C compiler and tar. The remote build uses
Clang. The local build expects the sibling Fieldwork checkout and the weapon
kit in this repository. The script sends the small set of source dependencies
and generated weapon catalog to a temporary directory on the Mac. It removes
that directory when the remote command exits.

Use a trusted LAN with direct SSH access, verified host keys and noninteractive
login. If SSH requires a password, open a temporary connection from your
terminal for the duration of the test.

```sh
work=$(mktemp -d)
ssh -MNf -o ControlPersist=15m -S "$work/ssh" charles@neo.local
python3 tests/network/lan.py --control "$work/ssh" charles@neo.local
ssh -S "$work/ssh" -O exit charles@neo.local
rmdir "$work"
```

## What the results mean

- Both machines compile `frames.c` and independently generate 600 ticks of
  test data. This exercises the Fieldwork tick counter across the 32-bit
  boundary, random stream and weapon kit. Entity IDs and positions are
  synthetic. The test uses explicit network byte order for each field.
- Each connection compares both native outputs over TCP, 720,000 bytes each way.
- For 10 seconds each endpoint sends 48-byte messages at 60 Hz and 1,200-byte
  snapshots at 20 Hz. The recipient checks every byte before acknowledging.
  A separate one-second interval allows late replies to arrive.
- Each output line reports one endpoint's send and receive counts. Round-trip
  times measure elapsed time from send to acknowledgement on the same clock.
  Reordering is counted within each message size. The test exits nonzero for
  missing, incorrect, duplicate or reordered data, or missing acknowledgements.
  Latency is reported separately.

This is a transport and serialization test. It does not run a multiplayer game
session, compare physics outcomes or test Internet routing.

For a playable 16-client match and native floating-point tests, see [Relay 149](arena/README.md).
