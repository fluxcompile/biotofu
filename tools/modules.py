"""Lists each module's game source files from re2gc's splits.txt: python tools/modules.py ../re2gc > pc/modules.cmake"""
import re, sys
r = sys.argv[1] + '/config/GHAE08/'
for name, f in (('DOL', 'splits.txt'), ('REL', 'leon/splits.txt')):
    s = re.findall(r'^(game/\S+\.c):', open(r + f).read(), re.M)
    print('set(GAME_%s\n  %s)' % (name, '\n  '.join(s)))
