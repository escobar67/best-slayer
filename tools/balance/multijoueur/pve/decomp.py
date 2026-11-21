import sys; sys.path.insert(0, '.')
from sim import *
import statistics as st
from collections import Counter
def strip(h, stats=(), specials=()):
    b = h.b.copy()
    for s in stats: b.mods[s] = [m for m in b.mods[s] if False] if s not in ('max_health','armor') else b.mods[s]
    stt = {"specials": defaultdict(int, h.state["specials"])}
    for sp in specials: stt["specials"][sp] = 0
    return rotation(h.hid, b, stt)[0]
groups = {
 "dégâts (damage_mult)": (["damage_mult"], []),
 "vitesse d'attaque": (["attack_speed_mult"], []),
 "dégâts de compétence": (["skill_damage_mult"], []),
 "recharge de compétence": (["skill_cooldown_mult"], []),
 "critique": (["crit_chance","crit_damage"], []),
 "effets finisher_blast": ([], ["finisher_blast"]),
 "effets overcharge_chain": ([], ["overcharge_chain"]),
}
for policy in ["moyen", "optimise"]:
  for hid in HEROES:
    full=[]; out=defaultdict(list); spc=Counter(); rar=Counter()
    for s in range(40):
        h = build_at(hid, 20, policy, 7000+s, True, True)
        f = h.dps(); full.append(f)
        for g,(ss,sp) in groups.items():
            out[g].append(f/ max(strip(h, ss, sp),1e-6))
        for k,v in h.state["specials"].items(): spc[k]+=v/40
        for it in h.items: rar[it['rarity']]+=1/40
    print(policy, hid, "DPS", round(st.mean(full)), " | ".join(f"{g} ×{st.mean(v):.2f}" for g,v in out.items()))
    print("   effets moyens:", {k:round(v,2) for k,v in spc.items()}, " raretés:", {k:round(v,1) for k,v in rar.items()})
