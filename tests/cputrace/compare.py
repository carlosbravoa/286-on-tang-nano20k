#!/usr/bin/env python3
"""Compare the CPU as it is built (build/cpu_fast) with SPK286 as it comes (ref/SPK286).

  tests/cputrace/compare.py [--seeds N] [--first S] [--jobs N] [--kinds K,K]

Random programs run on both cores, in real and in protected mode, at three memory speeds. Every
bus cycle that is not a prefetch must be the same, in the same order: only the clocks may differ.
  memory, registers, muldiv, strings, events, segments   instructions, faults, INT, single step (no interrupts)
  pointers, ptrlv                   far pointers, segment loads and pushes from memory; the same with INTR held high
  tf, lv                            single step all the way; INTR held high all the way
  seglv                             segments with INTR held high: an interrupt is due in every load
Needs: build/cpu_fast made (make), ref/SPK286 with its microcode generated, verilator, nasm.
"""
import argparse, concurrent.futures, filecmp, glob, os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE)); os.chdir(ROOT)
T = 'build/cputrace'
KINDS = ('memory', 'registers', 'muldiv', 'strings', 'events', 'segments', 'pointers', 'tf', 'lv', 'seglv', 'ptrlv')

def build(name, tree):
    gen = tree + '/microcode/generated/spk286_microcode'
    first = [gen + '_pkg.sv', gen + '_rom.sv', gen + '_sync_rom.sv', tree + '/rtl/spk286_protected_pkg.sv', tree + '/rtl/spk286_tss_pkg.sv']
    rest = sorted(f for f in glob.glob(tree + '/rtl/*.sv') if not f.endswith('_pkg.sv'))
    subprocess.run(['verilator', '--cc', '--exe', '--build', '-j', '4', '-O3', '--x-assign', 'fast', '--x-initial', 'fast', '--no-timing',
                    '-Wno-fatal', '-Wno-lint', '-Wno-style', '-I' + tree + '/rtl', '--top-module', 'spk286', '-Mdir', T + '/' + name]
                   + first + rest + [HERE + '/trace.cpp'], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

def run(job):
    kind, seed, mode = job
    p = '%s/%s_%s_%d' % (T, kind, mode, seed); files = [p + x for x in ('.asm', '.bin', '.ref', '.new')]
    gen, extra = ('stepped', [kind]) if kind in ('tf', 'lv') else ('segments', ['lv']) if kind == 'seglv' else ('pointers', ['lv']) if kind == 'ptrlv' else (kind, [])
    subprocess.run([sys.executable, '%s/%s.py' % (HERE, gen), str(seed), files[0], mode] + extra, check=True)
    if subprocess.run(['nasm', '-w-all', '-f', 'bin', files[0], '-o', files[1]]).returncode: return job, 'does not assemble'
    res = 'same'
    for waits in '0', '2', '9':
        out = [subprocess.run([T + '/' + n + '/Vspk286', files[1], waits, '-1' if kind.endswith('lv') else '0', f],
                              stdout=subprocess.PIPE, text=True).stdout for n, f in (('ref', files[2]), ('new', files[3]))]
        if 'hash' not in out[0]: res = 'skipped'; break          # the program itself went astray
        if not filecmp.cmp(files[2], files[3], False): return job, 'DIFFERENT with waits ' + waits + ' (files left in ' + T + ')'
    for f in files:
        if os.path.exists(f): os.remove(f)
    return job, res

a = argparse.ArgumentParser(); a.add_argument('--seeds', type=int, default=10); a.add_argument('--first', type=int, default=1)
a.add_argument('--jobs', type=int, default=4)
a.add_argument('--kinds', default=','.join(KINDS)); a = a.parse_args(); KINDS = a.kinds.split(',')
os.makedirs(T, exist_ok=True); build('ref', 'ref/SPK286'); build('new', 'build/cpu_fast')
jobs = [(k, s, m) for k in KINDS for m in ('rm', 'pm') for s in range(a.first, a.first + a.seeds)]; count = {}
with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
    for job, res in ex.map(run, jobs):
        count.setdefault(job[0], {}).setdefault(res, 0); count[job[0]][res] += 1
        if res not in ('same', 'skipped'): print(*job, res)
for k in KINDS: print('%-8s' % k, ', '.join('%d %s' % (n, r) for r, n in count[k].items()))
sys.exit(any(r not in ('same', 'skipped') for c in count.values() for r in c))
