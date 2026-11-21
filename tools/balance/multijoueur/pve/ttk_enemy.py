import sys, pickle; sys.path.insert(0, '.')
from sim import *
import statistics as st
from ttk import dps_at
print("== Temps pour tuer UN ennemi (s), DPS cible unique du Fantassin (physique), sans temps mort")
for w in (5,10,15,20):
    m=wave_start_minute(w)+0.5
    row=[]
    for name in ["moyen_test","moyen_reel","optimise"]:
        d=dps_at("fantassin",name,m)
        f=30*hp_mult(w)/d; tk=70*hp_mult(w)/(d*0.75*(1-40/140)); ef=30*hp_mult(w)*5/d; et=70*hp_mult(w)*5/(d*0.75*(1-90/190))
        row.append(f"{name}: F {f:.2f} / Tank {tk:.2f} / F Élite {ef:.1f} / Tank Élite Blindé {et:.1f}")
    print(f"vague {w} (min {m:.1f}) : " + " | ".join(row))
print("== Croissance relative à 20 min (vague ~16) : PV ennemi ×%.1f, budget ×%.2f, dégâts ennemis ×%.2f" % (hp_mult(16), budget(16)/budget(1), dmg_mult(16)))
for hid in HEROES:
    b0=rotation(hid,hero_block(hid),{"specials":{}})[0]
    print(hid, "DPS ×", {n: round(dps_at(hid,n,20)/b0,1) for n in ["moyen_test","moyen_reel","optimise"]})
