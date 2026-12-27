#!/usr/bin/env python3
"""The virtual devices of the BLE test advertiser. One description of every packet makes main/table.h (what is sent), the expected values
(check.py) and the table of README.md:   devices.py   writes both files.

Layouts: https://bthome.io/format/, custom-components/ble_monitor (MIT), Bluetooth-Devices/xiaomi-ble (Apache-2.0), avaksru/ble2homed (MIT),
README of pvvx/ATC_MiThermometer, https://github.com/google/eddystone. Payloads are own ones: the address is part of the nonce, so packets
of other devices cannot be sent from ours. Encryption, counters and tags are added on the board."""
import json, os, re, struct

HERE = os.path.dirname(os.path.abspath(__file__))


class F:
    """One number of a packet: raw = value * mul + add. fmt = struct character, '3' = 24 bits; '>' in front: big endian"""
    def __init__(self, key, val, fmt, mul=1, add=0):
        self.key, self.val, self.mul, self.add = key, val, mul, add
        self.be, self.c = fmt[0] == '>', fmt[-1]
        self.size = {'b': 1, 'B': 1, 'h': 2, 'H': 2, '3': 3, 'i': 4, 'I': 4, 'f': 4}[self.c]

    def raw(self):
        if self.c == 'f':
            return struct.pack('<f', self.val * self.mul)
        r = round(self.val * self.mul + self.add)
        b = r.to_bytes(self.size, 'big' if self.be else 'little', signed=self.c in 'bhi')
        return b


def parts(items):
    """bytes and F -> data, [(offset, F)]"""
    data, fields = b'', []
    for i in items:
        if isinstance(i, F):
            fields.append((len(data), i))
            i = i.raw()
        data += i
    return data, fields


class Frame:
    """enc: None, 'bthome', 'bthome1', 'mi5', 'mi3', 'atc'. head: service data in front of the (encrypted) body. cnt: offset of a one byte
    counter in head. event = name for `press`: sent only then. want: values that are not in an F"""
    TAIL = {None: 0, 'bthome': 8, 'bthome1': 8, 'mi5': 7, 'mi3': 4, 'atc': 4}

    def __init__(self, uuid, head, body, cnt=None, enc=None, event=None, want=None, pre=b'\x02\x01\x06', typ=0x16):
        h, hf = parts(head)
        b, bf = parts(body)
        self.p0 = len(pre) + 4
        self.pt = self.p0 + len(h)
        n = len(h) + len(b) + self.TAIL[enc]
        self.data = pre + bytes([n + 3, typ]) + struct.pack('<H', uuid) + h + b
        self.total = self.p0 + n
        assert self.total <= 31, (self.total, self.data.hex())
        self.fields = [(self.p0 + o, f) for o, f in hf] + [(self.pt + o, f) for o, f in bf]
        self.cnt = 0 if cnt is None else self.p0 + cnt
        self.enc, self.event = enc, event
        self.want = {f.key: f.val for _, f in self.fields if f.key}
        self.want.update(want or {})


class Raw(Frame):  # complete advertisement
    def __init__(self, data):
        self.p0 = self.pt = self.cnt = 0
        self.data, self.total, self.fields, self.enc, self.event, self.want = data, len(data), [], None, None, {}


