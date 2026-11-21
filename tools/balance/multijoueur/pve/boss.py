import sys, pickle; sys.path.insert(0, '.')
from sim import *
import statistics as st
res = pickle.load(open('curves.pkl','rb'))
from ttk import dps_at
SLOTS=[("10:00",10.5,7800,(60,90)),("20:00",20.5,22000,(60,90)),("final",26.0,60000,(120,180))]
def up(N, u1=0.6, u2=0.8):  # uptime moyen : le héros visé frappe 60 % du temps, les autres 80 %
    return (u1 + u2*(N-1))/N
print("== Boss, solo, durée (s) par héros et build (PV / (DPS × 60 %))")
for name in ["moyen_test","moyen_reel","optimise","dps_pur"]:
    print(name, " | ".join(f"{s}: " + ", ".join(f"{h[:4]} {hp/(dps_at(h,name,m)*0.6):.0f}" for h in HEROES) for s,m,hp,_ in SLOTS))
print("== Boss en coop, moyenne des héros, k = 0,75 (règle actuelle), durée (s)")
for k in (0.75, 1.0, 1.25):
  print(f"-- k = {k}")
  for name in ["moyen_test","moyen_reel","optimise"]:
    row=[]
    for s,m,hp,tg in SLOTS:
        d=st.mean(dps_at(h,name,m) for h in HEROES)
        cells=[]
        for N in (1,2,3,4):
            H=hp*(1+k*(N-1)); D=d*N*up(N)
            cells.append(f"{H/D:.0f}")
        row.append(f"{s} N1-4: " + "/".join(cells))
    print(name, " | ".join(row))
# k qui garde la durée solo constante
print("k neutre (même durée qu'en solo) avec uptime 0,6/0,8 :", [round(((N*up(N)/0.6)-1)/(N-1),2) for N in (2,3,4)])
print("k neutre avec uptime identique 0,6 :", 1.0)
# stagger
print("== Déséquilibre : seuil 100 × (1 + 0,5 (N−1)) ; gain ∝ N joueurs → étourdissements relatifs :", [round(N/(1+0.5*(N-1)),2) for N in (1,2,3,4)])
