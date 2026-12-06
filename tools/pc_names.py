"""Writes pc/platform/names.c: the names of the enemies' move states (the EMxx_MV_ defines of src/game/emxx.c), for
the Live status window. Run again when the enemy files name more states."""
import glob, re

rows = []
for path in sorted(glob.glob('src/game/em[0-9a-f][0-9a-f].c')):
    for m in re.finditer(r'^#define EM([0-9A-F]{2})_MV_(\w+)\s+(0x[0-9A-Fa-f]+|\d+)\b', open(path, encoding='utf-8').read(), re.M):
        rows.append((int(m.group(1), 16), int(m.group(3), 0), m.group(2).lower().replace('_', ' ')))
rows.sort()
lines = ['  {0x%02x, %d, "%s"},' % r for r in rows]
open('pc/platform/names.c', 'w', newline='\n').write(
    '/* Written by tools/pc_names.py from the enemy files: the names of their move states. Don\'t edit. */\n\n'
    '#include "platform/pc.h"\n\n#include <stddef.h>\n\n'
    'const PC_MOVE_NAME pc_move_names[] = {\n' + '\n'.join(lines) + '\n  {0, 0, NULL},\n};\n')
print(len(rows), 'names')