# ---- BTHome: id -> key, format, factor
BT = {
    0x01: ('battery', 'B', 1), 0x02: ('temperature', 'h', 100), 0x03: ('humidity', 'H', 100), 0x04: ('pressure', '3', 100),
    0x05: ('illuminance', '3', 100), 0x06: ('weight', 'H', 100), 0x07: ('weight', 'H', 100 / 0.45359237), 0x08: ('dew_point', 'h', 100),
    0x09: ('count', 'B', 1), 0x0A: ('energy', '3', 1000), 0x0B: ('power', '3', 100), 0x0C: ('voltage', 'H', 1000),
    0x0D: ('pm25', 'H', 1), 0x0E: ('pm10', 'H', 1), 0x12: ('co2', 'H', 1), 0x13: ('tvoc', 'H', 1), 0x14: ('moisture', 'H', 100),
    0x2E: ('humidity', 'B', 1), 0x2F: ('moisture', 'B', 1), 0x3D: ('count', 'H', 1), 0x3E: ('count', 'I', 1), 0x3F: ('rotation', 'h', 10),
    0x40: ('distance', 'H', 1000), 0x41: ('distance', 'H', 10), 0x42: ('duration', '3', 1000), 0x43: ('current', 'H', 1000),
    0x44: ('speed', 'H', 100), 0x45: ('temperature', 'h', 10), 0x46: ('uv_index', 'B', 10), 0x47: ('volume', 'H', 10),
    0x48: ('volume', 'H', 1000), 0x49: ('volume_flow_rate', 'H', 1000), 0x4A: ('voltage', 'H', 10), 0x4B: ('gas', '3', 1000),
    0x4C: ('gas', 'I', 1000), 0x4D: ('energy', 'I', 1000), 0x4E: ('volume', 'I', 1000), 0x4F: ('water', 'I', 1000),
    0x51: ('acceleration', 'H', 1000), 0x52: ('gyroscope', 'H', 1000), 0x55: ('volume_storage', 'I', 1000), 0x56: ('conductivity', 'H', 1),
    0x57: ('temperature', 'b', 1), 0x58: ('temperature', 'b', 1 / 0.35), 0x59: ('count', 'b', 1), 0x5A: ('count', 'h', 1),
    0x5B: ('count', 'i', 1), 0x5C: ('power', 'i', 100), 0x5D: ('current', 'h', 1000), 0x5E: ('direction', 'H', 100),
    0x5F: ('precipitation', 'H', 10), 0x60: ('channel', 'B', 1), 0x61: ('rotational_speed', 'H', 1), 0x62: ('speed', 'i', 1e6),
    0x63: ('acceleration', 'i', 1e6), 0x64: ('light_level', 'B', 1), 0x65: ('settings_revision', 'B', 1), 0x66: ('frequency', 'H', 100),
    0x67: ('progress', 'B', 1), 0xF0: ('device_type_id', 'H', 1),
}
BINARY = {0x0F: 'generic', 0x10: 'power_on', 0x11: 'opening'}
BINARY.update({0x15 + i: k for i, k in enumerate(
    'battery_low battery_charging carbon_monoxide cold connectivity door garage_door gas_detected heat light unlocked water_leak motion '
    'moving occupancy plug presence problem running safety smoke sound tamper vibration window'.split())})
BT.update({i: (k, 'B', 1) for i, k in BINARY.items()})


def objects(vals, v1=False):
    """(id, value) or (id, bytes); a repeated property gets the key name_2, name_3"""
    out, seen = [], {}
    for i, v in vals:
        if isinstance(v, bytes):
            out += [bytes([len(v) + 1, i]) if v1 else bytes([i]), v]
            continue
        k, c, mul = BT[i]
        seen[k] = seen.get(k, 0) + 1
        f = F(k + (f'_{seen[k]}' if seen[k] > 1 else ''), bool(v) if i in BINARY else v, c, mul)
        out += [bytes([(c in 'bhi') << 5 | f.size + 1, i]) if v1 else bytes([i]), f]
    return out


def bt(*vals, enc=False, pid=True, event=None, want=None):
    if enc:
        return Frame(0xFCD2, [b'\x41'], objects(vals), enc='bthome', event=event, want=want)
    return Frame(0xFCD2, [b'\x40' + (b'\x00\x00' if pid else b'')], objects(vals), cnt=2 if pid else None, event=event, want=want)


def bt1(*vals, enc=False):
    if enc:
        return Frame(0x181E, [], objects(vals, True), enc='bthome1')
    return Frame(0x181C, [b'\x02\x00\x00'], objects(vals, True), cnt=2)


# ---- MiBeacon. obj = (id, [bytes / F])
def mi(dev, *objs, ver=5, enc=False, mac=None, cap=b'', event=None, want=None):
    body = []
    for i, items in objs:
        d, _ = parts(items)
        body += [struct.pack('<HB', i, len(d))] + items
    ctl = ver << 12 | (0x10 if mac else 0) | (0x20 if cap else 0) | (0x40 if objs else 0) | (0x08 if enc else 0)
    return Frame(0xFE95, [struct.pack('<HHB', ctl, dev, 0) + (mac[::-1] if mac else b'') + cap], body, cnt=4,
                 enc=('mi5' if ver > 3 else 'mi3') if enc else None, event=event, want=want)


