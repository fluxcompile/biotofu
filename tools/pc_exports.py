"""Writes pc/re2_exports.def: what leon.dll and claire.dll take from biotofu.exe. Run after tools/pc_check.py.
Variables are marked DATA, as found in a linked build/pc/biotofu.exe: without it the DLLs would get a jump stub instead.
C runtime functions stay in the DLLs' own runtime import."""
import os, subprocess
import pc_syms
CRT = set('memcpy memset strcat strchr strcmp strcpy strlen strncmp strrchr strstr sprintf vsprintf atoi atan pow sin fabs srand __chkstk_ms'.split())
D, U = pc_syms.syms('leon')
nm = subprocess.run([os.path.abspath('tools/toolchain/mingw32/bin/nm.exe'), 'build/pc/biotofu.exe'], capture_output=True, text=True, check=True).stdout
data = {l.split()[2][1:] for l in nm.splitlines() if len(l.split()) == 3 and l.split()[1] in 'DdBbRrCG'}
lines = []
for s in sorted(set(U) - set(D) - CRT):
    lines.append('  ' + s + (' DATA' if s in data else ''))
open('pc/re2_exports.def', 'w', newline='\n').write('EXPORTS\n' + '\n'.join(lines) + '\n')
print(len(lines), 'exports')
