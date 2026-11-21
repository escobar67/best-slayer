import sys, pickle; sys.path.insert(0, '.')
from sim import *
import statistics as st
res = pickle.load(open('curves.pkl','rb'))
def dps_at(hid, name, m):
    # interpolation linéaire entre les jalons de curves.pkl
    ms=[5,10,15,20,25]
    if m<=5: return res[(hid,name,5)]['dps']*m/5 if m<5 else res[(hid,name,5)]['dps']
    for a,b in zip(ms,ms[1:]):
        if m<=b:
            f=(m-a)/(b-a); return res[(hid,name,a)]['dps']*(1-f)+res[(hid,name,b)]['dps']*f
    return res[(hid,name,25)]['dps']
UP=0.6; MT=2.5
print("== Vagues : part de la vague (65 s) nécessaire pour tout tuer, modèle du test (60 % de frappe, 2,5 cibles/coup) ; moyenne des 4 héros")
rng = random.Random(4242)
for N in (1,2,4):
  print(f"-- N = {N} (M = {M(N):.1f})")
  print("vague | minute | PV vague | " + " | ".join(["moyen_test","moyen_reel","optimise"]))
  for w in (3,5,8,10,12,15,18,20):
    qs=[compose(w,N,random.Random(1000*w+s)) for s in range(30)]
    hp=st.mean(wave_hp(q,w) for q in qs)
    m=wave_start_minute(w)+0.5
    row=[]
    for name in ["moyen_test","moyen_reel","optimise"]:
        d=st.mean(dps_at(h,name,m) for h in HEROES)*N
        row.append(f"{hp/(d*UP*MT)/65*100:.0f} %")
    print(w, f"{m:.1f}", f"{hp:.0f}", *row)
print("== Ennemis : PV à la vague w")
for w in (1,5,10,15,20):
    print(w, {t: round(TYPES[t]['health']*hp_mult(w)) for t in TYPES}, "élite faucheur", round(30*hp_mult(w)*5), "dégâts ×", round(dmg_mult(w),2))