def temp(v): return (0x1004, [F('temperature', v, 'h', 10)])
def hum(v): return (0x1006, [F('humidity', v, 'H', 10)])
def bat(v): return (0x100A, [F('battery', v, 'B')])


DEVICES = []


def dev(name, fmt, make, enc=False, note='', key_len=16):
    """name: also in the scan response. make(mac) -> frames"""
    n = len(DEVICES) + 1
    bcd = n // 10 << 4 | n % 10
    mac = bytes([0xC0, 0xDE, 0xB7, 0x00, 0x00, bcd])  # C0..: random static; the last byte reads as the number of the device
    key = (bytes.fromhex('00112233445566778899aabbccddee') + bytes([bcd]))[:key_len] if enc else b''
    fr = make(mac)
    assert all(bool(f.enc) == enc for f in fr) and any(not f.event for f in fr), name
    DEVICES.append(dict(n=n, name=name, fmt=fmt, mac=mac, key=key, frames=fr, note=note))


PRESSES = 'press double_press triple_press long_press long_double_press long_triple_press'.split()


def bt_buttons(enc):
    ev = [(i + 1, k) for i, k in enumerate(PRESSES)] + [(0x80, 'hold_press'), (0x81, 'hold_release')]
    fr = [bt((1, 87), enc=enc)]
    fr += [bt((0x3A, bytes([c])), (0x3A, b'\x00'), enc=enc, event=k, want={'button': k}) for c, k in ev]
    return fr + [bt((0x3A, b'\x00'), (0x3A, bytes([c])), enc=enc, event='2:' + k, want={'button_2': k}) for c, k in ev]


def binaries(ids):
    return [bt(*((i, i & 1) for i in ids[k:k + 7])) for k in range(0, len(ids), 7)]


# BTHome: every object id. Ids of the same property on one device have the same value: a value that jumps is a wrong factor
dev('BT Climate', 'bthome', lambda m: [bt((1, 87), (2, 21.5), (3, 45.5), (0x0C, 2.95))])
dev('BT Air', 'bthome', lambda m: [bt((4, 1013.25), (5, 1234.56), (8, 9.27)), bt((0x0D, 12), (0x0E, 34), (0x12, 650), (0x13, 307), (0x14, 30.74))])
dev('BT Energy', 'bthome', lambda m: [bt((0x0A, 1346.067), (0x0B, 230.5), (0x43, 1.5), (0x4A, 230.1), (0x4B, 846.067)),
                                      bt((0x4C, 846.067), (0x4D, 1346.067), (0x5C, 230.5), (0x5D, 1.5))])
dev('BT Water', 'bthome', lambda m: [bt((0x47, 34.7), (0x49, 1.25), (0x4F, 19551.88), (0x55, 500.25)), bt((0x48, 34.7)), bt((0x4E, 34.7))])
dev('BT Movement', 'bthome', lambda m: [bt((0x3F, -30.7), (0x40, 7.8), (0x42, 13.39), (0x44, 2.12), (0x51, 3.123), (0x52, 22.151)),
                                        bt((0x41, 7.8), (0x62, 2.12), (0x63, 3.123))])
dev('BT Misc', 'bthome', lambda m: [bt((6, 80.3), (0x46, 5), (0x56, 1000), (0x5E, 300.15), (0x5F, 12.5), (0x60, 1), (0x61, 3500)),
                                    bt((7, 80.3), (0x64, 2), (0x65, 3), (0x66, 50.02), (0x67, 65))])
