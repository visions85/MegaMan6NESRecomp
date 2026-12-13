#!/usr/bin/env python3
"""Label addresses of a ca65 bank file by instruction sizes (no assembly, no ROM output).
usage: labels.py mm3/src/bankNN_*.asm origin_hex "Mega Man 3 (USA).nes" bank8
  -> prints each label's CPU address; checks the .byte lines against the ROM (mismatches = wrong sizes).
[W3a] used for the bank $12 fortress-boss tables (mm6_boss3w_*.c read them at run time by address)."""
import os, re, sys
f, org, rom, bank = sys.argv[1], int(sys.argv[2], 16), sys.argv[3], int(sys.argv[4], 16)
inc = {}
for p in ("include/zeropage.inc", "include/constants.inc", "include/hardware.inc"):
    for l in open(os.path.join(os.path.dirname(os.path.abspath(f)), "..", p)):
        m = re.match(r'\s*([A-Za-z_][A-Za-z0-9_]*)\s*:?=\s*\$([0-9A-Fa-f]+)', l)
        if m: inc[m.group(1)] = int(m.group(2), 16)
src = open(f).read().split('\n')
for l in src:
    m = re.match(r'\s*([A-Za-z_][A-Za-z0-9_]*)\s*:?=\s*\$([0-9A-Fa-f]+)', l)
    if m: inc[m.group(1)] = int(m.group(2), 16)
data = open(rom, 'rb').read()[16:]
def rb(a): return data[bank * 0x2000 + (a & 0x1FFF)]
implied = set("brk clc cld cli clv dex dey inx iny nop pha php pla plp rti rts sec sed sei tax tay tsx txa txs tya".split())
branch = set("bcc bcs beq bmi bne bpl bvc bvs".split())
pc = org; labels = {}; bad = 0
for ln, l in enumerate(src, 1):
    s = l.split(';')[0].rstrip()
    m = re.match(r'^([A-Za-z_][A-Za-z0-9_]*):\s*(.*)$', s.strip())
    if m:
        labels[m.group(1)] = pc; s = m.group(2)
    s = s.strip()
    if not s or s.startswith('.include') or s.startswith('.setcpu') or s.startswith('.segment') or ':=' in s or re.match(r'^\w+\s*=', s): continue
    if s.startswith('.byte'):
        vals = [v.strip() for v in s[5:].split(',')]
        for v in vals:
            if v.startswith('$'):
                x = int(v[1:], 16)
                if rb(pc) != x: bad += 1
            pc += 1
        continue
    if s.startswith('.word') or s.startswith('.addr'):
        pc += 2 * len(s.split(',')); continue
    if s.startswith('.res'):
        pc += int(s.split()[1].strip('$'), 16 if '$' in s else 10); continue
    if s.startswith('.'): continue
    parts = s.split(None, 1); op = parts[0].lower(); arg = parts[1].strip() if len(parts) > 1 else ''
    if op in implied or (arg in ('', 'a', 'A')): pc += 1
    elif op in branch: pc += 2
    elif op in ('jsr', 'jmp'): pc += 3
    elif arg.startswith('#'): pc += 2
    elif arg.startswith('('): pc += 3 if op == 'jmp' else 2
    else:
        base = re.split(r'[,+\-]', arg)[0].strip()
        if base.startswith('$'): v = int(base[1:], 16); size = 2 if len(base) <= 3 else 3
        elif base in inc: v = inc[base]; size = 2 if v < 0x100 else 3
        else: size = 3   # labels: absolute
        if op in ('stx','sty','ldx','ldy') and ',y' in arg.lower() and size == 2 and op in ('stx','ldx'): pass
        if size == 2 and ',y' in arg.lower() and op not in ('ldx', 'stx'): size = 3  # no zp,y except ldx/stx
        pc += size
print("# byte mismatches:", bad, file=sys.stderr)
for k, v in labels.items(): print("%04X %s" % (v, k))
