#!/usr/bin/env python3
"""[W3a] Side-by-side check of an MM3 castle boss in the crossover against the MM3 recomp.

  m3cmp.py MM3.flog MM6_TRACE.txt [--rt F5,8F] [--frames N] [--all] [--keys x,y,an,...]

MM3.flog: a frame log of Megaman3Recomp (--frame-log FILE --frame-log-frames A:B) over the fight.
MM6_TRACE.txt: stderr of MegaManNESRemix run with MM6_B3W_TRACE=1 (and MM6_B3W_SEED=<MM3's $E4-$E7 on
its bar-full frame> for the same RNG); the boss files print MM3-shaped "[b3w]   SL rt=.. ..." lines
per object and a "[b3w] -- bar=.. rng=.." line at each frame end.

The two runs are aligned on the first frame with the bar full ($9C) (MM3 boss_hp_display). Per frame the
entities of the given MM3 routines are compared as sorted lists of (key fields), slots ignored (MM6's
slots differ). MM3 ticks its RNG at the start of a frame, MM6 (mm6_boss3w_frame) at the end: MM6's
frame-end value is compared with MM3's frame-end value ticked once. Prints the frames that differ (or all with --all) and a summary.
"""
import argparse, re, struct

E = dict(st=0x300, rt=0x320, x=0x360, xscr=0x380, y=0x3C0, hb=0x480, fc=0x4A0, t=0x500, v1=0x520, v2=0x540, v3=0x560,
         fl=0x580, ast=0x5A0, an=0x5C0)


def mm3_frames(path):
    f = open(path, 'rb')
    assert f.read(8) == b'CYCFRAME'
    f.read(4)
    while True:
        h = f.read(36)
        if len(h) < 36:
            return
        fr, c0, c1, lram, lci, lcart, lchr, lpic, laud = struct.unpack('<9I', h)
        f.seek(32 + 256, 1)
        ram = f.read(lram)
        f.seek(lci + lcart + lchr + lpic + laud, 1)
        ents = []
        for s in range(0x10, 0x20):
            g = lambda k: ram[E[k] + s]
            if not g('st') & 0x80:
                continue
            ents.append(dict(rt=g('rt'), st=g('st'), x=g('x'), y=g('y'), an=g('an'), as_=g('ast'), t=g('t'), v1=g('v1'), v2=g('v2'),
                             v3=g('v3'), hb=g('hb'), fc=g('fc'), hid=(g('fl') >> 2) & 1, slot=s))
        yield fr, dict(bar=ram[0xB0], rng='%02X%02X%02X%02X' % tuple(ram[0xE4:0xE8]), px=ram[0x360], py=ram[0x3C0]), ents


LINE = re.compile(r'\[b3w\]\s+([0-9A-F]{2}) rt=(..) st=(..) x=(..) y=(..) an=(..) as=(..) t=(..) v=(..),(..),(..) hp=(..) hb=(..) fc=(..) fl=(..)')
END = re.compile(r'\[b3w\] -- bar=(..) rng=(........) px=(..) py=(..)')


def mm6_frames(path):
    ents, n = [], 0
    for ln in open(path, errors='replace'):
        m = LINE.search(ln)
        if m:
            g = [int(v, 16) for v in m.groups()]
            ents.append(dict(slot=g[0], rt=g[1], st=g[2], x=g[3], y=g[4], an=g[5], as_=g[6], t=g[7], v1=g[8], v2=g[9], v3=g[10],
                             hb=g[12], fc=g[13], hid=(g[14] >> 2) & 1))
            continue
        m = END.search(ln)
        if m:
            yield n, dict(bar=int(m.group(1), 16), rng=m.group(2), px=int(m.group(3), 16), py=int(m.group(4), 16)), ents
            ents, n = [], n + 1


def tick(rng):
    e = [int(rng[i:i + 2], 16) for i in (0, 2, 4, 6)]
    c = ((e[0] ^ e[1]) >> 1) & 1
    for i in range(4):
        n = e[i] & 1
        e[i] = (e[i] >> 1) | (c << 7)
        c = n
    return '%02X%02X%02X%02X' % tuple(e)


def from_bar(frames):
    out, on = [], False
    for fr, g, ents in frames:
        on = on or g['bar'] == 0x9C
        if on:
            out.append((fr, g, ents))
    return out


def main():
    a = argparse.ArgumentParser()
    a.add_argument('mm3')
    a.add_argument('mm6')
    a.add_argument('--rt', default='')
    a.add_argument('--frames', type=int, default=100000)
    a.add_argument('--all', action='store_true')
    a.add_argument('--keys', default='x,y,an,as_,t,v1,v2,v3,hb,fc,hid')
    o = a.parse_args()
    rts = {int(r, 16) for r in o.rt.split(',') if r}
    keys = o.keys.split(',')
    m3, m6 = from_bar(mm3_frames(o.mm3)), from_bar(mm6_frames(o.mm6))
    if not m3 or not m6:
        raise SystemExit('no full bar in %s' % ('the MM3 log' if not m3 else 'the MM6 trace'))
    pick = lambda ents: sorted(tuple(e[k] for k in ['rt'] + keys) for e in ents if not rts or e['rt'] in rts)
    show = lambda ents: ' | '.join(' '.join('%02X' % v for v in t) for t in pick(ents))
    ndiff, first = 0, None
    n = min(len(m3), len(m6), o.frames)
    print('rel  mm3fr bar  (rt %s) mm3 / mm6' % ' '.join(keys))
    for i in range(n):
        f3, g3, e3 = m3[i]
        _, g6, e6 = m6[i]
        rng6, rng3 = g6['rng'], tick(g3['rng'])
        same = pick(e3) == pick(e6) and g3['bar'] == g6['bar']
        rng_ok = rng6 == rng3
        if not same or not rng_ok:
            ndiff += 1
            first = first if first is not None else i
        if o.all or not same or not rng_ok:
            print('%4d %5d %02X/%02X%s  3: %s' % (i, f3, g3['bar'], g6['bar'], '' if rng_ok else ' RNG %s/%s' % (rng3, rng6), show(e3)))
            print('%22s 6: %s' % ('', show(e6)))
    print('compared %d frames from the bar-full frame: %d differ%s' % (n, ndiff, '' if first is None else ' (first at +%d)' % first))


main()
