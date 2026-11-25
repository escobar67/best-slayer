# Fantassin Consume v4 : base v3 (fv4base.py) + reprises v4 ci-dessous (memes globales)
import os, sys
_D=os.path.dirname(os.path.abspath(__file__))
exec(compile(open(os.path.join(_D,'fv4base.py'),encoding='utf-8').read(),os.path.join(_D,'fv4base.py'),'exec'),globals())
for _f in sorted(os.listdir(_D)):
    if _f.startswith('v4_') and _f.endswith('.py'):
        exec(compile(open(os.path.join(_D,_f),encoding='utf-8').read(),os.path.join(_D,_f),'exec'),globals())
