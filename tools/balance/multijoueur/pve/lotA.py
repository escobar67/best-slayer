import sys; sys.path.insert(0,'.')
import sim
from sim import *
import statistics as st
sim.OPT.update(haste=True, dr={"damage_mult":3.0,"attack_speed_mult":1.5,"skill_damage_mult":3.0}, special_cap=2, unique_limit=1)
for label,pol,ex,fo in [("moyen_test","moyen",False,False),("moyen_reel","moyen",True,True),("moyen_reel_sans_forge","moyen",True,False)]:
    out=[]
    for hid in HEROES:
        d={m: st.mean(build_at(hid,m,pol,7000+s,ex,fo).dps() for s in range(40)) for m in (10.5,20.5,26)}
        out.append(f"{hid[:4]} {7800/(0.6*d[10.5]):.0f}/{22000/(0.6*d[20.5]):.0f}/{60000/(0.6*d[26]):.0f} s (DPS20 {d[20.5]:.0f})")
    print("lot A", label, " | ".join(out))
