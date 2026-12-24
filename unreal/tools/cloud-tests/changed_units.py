"""Liste les .cpp touchés depuis un commit (fichiers non suivis compris), directement ou par un en-tête inclus de proche en proche.
Usage : changed_units.py <Source/BestSlayer> <commit>"""
import os
import re
import subprocess
import sys

src, ref = os.path.realpath(sys.argv[1]), sys.argv[2]


def git(*args):
    return subprocess.run(["git", "-C", src, *args], check=True, capture_output=True, text=True).stdout.split("\0")



touched = {os.path.basename(p) for p in git("diff", "-z", "--name-only", ref) + git("ls-files", "-z", "--others", "--exclude-standard") if p.endswith((".h", ".cpp"))}
files = [os.path.join(d, n) for d, _, names in os.walk(src) for n in names if n.endswith((".h", ".cpp"))]
# Rapprochement par nom de fichier : au pire un .cpp de trop, jamais un oubli
includes = {f: {os.path.basename(i) for i in re.findall(r'^\s*#\s*include\s+"([^"]+)"', open(f, encoding="utf-8").read(), re.M)} for f in files}
grown = True
while grown:
    more = {os.path.basename(f) for f, inc in includes.items() if f.endswith(".h") and inc & touched} - touched
    touched |= more
    grown = bool(more)
for f in sorted(files):
    if f.endswith(".cpp") and (os.path.basename(f) in touched or includes[f] & touched):
        print(f)
