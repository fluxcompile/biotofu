"""Links biotofu.exe and the two DLLs without stubs and writes pc/dolphin/stubs.c and pc/rel_stubs.c: an aborting stub for
every function that has no definition, zeroed storage for game data that is only named by code main.dol never runs.
Run after adding or removing platform functions. Needs a configured build/pc."""
import glob, os, re, subprocess, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
EXE = os.path.join(ROOT, 'pc', 'dolphin', 'stubs.c')
REL = os.path.join(ROOT, 'pc', 'rel_stubs.c')
src = '\n'.join(open(f, encoding='latin-1').read() for f in glob.glob(os.path.join(ROOT, 'src', 'game', '**', '*.c'), recursive=True))


def put(path, text):
    if not os.path.exists(path) or open(path).read() != text:
        open(path, 'w', newline='\n').write(text)


def missing(target):
    r = subprocess.run(['ninja', '-C', os.path.join(ROOT, 'build', 'pc'), target], capture_output=True, text=True, errors='replace')
    out = r.stdout + r.stderr
    n = set(re.findall(r"undefined reference to [`'](\w+)'", out)) | set(re.findall(r'[Cc]annot export (\w+)', out))
    if r.returncode and not n:
        sys.exit(out[-4000:])
    if re.search(r': error: (?!ld returned)', out):
        sys.exit(re.sub(r'(?m)^.*undefined ref.*\n', '', out)[-4000:])
    return sorted(n)


def text(names, rel):
    funcs = [n for n in names if re.search(r'\b%s\s*\(' % n, src)]
    data = [n for n in names if n not in funcs]
    s = '/* Written by tools/pc_stubs.py. Functions stop the program with their name. */\n\n'
    if data:
        s += '/* Data */\n' + ''.join('long %s[0x400];\n' % n for n in data) + '\n'
    s += 'void pc_stub(const char *name);\n\n'
    s += ''.join('void %s(void) { pc_stub("%s"); }\n' % (n, n) for n in funcs)
    print(len(funcs), 'functions,', len(data), 'data:', ' '.join(data))
    return s


os.makedirs(os.path.dirname(EXE), exist_ok=True)
put(EXE, '')
put(EXE, text(missing('biotofu.exe'), False))
put(REL, '')
put(REL, text(sorted(set(missing('leon.dll')) | set(missing('claire.dll'))), True))
for t in ('biotofu.exe', 'leon.dll', 'claire.dll'):
    n = missing(t)
    if n:
        print(t, 'still lacks', n)
