import sys; sys.path.insert(0, '.')
import sim
from sim import *
import statistics as st
def run(label, **kw):
    old=dict(sim.OPT); sim.OPT.update(kw)
    out=[]
    for hid in HEROES:
        hs=[build_at(hid,20,"optimise",7000+s,True,True) for s in range(40)]
        hm=[build_at(hid,20,"moyen",7000+s,True,True) for s in range(40)]
        out.append((hid, st.mean(h.dps() for h in hs), st.mean(h.ehp() for h in hs), st.mean(h.dps() for h in hm), st.mean(sum(1 for i in h.items if i['rarity']=='unique') for h in hs)))
    sim.OPT.clear(); sim.OPT.update(old)
    print(label, " | ".join(f"{h[:4]} opt {d:.0f} / EHP {e:.0f} / moyen {dm:.0f} / U {u:.1f}" for h,d,e,dm,u in out))
run("actuel (code)")
run("1 Unique max par partie", unique_limit=1)
run("Uniques en couche add", unique_add=True)
run("Faille : offre rare+ au lieu d'épique+", rift_min="rare")
run("1 Unique max + Faille rare+", unique_limit=1, rift_min="rare")
print("--- rendements décroissants")
run("hâte (recharge = base / (1 + Σ réductions))", haste=True)
run("DR K : dégâts 3, vit. att. 1,5, compétence 3", dr={"damage_mult":3.0,"attack_speed_mult":1.5,"skill_damage_mult":3.0})
run("effets d'objet : 2 exemplaires max", special_cap=2)
run("paquet A : hâte + DR + effets 2 + 1 Unique", haste=True, dr={"damage_mult":3.0,"attack_speed_mult":1.5,"skill_damage_mult":3.0}, special_cap=2, unique_limit=1)
run("paquet B : A + Faille rare+", haste=True, dr={"damage_mult":3.0,"attack_speed_mult":1.5,"skill_damage_mult":3.0}, special_cap=2, unique_limit=1, rift_min="rare")
