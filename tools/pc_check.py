"""Compiles every game file (DOL, Leon, Claire) for 32-bit x86 without linking and audits the declarations:
python tools/pc_check.py [--calls]. Reports calls that pass or return floats differently from the definition."""
import os, re, subprocess, sys, collections
from concurrent.futures import ThreadPoolExecutor
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
FL = ('-m32 -std=gnu11 -fgnu89-inline -fsigned-char -fwrapv -fno-strict-aliasing -fno-builtin -w -msse2 -mfpmath=sse -DPC_PORT -Iinclude '
      '-Wno-error=int-conversion -Wno-error=incompatible-pointer-types -Wno-error=return-mismatch '
      '-Wno-error=implicit-function-declaration -Wno-error=implicit-int').split()
cm = open('pc/modules.cmake').read()
lists = {m[0]: m[1].split() for m in re.findall(r'set\(GAME_(\w+)\s+(.*?)\)', cm, re.S)}
jobs = [(m, f, d) for m, l, d in (('dol', 'DOL', ['-DDOL']), ('leon', 'REL', []), ('claire', 'REL', ['-DCLAIRE'])) for f in lists[l]]
def run(j):
    m, f, d = j
    os.makedirs('build/ck/' + m, exist_ok=True)
    b = 'build/ck/%s/%s' % (m, f.replace('/', '_'))
    r = subprocess.run(['gcc', *FL, *d, '-c', 'src/' + f, '-aux-info', b + '.x', '-o', b + '.o'], capture_output=True, text=True)
    return j, b, r
bad = 0
decl = collections.defaultdict(list)
with ThreadPoolExecutor(8) as ex:
    for (m, f, d), b, r in ex.map(run, jobs):
        if r.returncode:
            bad += 1
            print('FAIL', m, f, '\n   '.join([''] + [l for l in r.stderr.splitlines() if 'error:' in l][:6]))
        elif m != 'claire':
            for l in open(b + '.x', encoding='utf8', errors='replace'):
                k = re.match(r'/\* (\S+?):(\d+):(\w)(\w) \*/ (.*?);(?: /\*.*)?$', l)
                if not k or '/include/' in k[1] and 'mingw' in k[1]: continue
                k2 = re.match(r'(?:extern |static )?(.*?)(\w+) \((.*)\)$', k[5])
                if k2: decl[m, k2[2]].append((k[1], int(k[2]), k[3], k[4], k2[1].strip(), '' if '???' in k2[3] else k2[3], f))
print('files', len(jobs), 'failed', bad)
def cls(t):
    """'f' float, 'd' double, 'v' void, 'i' anything passed as a 32-bit word (parameter names are ignored)."""
    if '*' in t or '[' in t: return 'i'
    w = t.replace('const', '').replace('static', '').replace('inline', '').replace('extern', '').split()
    if not w: return 'i'
    return 'f' if w[0] in ('float', 'f32') else 'd' if w[0] in ('double', 'f64') else 'v' if w[0] == 'void' else 'i'
def sig(a):
    if a.strip() in ('void', ''): return []
    a = re.sub(r'\([^()]*\) ?\([^()]*\)', '*', re.sub(r'\(\*[^()]*\)', '*', a))
    return [cls(x) for x in a.split(',')]
defs = {}
for (m, n), l in decl.items():
    for d in l:
        if d[3] == 'F': defs[m, n] = d
rep = collections.Counter(); out = []
for (m, n), l in decl.items():
    df = defs.get((m, n)) or (defs.get(('dol', n)) if m == 'leon' else None)
    if not df:
        # Library function: only report unprototyped or implicit declarations.
        for d in l:
            if d[2] in 'IO' or d[5] == '': out.append(('LIB', n, d[6], d[1], d[2], d[4], d[5]))
        continue
    for d in l:
        if d[3] == 'F': continue
        a, b = sig(df[5]), sig(d[5])
        if cls(df[4]) != cls(d[4]) and (cls(df[4]) in 'fd' or cls(d[4]) in 'fd'): out.append(('RET', n, d[6], d[1], d[2], d[4], df[4]))
        if d[5] == '':
            if 'f' in a: out.append(('EMPTY-FLOAT', n, d[6], d[1], d[2], d[5], df[5]))
        elif '...' in d[5] or '...' in df[5]: continue
        elif a[:len(b)] != b[:len(a)]: out.append(('ORDER', n, d[6], d[1], d[2], d[5], df[5]))
        elif len(b) < len(a): out.append(('FEWER', n, d[6], d[1], d[2], d[5], df[5]))
for o in out: rep[o[0]] += 1
print(dict(rep))
if '--calls' in sys.argv:
    for o in sorted(set(out)): print(*o, sep=' | ')
