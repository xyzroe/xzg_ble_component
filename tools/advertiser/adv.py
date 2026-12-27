#!/usr/bin/env python3
"""Drives the advertiser and checks its packets with the decoders of the component.

  adv.py [-p PORT] COMMAND...           list | dump [SEL] | only SEL | pause | resume | press N [EVENT] | set N VALUE NUMBER | dwell MS | burst MS
  adv.py [-p PORT] check                packets as the board makes them, over the serial port
  adv.py check FILE [--events]          packets from the air: output of `hcidump -R` (--events: those of `press` must be in it too)

check needs a C compiler and OpenSSL (SSL=/path, default /opt/local); --parse DIR: another checkout of the component."""
import argparse, glob, json, math, os, re, subprocess, sys, tempfile, time
from devices import DEVICES, HERE, expected, macs


def command(port, text, timeout=15):
    import serial
    s = serial.Serial()
    s.port, s.baudrate, s.timeout = port, 115200, 0.2
    s.open()  # DTR and RTS stay as they are, both on: changing one after the other would reset the board
    s.reset_input_buffer()
    s.write(b'\n' + text.encode() + b'\n')
    out, end = [], time.time() + timeout
    while time.time() < end:
        line = s.readline().decode(errors='replace').strip()
        if line == 'OK':
            return out
        if line.startswith('ERR'):
            sys.exit(line)
        if line.startswith('BLE advertiser'):  # it was reset after all
            out = []
            s.write(b'\n' + text.encode() + b'\n')
        elif line and not line.startswith('#'):
            out.append(line)
    sys.exit('no answer; got: ' + '\n'.join(out[-5:]))


def hcidump(path):  # LE advertising reports -> (address, data), scan responses are returned with the type 4
    text = open(path).read()
    for m in re.split(r'\n(?=[<>])', text):
        if not m.startswith('>'):
            continue
        b = bytes.fromhex(re.sub(r'[^0-9A-Fa-f]', '', m[1:]))
        if len(b) < 14 or b[0] != 4 or b[1] != 0x3E or b[3] != 2:
            continue
        i = 5
        for _ in range(b[4]):
            typ, n = b[i], b[i + 8]
            yield ':'.join(f'{x:02X}' for x in b[i + 2:i + 8][::-1]), typ, b[i + 9:i + 9 + n]
            i += 10 + n


def decode(rows, parse):
    ssl = os.environ.get('SSL', '/opt/local')
    with tempfile.TemporaryDirectory() as t:
        exe = os.path.join(t, 'decode')
        subprocess.run([os.environ.get('CC', 'cc'), '-std=gnu11', '-O1', '-DBLE_CCM_OPENSSL', *(f'-I{parse}/{d}' for d in ('host_test/stub', 'include', 'parse', 'core')),
                        f'-I{ssl}/include', '-o', exe, os.path.join(HERE, 'decode.c'), *glob.glob(f'{parse}/parse/*.c'), f'{parse}/core/ble_out.c',
                        f'-L{ssl}/lib', '-lcrypto', f'-Wl,-rpath,{ssl}/lib', '-lm'], check=True)
        r = subprocess.run([exe], input=''.join(f'{m} {k or "-"} {d.hex()}\n' for m, k, d in rows), capture_output=True, text=True, check=True)
    return [json.loads(x) for x in r.stdout.splitlines()]


def same(got, want):
    got = dict(got)
    for k in ('distance', 'body_fat'):  # made by the decoder
        if k not in want:
            got.pop(k, None)
    return got.keys() == want.keys() and all(
        math.isclose(got[k], w, abs_tol=0.0051) if isinstance(w, (int, float)) and not isinstance(w, bool) else got[k] == w for k, w in want.items())


def check(rows, parse, events, frames=None):
    exp = expected()
    rows = [r for r in rows if r[0] in exp]
    res = decode([(m, exp[m]['key'], d) for m, d in rows], parse)
    seen, count, bad = set(), {}, 0
    for i, ((m, d), r) in enumerate(zip(rows, res)):
        e = exp[m]
        count[m] = count.get(m, 0) + 1
        fit = [k for k, f in enumerate(e['frames']) if same(r['vals'], f['want']) and (frames is None or k == frames[i])]
        if not fit or r['fmt'] != e['fmt'] or r['enc'] != (3 if e['key'] else 0):
            bad += 1
            print('WRONG', e['n'], e['name'], d.hex(), r)
        seen.update((m, k) for k in fit)
    miss = [(e['n'], e['name'], f['event'] or k) for m, e in exp.items() for k, f in enumerate(e['frames']) if (m, k) not in seen and (events or not f['event'])]
    for x in miss:
        print('MISSING', *x)
    print(f'{len(rows)} packets of {len(count)} of {len(exp)} devices, {len(seen)} different ones, {bad} wrong, {len(miss)} missing')
    return bad or miss


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument('-p', '--port', default='/dev/cu.usbserial-146440')
    p.add_argument('--parse', default=os.path.join(HERE, '..', '..'))
    p.add_argument('--events', action='store_true')
    p.add_argument('cmd', nargs='+')
    a = p.parse_args()
    if a.cmd[0] != 'check':
        print('\n'.join(command(a.port, ' '.join(a.cmd))))
        return
    if len(a.cmd) > 1:
        reports = list(hcidump(a.cmd[1]))
        names = {m: d[2:].decode(errors='replace') for m, t, d in reports if t == 4 and d}
        own = {macs(d): d['name'] for d in DEVICES}
        print('names in scan responses:', sum(names.get(m) == n for m, n in own.items()), 'of', len(own), '- wrong:', [m for m in own if m in names and names[m] != own[m]])
        sys.exit(bool(check([(m, d) for m, t, d in reports if t != 4], a.parse, a.events)))
    rows = [x.split() for x in command(a.port, 'dump all', 30) if x.startswith('@')]
    sys.exit(bool(check([(r[1], bytes.fromhex(r[3])) for r in rows], a.parse, True, [int(r[2]) for r in rows])))


if __name__ == '__main__':
    main()
