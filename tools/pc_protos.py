"""Lists declarations that disagree with the definition in a way that matters on x86: return width, and number or kind of
arguments. Needs a configured build/pc. Not every line is a bug."""
import collections, json, os, re, subprocess, tempfile
from concurrent.futures import ThreadPoolExecutor

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
os.environ['PATH'] = os.path.join(ROOT, 'tools', 'toolchain', 'mingw32', 'bin') + os.pathsep + os.environ['PATH']
TMP = tempfile.mkdtemp()

# Structs passed by value, and types wider or narrower than a word.
BY_VALUE = ('Vec', 'SVECTOR', 'VECTOR', 'CVECTOR', 'GXColor', 'DVECTOR', 'MATRIX')
PREFIXES = ('float', 'f32', 'double', 'f64', 'long long int', 'long long unsigned int', 'OSTime', 'Vec', 'SVECTOR', 'VECTOR',
            'CVECTOR', 'GXColor', 'MATRIX')


def compile_aux(job):
    """Runs one compile from the build's command database with -aux-info, which lists every prototype it saw."""
    i, entry = job
    out = '%s/aux%d.x' % (TMP, i)
    cmd = re.sub(r' -o \S+', ' -o NUL', entry['command'])
    cmd = re.sub(r' -M\w+( \S+\.d)?( -MT \S+)?', '', cmd)
    cmd = re.sub(r' -M[DTF] \S+', '', cmd)
    r = subprocess.run(cmd + ' -fsyntax-only -w -aux-info ' + out, cwd=entry['directory'], capture_output=True, text=True,
                       shell=True)
    return entry, out, r


def kind(t, ret=False):
    """How a type is passed or returned: 'w' a word, 'f' float, 'd' double, 'q' 64 bits, 'v' void, a struct's name, or
    for a return value the narrow integer types, whose upper bits the caller may read."""
    t = re.sub(r'\b(const|volatile|struct|union)\b', '', t).strip()
    if '*' in t or '[' in t or '(' in t:
        return 'w'
    t = ' '.join(t.split())
    if not ret:
        for k in PREFIXES:
            if t == k or t.startswith(k + ' '):
                t = k  # drops the parameter name
                break
    if t in ('float', 'f32'):
        return 'f'
    if t in ('double', 'f64'):
        return 'd'
    if t == 'void':
        return 'v'
    if t in ('long long int', 'long long unsigned int', 'OSTime', 's64', 'u64'):
        return 'q'
    if ret:
        if t in ('short int', 'short', 's16'):
            return 's2'
        if t in ('ushort', 'u16', 'short unsigned int'):
            return 'u2'
        if t in ('uchar', 'u8', 'unsigned char'):
            return 'u1'
        if t in ('char', 's8', 'signed char'):
            return 's1'
    if t in BY_VALUE:
        return t
    return 'w'


def split_args(a):
    """Splits an argument list at top-level commas."""
    out, depth, cur = [], 0, ''
    for ch in a:
        if ch == '(':
            depth += 1
        if ch == ')':
            depth -= 1
        if ch == ',' and depth == 0:
            out.append(cur)
            cur = ''
        else:
            cur += ch
    return out + [cur]


def arg_kinds(a):
    return [kind(x) for x in split_args(a) if x.strip() not in ('void', '...')]


db_text = subprocess.run(['ninja', '-C', os.path.join(ROOT, 'build', 'pc'), '-t', 'compdb'], capture_output=True,
                         text=True).stdout
db = [e for e in json.loads(db_text[db_text.index('['):]) if e['file'].endswith('.c') and ' -c ' in e['command']]

# name -> {(return type, arguments): {(file, line, kind)}}
defs = collections.defaultdict(dict)
decs = collections.defaultdict(dict)
with ThreadPoolExecutor(8) as pool:
    for entry, aux, r in pool.map(compile_aux, enumerate(db)):
        if not os.path.exists(aux):
            print('fail', entry['file'], r.stderr[:300])
            continue
        for line in open(aux, errors='replace'):
            g = re.match(r'/\* (.*?):(\d+):(\w)(\w) \*/ (?:extern|static) (.*?)(\w+) \((.*)\);', line)
            if not g or line.split('*/')[1].startswith(' static'):
                continue
            path, num, how, what, ret, name, args = g.groups()
            path = path.replace('\\', '/')
            args = args.split('); /*')[0]
            if 'stubs.c' in path or 'toolchain' in path or 'SDL' in path:
                continue
            where = (path.split('biotofu/')[-1].replace('../', ''), int(num), how)
            (defs if what == 'F' else decs)[name].setdefault((ret.strip(), args), set()).add(where)
        os.remove(aux)

count = 0
for name in sorted(defs):
    for (def_ret, def_args), def_at in defs[name].items():
        for (ret, args), dec_at in decs.get(name, {}).items():
            why = []
            if kind(ret, True) != kind(def_ret, True) and kind(ret, True) != 'v':
                why.append('ret %s<-%s' % (ret, def_ret))
            if args.strip() not in ('', '/* ??? */') and arg_kinds(args) != arg_kinds(def_args):
                why.append('args (%s) vs def (%s)' % (args, def_args))
            if why:
                count += 1
                print(name, ';'.join(why), '| def', sorted(def_at)[0][:2], '| dec',
                      sorted((f, i) for f, i, k in dec_at)[:6], len(dec_at))
print(count, 'mismatches')
os.rmdir(TMP)