dev('BT Count', 'bthome', lambda m: [bt((i, 96)) for i in (0x09, 0x3D, 0x3E, 0x59, 0x5A, 0x5B)])
dev('BT Factors', 'bthome', lambda m: [bt((2, 21), (3, 45), (0x14, 35)), bt((0x2E, 45), (0x2F, 35), (0x45, 21)), bt((0x57, 21)), bt((0x58, 21))])
dev('BT Negative', 'bthome', lambda m: [bt((2, -12.34), (8, -20.5), (0x5B, -365690134), (0x5C, -12.78), (0x5D, -5.63))])
dev('BT Triple', 'bthome', lambda m: [bt((2, 25.06), (2, 25.11), (2, 22.55), (3, 63.27), (3, 60.71), (1, 93))], note='several values of one property')
_B = sorted(BINARY)
dev('BT Binary A', 'bthome', lambda m: binaries(_B[:14]))
dev('BT Binary B', 'bthome', lambda m: binaries(_B[14:]))
dev('BT Button', 'bthome', lambda m: bt_buttons(False), note='2 buttons')
dev('BT Dimmer', 'bthome', lambda m: [bt((1, 87), pid=False)] +
    [bt((0x3C, bytes([c, s])), pid=False, event=k, want={'dimmer': k}) for c, s, k in ((1, 3, 'rotate_left'), (2, 5, 'rotate_right'))] +
    [bt((0x3B, bytes([len(a), c]) + a), pid=False, event=k, want={'command': k})
     for c, a, k in ((0, b'', 'off'), (1, b'', 'on'), (2, b'', 'toggle'), (3, b'\x05', 'step_up'), (4, b'\x05', 'step_down'))],
    note='no packet id; steps 3, 5, 5, 5')
dev('BT Text', 'bthome', lambda m: [bt((0x53, b'\x0cHello World!'), want={'text': 'Hello World!'})])
dev('BT Raw', 'bthome', lambda m: [bt((0x54, b'\x04\xde\xad\xbe\xef'), (0xF2, b'\x00\x01\x06'), want={'raw': 'deadbeef', 'firmware': '6.1.0'})])
dev('BT Time', 'bthome', lambda m: [bt((0x50, struct.pack('<I', 1684093277)), (0xF0, 1), (0xF1, b'\x00\x01\x02\x04'),
                                       want={'timestamp': '2023-05-14T19:41:17Z', 'firmware': '4.2.1.0'})])
dev('BT With MAC', 'bthome', lambda m: [Frame(0xFCD2, [b'\x42' + m[::-1] + b'\x00\x00'], objects([(1, 87), (2, 21.5)]), cnt=8)], note='device info 0x42')
dev('BT Enc Climate', 'bthome', lambda m: [bt((1, 87), (2, 21.5), (3, 45.5), (0x0C, 2.95), enc=True)], enc=True)
dev('BT Enc Button', 'bthome', lambda m: bt_buttons(True), enc=True, note='2 buttons')
dev('BT Enc Window', 'bthome', lambda m: [bt((1, 87), (0x2D, 1), (0x3F, 12.5), enc=True)], enc=True)
dev('BT1 Climate', 'bthome1', lambda m: [bt1((1, 87), (2, 21.5), (3, 45.5))])
dev('BT1 Enc Climate', 'bthome1', lambda m: [bt1((2, 21.5), (3, 45.5), enc=True)], enc=True)

# Xiaomi MiBeacon
dev('MI LYWSDCGQ', 'mibeacon', lambda m: [mi(0x01AA, (0x100D, [F('temperature', 22.8, 'h', 10), F('humidity', 45.6, 'H', 10)]), mac=m), mi(0x01AA, bat(87), mac=m)])
dev('MI HHCCJCY01', 'mibeacon', lambda m: [mi(0x0098, o, ver=2, mac=m, cap=b'\x0d') for o in (
    temp(-5.4), (0x1007, [F('illuminance', 1234, '3')]), (0x1008, [F('moisture', 64, 'B')]), (0x1009, [F('conductivity', 599, 'H')]))])
dev('MI JQJCY01YM', 'mibeacon', lambda m: [mi(0x02DF, o, mac=m) for o in ((0x1010, [F('formaldehyde', 0.12, 'H', 100)]), temp(23.1), hum(41.5), bat(77))])
dev('MI WX08ZM', 'mibeacon', lambda m: [mi(0x040A, (0x1013, [F('consumable', 65, 'B')]), (0x1012, [F('power_on', True, 'B')]), mac=m)])
_K = ((0, 'press'), (1, 'double_press'), (2, 'long_press'))
dev('MI YEE-RC', 'mibeacon', lambda m: [mi(0x0153, bat(87), ver=3, mac=m)] +
    [mi(0x0153, (0x1001, [bytes([b, 0, k])]), ver=3, mac=m, event=('' if b == 0 else f'{b + 1}:') + e, want={'button' + ('' if b == 0 else f'_{b + 1}'): e})
     for b in (0, 2) for k, e in _K], note='buttons 1 and 3')
