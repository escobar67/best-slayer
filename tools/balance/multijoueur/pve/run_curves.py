import sys; sys.path.insert(0, '.')
from sim import *
import statistics as st
SEEDS = 40
MINS = [5, 10, 15, 20, 25]
CONF = {
 "moyen_test": dict(policy="moyen", extras=False, forge=False),
 "moyen_reel": dict(policy="moyen", extras=True, forge=True),
 "optimise": dict(policy="optimise", extras=True, forge=True),
 "dps_pur": dict(policy="dps", extras=True, forge=True),
}
res = {}
for hid in HEROES:
    b0 = hero_block(hid); d0 = rotation(hid, b0, {"specials": {}})[0]; e0 = ehp(hid, b0)
    for name, c in CONF.items():
        for m in MINS:
            ds=[];es=[];ni=[];tr=[];det=[]
            for s in range(SEEDS):
                h = build_at(hid, m, c["policy"], 7000 + s, c["extras"], c["forge"])
                ds.append(h.dps()); es.append(h.ehp()); ni.append(len(h.items)); tr.append(len(h.gained))
                det.append(rotation(hid,h.b,h.state)[1])
            ds.sort()
            res[(hid,name,m)] = dict(dps=st.mean(ds), p90=ds[int(0.9*SEEDS)], ehp=st.mean(es), items=st.mean(ni), trans=st.mean(tr),
               dmg=st.mean(x['dmg'] for x in det), asp=st.mean(x['asp'] for x in det), sdm=st.mean(x['sdm'] for x in det),
               cd=st.mean(x['cd'] for x in det), crit=st.mean(x['crit'] for x in det), skillshare=st.mean(x['skill']/(x['skill']+x['melee']) for x in det))
    print(f"\n### {hid}  (niveau 1 : DPS {d0:.0f}, EHP {e0:.0f})")
    print("build | " + " | ".join(f"{m} min DPS (p90) / EHP" for m in MINS))
    for name in CONF:
        print(name, "|", " | ".join(f"{res[(hid,name,m)]['dps']:.0f} ({res[(hid,name,m)]['p90']:.0f}) / {res[(hid,name,m)]['ehp']:.0f}" for m in MINS))
    for name in ["moyen_test","optimise"]:
        r = res[(hid,name,20)]
        print(f"  détail 20 min {name}: objets {r['items']:.1f}, transfos {r['trans']:.1f}, dmg ×{r['dmg']:.2f}, vit.att ×{r['asp']:.2f}, comp ×{r['sdm']:.2f}, recharge {r['cd']:.2f}s, crit ×{r['crit']:.2f}, part comp {r['skillshare']*100:.0f} %")
import pickle; pickle.dump(res, open('curves.pkl','wb'))
