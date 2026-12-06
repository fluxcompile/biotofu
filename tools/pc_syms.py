"""Unresolved symbols per module after tools/pc_check.py: the functions and data the port has to supply."""
import subprocess, glob, os, collections
def syms(m):
    D = collections.defaultdict(list); U = collections.defaultdict(set)
    for p in glob.glob('build/ck/%s/*.o' % m):
        for l in subprocess.run(['nm', p], capture_output=True, text=True).stdout.splitlines():
            k = l.split()
            if k[-2] == 'U': U[k[-1][1:]].add(os.path.basename(p)[:-2])
            elif k[-2] in 'TDBRC': D[k[-1][1:]].append(os.path.basename(p)[:-2])
    return D, U
if __name__ == '__main__':
    dD, dU = syms('dol'); lD, lU = syms('leon'); cD, cU = syms('claire')
    for n, D in (('dol', dD), ('leon', lD), ('claire', cD)):
        print(n, 'defined twice:', {k: v for k, v in D.items() if len(v) > 1})
    ud = set(dU) - set(dD); ul = set(lU) - set(lD)
    print('\nDOL undefined', len(ud)); print(*sorted(ud))
    x = [s for s in ul if s not in dD and s not in ud]
    print('\nREL-only undefined', len(x)); print(*sorted(x))
    x = [s for s in ul if s in dD]
    print('\nREL from DOL game code', len(x)); print(*sorted(x))
    print('\nclaire differs:', (set(cU) - set(cD)) ^ ul)