dev('MI YLKG08YL', 'mibeacon', lambda m: [mi(0x03B6, bat(87), ver=3, mac=m, enc=True)] +
    [mi(0x03B6, (0x1001, [bytes(b)]), ver=3, mac=m, enc=True, event=e, want={'dimmer': e})
     for b, e in (((0, 1, 3), 'press'), ((1, 5, 3), 'long_press'), ((0, 254, 4), 'rotate_left'), ((0, 3, 4), 'rotate_right'))],
    enc=True, key_len=12, note='v3, 12 byte key; steps 1, 5, 2, 3')
dev('MI MUE4094RT', 'mibeacon', lambda m: [mi(0x03DD, bat(87), ver=3, mac=m), mi(0x03DD, (0x0003, [b'\x01']), ver=3, mac=m, event='motion', want={'motion': True})],
    note='motion without "off": must clear itself after 120 s')
dev('MI MJYD02YLA', 'mibeacon', lambda m: [mi(0x07F6, bat(87), enc=True), mi(0x07F6, (0x1018, [F('light', False, 'B')]), enc=True),
    mi(0x07F6, (0x000F, [b'\x64\x00\x00']), enc=True, event='motion', want={'motion': True, 'light': True}),
    mi(0x07F6, (0x1017, [b'\x78\x00\x00\x00']), enc=True, event='no_motion', want={'motion': False})], enc=True)
dev('MI MCCGQ02HL', 'mibeacon', lambda m: [mi(0x098B, bat(87), mac=m, enc=True)] +
    [mi(0x098B, (0x1019, [bytes([v])]), mac=m, enc=True, event=e, want={'opening': not v}) for v, e in ((0, 'open'), (1, 'close'))], enc=True)
dev('MI LYWSD03MMC', 'mibeacon', lambda m: [mi(0x055B, o, mac=m, enc=True) for o in (temp(22.6), hum(46.7), bat(87))], enc=True)
dev('MI LYWSD02MMC', 'mibeacon', lambda m: [mi(0x16E4, o, enc=True) for o in (
    (0x4C01, [F('temperature', -21.25, 'f')]), (0x4C08, [F('humidity', 48.5, 'f')]), (0x4C03, [F('battery', 87, 'B')]))], enc=True, note='float values')
dev('MI MMC-W505', 'mibeacon', lambda m: [mi(0x0391, (0x2000, [F('temperature', 36.45, 'h', 100), b'\x00\x00', F('battery', 93, 'B')]), ver=5, mac=m)], note='body thermometer')
dev('MI SJWS01LM', 'mibeacon', lambda m: [mi(0x0863, (0x1014, [F('water_leak', True, 'B')]), mac=m, enc=True), mi(0x0863, (0x4A01, [F('battery_low', False, 'B')]), mac=m, enc=True)], enc=True)
dev('MI JTYJGD03MI', 'mibeacon', lambda m: [mi(0x0997, (0x1015, [F('smoke', False, 'B')]), mac=m, enc=True), mi(0x0997, bat(87), mac=m, enc=True),
    mi(0x0997, (0x1001, [b'\x00\x00\x00']), mac=m, enc=True, event='press', want={'button': 'press'})], enc=True)
dev('MI XMWXKG01YL', 'mibeacon', lambda m: [mi(0x1949, bat(87), mac=m, enc=True)] +
    [mi(0x1949, (i, [bytes([b])]), mac=m, enc=True, event=p + e, want=dict.fromkeys(w, e))
     for i, e in ((0x4E0C, 'press'), (0x4E0D, 'double_press'), (0x4E0E, 'long_press'))
     for b, p, w in ((1, '', ['button']), (2, '2:', ['button_2']), (3, 'both:', ['button', 'button_2']))], enc=True, note='2 buttons')
dev('MI Scale S400', 'mibeacon', lambda m: [mi(0x3BD5, (0x6E16, [b'\x01' + struct.pack('<II', 747 | 20 << 11 | 5120 << 18, 1)]), enc=True, want={'weight': 74.7, 'impedance': 512})], enc=True)
dev('MI ES3', 'mibeacon', lambda m: [mi(0x50FB, (0x484E, [F('occupancy', True, 'B')]), enc=True), mi(0x50FB, (0x4805, [F('illuminance', 173, 'f')]), enc=True)], enc=True)
dev('MI Unknown', 'mibeacon', lambda m: [mi(0xFFF0, (0x601D, [F('co2', 800, 'H')]), mac=m), mi(0xFFF0, bat(87), mac=m)] +
    [mi(0xFFF0, (0x0007, [bytes([v])]), mac=m, event=e, want={'door': not v}) for v, e in ((0, 'open'), (1, 'close'))], note='product id without a model')

