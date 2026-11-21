import sys, pickle; sys.path.insert(0, '.')
from sim import *
import statistics as st
res = pickle.load(open('curves.pkl','rb'))
print("== Coups encaissables à 20 min (EHP / dégâts d'un coup, physique réduit par l'armure ; feu et Faille NON réduits)")
for name in ["moyen_test","optimise","dps_pur"]:
    for hid in HEROES:
        hs=[build_at(hid,20,{"moyen_test":"moyen","optimise":"optimise","dps_pur":"dps"}[name],7000+s,name!="moyen_test",name!="moyen_test") for s in range(20)]
        hp=st.mean(h.b.get("max_health") for h in hs); arm=st.mean(min(h.b.get("armor"),150) for h in hs)
        w=16
        fauch=15*dmg_mult(w); el=fauch*1.5; pet=30*dmg_mult(w); tir=10*dmg_mult(w)
        red=1-min(arm/(arm+100),0.6)
        print(f"{name:10s} {hid:9s} PV {hp:.0f} armure {arm:.0f} | Faucheur {hp/(fauch*red):.1f} | Faucheur Élite {hp/(el*red):.1f} | Pétard {hp/pet:.1f} | Tireur {hp/tir:.1f} | Pilon Contremaître 20:00 (26×1,4) {hp/(26*1.4*red):.1f} | Presse Recycleur (45×1,6) {hp/(45*1.6*red):.1f}")
print("== Ferrite par joueur :", {N:[(round(t,1),int(f)) for t,g,f in ECO[N]][::5] for N in (1,4)})
print("== Coût de la forge complète : or", sum(math.ceil(40*1.4**r) for r in range(7)), "+ mutations", 2*FORGE['mutations']['gold'], "; ferrite", sum(r+1 for r in range(7)))
print("== Plafond d'ennemis vivants max_alive(t) par N (plafond 60)")
for N in (1,2,3,4):
    row=[]
    for t in (0,5,10,15,20):
        v=(6+24*min(t/20,1))*M(N); row.append(f"{t}:{min(round(v),60)}{'*' if v>60 else ''}")
    tcap = (60/M(N)-6)/24*20
    print(N, row, f"plafond atteint à {tcap:.1f} min" if tcap<=20 else "jamais (≤ 30×M)", "| Horde ×1,5 :", f"{min(round(30*M(N)*1.5),60)}")
print("== Offres d'objets par joueur à 20 min : niveaux", int(level_at(20))-1, "; boss 1-2 ; Failles", RIFT_BY_MIN(20), "; Autels", ALTAR_BY_MIN(20))
