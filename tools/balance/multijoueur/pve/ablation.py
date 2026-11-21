import sys; sys.path.insert(0, '.')
from sim import *
import statistics as st
def avg(hid,m,policy,extras,forge,N=1,S=40):
    hs=[build_at(hid,m,policy,7000+s,extras,forge,N) for s in range(S)]
    return st.mean(h.dps() for h in hs), st.mean(getattr(h,'forge_rank',0) for h in hs)
print("== Ablation 20 min, politique optimisée (DPS)")
for hid in HEROES:
    a=avg(hid,20,"optimise",False,False)[0]; b=avg(hid,20,"optimise",False,True)[0]; c=avg(hid,20,"optimise",True,False)[0]; d=avg(hid,20,"optimise",True,True)[0]
    print(f"{hid}: niveaux+boss {a:.0f} | + forge {b:.0f} (×{b/a:.2f}) | + Failles/Autels {c:.0f} (×{c/a:.2f}) | tout {d:.0f} (×{d/a:.2f})")
print("== Forge : rang moyen atteint et DPS (optimisé) solo vs N=4 (or et ferrite non divisés)")
for hid in ["fantassin","severe"]:
    for m in (10,15):
        d1,r1=avg(hid,m,"optimise",True,True,1); d4,r4=avg(hid,m,"optimise",True,True,4)
        print(f"{hid} {m} min : solo rang {r1:.1f} DPS {d1:.0f} | N=4 rang {r4:.1f} DPS {d4:.0f} (×{d4/d1:.2f})")