# Thermometers with other firmware
dev('ATC1441', 'atc', lambda m: [Frame(0x181A, [m], [F('temperature', -10.5, '>h', 10), F('humidity', 42, 'B'), F('battery', 87, 'B'), F('voltage', 2.97, '>H', 1000), b'\x00'], cnt=12)])
dev('PVVX', 'pvvx', lambda m: [Frame(0x181A, [m[::-1]], [F('temperature', 21.57, 'h', 100), F('humidity', 44.96, 'H', 100), F('voltage', 2.807, 'H', 1000), F('battery', 67, 'B'), b'\x00\x00'], cnt=13)])
dev('ATC1441 Enc', 'atc', lambda m: [Frame(0x181A, [b'\x00'], [F('temperature', 21.5, 'B', 2, 80), F('humidity', 45.5, 'B', 2), F('battery', 87, 'B')], cnt=0, enc='atc')], enc=True)
dev('PVVX Enc', 'pvvx', lambda m: [Frame(0x181A, [b'\x00'], [F('temperature', 23.45, 'h', 100), F('humidity', 41.73, 'H', 100), F('battery', 61, 'B'), b'\x00'], cnt=0, enc='atc')], enc=True)

# Scales; the time in the packet is 2026-12-27 10:30:00
_T = struct.pack('<HBBBBB', 2026, 12, 27, 10, 30, 0)
def scale(flags, w, mul, event=None, want=True):
    return Frame(0x181D, [bytes([flags])], [F('weight' if want else None, w, 'H', mul), _T], event=event)
dev('Scale 1', 'scale', lambda m: [scale(0x22, 86.55, 200)] + [scale(0x23, 90.72, 100 / 0.45359237, 'lb'), scale(0x32, 100, 200, 'jin'),
    scale(0x02, 55, 200, 'measuring', False), scale(0xA2, 55, 200, 'removed', False)], note='`measuring` and `removed` must not change the weight')
def scale2(unit, flags, z, w, mul, event=None, want=('weight', 'impedance')):
    return Frame(0x181B, [bytes([unit, flags]) + _T], [F('impedance' if 'impedance' in want else None, z, 'H'), F('weight' if 'weight' in want else None, w, 'H', mul)], event=event)
dev('Scale 2', 'scale2', lambda m: [scale2(2, 0x26, 500, 70, 200)] + [scale2(2, 0x24, 0, 65.2, 200, 'weight_only', ('weight',)),
    scale2(2, 0x04, 0, 55, 200, 'measuring', ()), scale2(2, 0xA6, 486, 55, 200, 'removed', ())],
    note='`body_fat` 20.3 with the body data 180 cm, male, 1986 (in 2026)')

# Beacons and the rest
dev('iBeacon', 'ibeacon', lambda m: [Frame(0x004C, [b'\x02\x15' + bytes.fromhex('FDA50693A4E24FB1AFCFC6EB07647825')],
    [F('major', 1, '>H'), F('minor', 2, '>H'), F('tx_power', -59, 'b')], typ=0xFF, want={'uuid': 'fda50693-a4e2-4fb1-afcf-c6eb07647825'})], note='`distance` from the signal')
_E = b'\x02\x01\x06\x03\x03\xaa\xfe'
dev('Eddystone', 'eddystone', lambda m: [
    Frame(0xFEAA, [b'\x00', F('tx_power', -18, 'b')], [bytes.fromhex('00112233445566778899AABBCCDDEEFF')], pre=_E, want={'uuid': '00112233445566778899-aabbccddeeff'}),
    Frame(0xFEAA, [b'\x10', F('tx_power', -18, 'b')], [b'\x03bthome\x09'], pre=_E, want={'url': 'https://bthome.edu'}),
    Frame(0xFEAA, [b'\x20\x00'], [F('voltage', 3, '>H', 1000), F('temperature', 16.5, '>h', 256), F('adv_count', 15, '>I'), F('uptime', 491.9, '>I', 10)], pre=_E)],
    note='UID, URL and TLM in turn')
