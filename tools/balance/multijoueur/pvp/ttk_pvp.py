"""TTK héros contre héros (PVP) à partir du modèle sim.py (lecture seule des JSON)."""
import sys, math, statistics as st
sys.path.insert(0, __import__('os').path.join(__import__('os').path.dirname(__import__('os').path.abspath(__file__)), '..', 'pve'))
from sim import *
SEEDS = 40
MINS = [0, 5, 15, 25]
CONF = {"pvp_niveaux": dict(policy="moyen", extras=False, forge=False),
        "moyen_reel": dict(policy="moyen", extras=True, forge=True),
        "optimise": dict(policy="optimise", extras=True, forge=True)}
# types : part physique des dégâts (combo) ; compétence : Fantassin physique, Brèche/Demain-9 faille, Sévère tout feu
DASH_T = {"fantassin": 9, "breche": 6, "severe": 9, "demain_9": 10}
def profile(h):
    hid = h.hid; b = h.b; H = HEROES[hid]
    d, det = rotation(hid, b, h.state)
    hp = b.get("max_health"); arm = min(b.get("armor"), 150.0)
    crit = det["crit"]; dmg = det["dmg"]
    hits = H["attack"]["combo_damage"]
    fb = h.state["specials"].get("finisher_blast", 0) * LOOT["special_params"]["finisher_blast"]["damage"]
    avg_hit = (sum(hits) + fb) / len(hits) * dmg * crit
    fin_hit = (hits[2] + fb) * dmg * crit
    phys_share = 1.0 if hid == "fantassin" else (0.0 if hid == "severe" else det["melee"] / (det["melee"] + det["skill"]))
    dcd = H["stats"]["dash_cooldown"] * b.get("dash_cooldown_mult")
    # le dash ne se relance pas pendant un dash (player.gd : _start_dash seulement hors is_dashing) : cycle >= ticks du dash + 1
    dcd_t = max(1, math.ceil(dcd * 60 - 1e-6)); inv = DASH_T[hid] / max(dcd_t, DASH_T[hid] + 1)
    return dict(hp=hp, arm=arm, dps=d, avg_hit=avg_hit, fin_hit=fin_hit, phys=phys_share, dcd=dcd, inv=inv, dmg=dmg, crit=crit)
def taken(att, vic, amount):
    # part physique réduite par l'armure de la victime (F1 étape 4, plafond 60 %)
    red = min(vic["arm"] / (vic["arm"] + 100), 0.6)
    return amount * (att["phys"] * (1 - red) + (1 - att["phys"]))
P = {}
for hid in HEROES:
    for c, conf in CONF.items():
        for m in MINS:
            ps = []
            for s in range(SEEDS):
                if m == 0:
                    h = Hero(hid, random.Random(0))
                else:
                    h = build_at(hid, m, conf["policy"], 7000 + s, conf["extras"], conf["forge"])
                ps.append(profile(h))
            P[(hid, c, m)] = {k: st.mean(p[k] for p in ps) for k in ps[0]}
            P[(hid, c, m)]["inv_max"] = max(p["inv"] for p in ps)
names = {"fantassin": "Fantassin", "breche": "Brèche", "severe": "Sévère", "demain_9": "Demain-9"}
U = 0.6
for c in CONF:
    for m in MINS:
        if m == 0 and c != "pvp_niveaux":
            continue
        print(f"\n## {c} — {m} min (niveau {int(level_at(m)) if m else 1})")
        print("héros | PV | armure | DPS | coup moyen | finisher | dash cd | part invuln dash (max)")
        for hid in HEROES:
            p = P[(hid, c, m)]
            print(f"{names[hid]} | {p['hp']:.0f} | {p['arm']:.0f} | {p['dps']:.0f} | {p['avg_hit']:.0f} | {p['fin_hit']:.0f} | {p['dcd']:.2f} | {p['inv']*100:.0f} % ({p['inv_max']*100:.0f} %)")
        print("TTK attaquant -> victime : brut (DPS x 0,6) s / coups pour tuer avec i-frames 0,6 s -> s")
        print("att\\vic | " + " | ".join(names[v] for v in HEROES))
        for a in HEROES:
            row = []
            for v in HEROES:
                A = P[(a, c, m)]; V = P[(v, c, m)]
                eff_dps = taken(A, V, A["dps"]) * U
                ttk = V["hp"] / eff_dps
                hit = taken(A, V, A["avg_hit"])
                n = math.ceil(V["hp"] / hit)
                row.append(f"{ttk:.2f} s / {n} c ({(n-1)*0.6:.1f} s)")
            print(names[a], "|", " | ".join(row))
