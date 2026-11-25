# Fantassin Consume v4 : base v3 (fv4base.py) + reprises v4 ci-dessous (memes globales)
import os, sys
_D=os.path.dirname(os.path.abspath(__file__))
exec(compile(open(os.path.join(_D,'fv4base.py'),encoding='utf-8').read(),os.path.join(_D,'fv4base.py'),'exec'),globals())
for _f in sorted(os.listdir(_D)):
    if _f.startswith(('v4_','v5_')) and _f.endswith('.py'):
        exec(compile(open(os.path.join(_D,_f),encoding='utf-8').read(),os.path.join(_D,_f),'exec'),globals())
def bg(name,fn,*a,**k):
    """Lance fn hors de l'appel MCP (minuteur Blender) ; le resultat arrive dans <W>/bg_<name>.json."""
    import bpy,json,traceback,time
    p=W+"\\bg_%s.json"%name
    if os.path.exists(p): os.remove(p)
    def run():
        t=time.time()
        try: r=fn(*a,**k); d=dict(ok=True,res=repr(r)[:3000],s=round(time.time()-t,1))
        except Exception: d=dict(ok=False,err=traceback.format_exc()[-3000:],s=round(time.time()-t,1))
        json.dump(d,open(p,'w')); return None
    bpy.app.timers.register(run,first_interval=0.2); return p
def bg_res(name):
    import json
    p=W+"\\bg_%s.json"%name
    return json.load(open(p)) if os.path.exists(p) else None