dev('iTAG', 'itag', lambda m: [Raw(b'\x02\x01\x05\x03\x02\xe0\xff\x09\x09iTAG    ')], note='presence only')
dev('Std Services', 'std', lambda m: [Frame(0x2A19, [], [F('battery', 95, 'B')], pre=b'\x02\x01\x06\x05\x16\x6e\x2a' + struct.pack('<h', 2150) + b'\x05\x16\x6f\x2a' + struct.pack('<H', 4000),
                                            want={'temperature': 21.5, 'humidity': 40})])
dev('Espruino', 'espruino', lambda m: [Frame(0x0590, [], [b'{"t":21.5,"h":48,"b":90}'], pre=b'', typ=0xFF, want={'temperature': 21.5, 'humidity': 48, 'battery': 90})])
dev('Plain Name', 'generic', lambda m: [Raw(b'\x02\x01\x06\x0b\x09Plain Name')], note='nothing to decode, presence only')

ENC = [None, 'bthome', 'bthome1', 'mi5', 'mi3', 'atc']


def hexs(b): return ','.join(f'0x{x:02x}' for x in b)


def macs(d): return ':'.join(f'{x:02X}' for x in d['mac'])


def table():
    o = ['// Made by devices.py, do not edit', '']
    for d in DEVICES:
        for k, f in enumerate(d['frames']):
            fs = [(off, x) for off, x in f.fields if x.key]
            f.nf = len(fs)
            if fs:
                o.append(f'static const field_t F{d["n"]}_{k}[] = {{' + ', '.join(
                    f'{{"{x.key}", {off}, {x.size}, {int(x.be)}, {"T_FLOAT" if x.c == "f" else "T_INT" if x.c in "bhi" else "T_UINT"}, {x.mul!r}, {x.add}}}'
                    for off, x in fs) + '};')
        o.append(f'static frame_t D{d["n"]}[] = {{')
        for k, f in enumerate(d['frames']):
            ev = f'"{f.event}"' if f.event else 'NULL'
            o.append(f'    {{{ev}, {ENC.index(f.enc)}, {len(f.data)}, {f.total}, {f.p0}, {f.pt}, {f.cnt}, {f.nf}, {f"F{d["n"]}_{k}" if f.nf else "NULL"}, {{{hexs(f.data)}}}}},')
        o.append('};')
    o += ['', 'static const device_t DEV[] = {']
    for d in DEVICES:
        o.append(f'    {{"{d["name"]}", {{{hexs(d["mac"])}}}, {{{hexs(d["key"].ljust(16, bytes(1)))}}}, {len(d["frames"])}, D{d["n"]}}},')
    return '\n'.join(o + ['};', ''])


def expected():
    return {macs(d): dict(n=d['n'], name=d['name'], fmt=d['fmt'], key=d['key'].hex(), frames=[dict(event=f.event, want=f.want) for f in d['frames']]) for d in DEVICES}


def readme():
    o = ['| # | Name | Address | fmt | Key | Values | `press` | |', '|---|---|---|---|---|---|---|---|']
    for d in DEVICES:
        v = {}
        for f in d['frames']:
            if not f.event:
                v.update(f.want)
        vals = ', '.join(f'{k} {json.dumps(x).strip(chr(34))}' for k, x in v.items())
        ev = ', '.join(f.event for f in d['frames'] if f.event)
        o.append(f'| {d["n"]} | {d["name"]} | `{macs(d)}` | {d["fmt"]} | {"`" + d["key"].hex() + "`" if d["key"] else ""} | {vals} | {ev} | {d["note"]} |')
    return '\n'.join(o)


if __name__ == '__main__':
    with open(os.path.join(HERE, 'main', 'table.h'), 'w') as f:
        f.write(table())
    p = os.path.join(HERE, 'README.md')
    s = open(p).read()
    a, b = '<!-- table -->\n', '\n<!-- end -->'
    s = s[:s.index(a) + len(a)] + readme() + s[s.index(b):]
    open(p, 'w').write(s)
    print(len(DEVICES), 'devices,', sum(len(d['frames']) for d in DEVICES), 'packets')
