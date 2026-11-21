"""Duel 1v1 avec i-frames 30 ticks par attaquant et plafond 50 % des PV max perdus par seconde glissante (héros)."""
exec(open("rules_half.py").read().split("for c in [")[0])
def duel(a, v, cap_s):
    hp = v["hp"]; left = hp; t = 0; hist = []
    while t < 60 * 30:
        d = pvp_hit(a, v, a["avg_hit"])
        if cap_s is not None:
            d = min(d, max(0.0, cap_s * hp - sum(x for (tt, x) in hist if t - tt < 60)))
        if d > 0:
            hist.append((t, d)); left -= d
            if left <= 1e-6: return t / 60
            t += 30
        else:
            t += 1
lo, hi = 99, 0
for c in ["pvp_niveaux", "moyen_reel", "optimise"]:
    for m in [5, 15, 25]:
        vals = []
        for a in HEROES:
            for v in HEROES:
                if "breche" in (v,): continue
                if a == "breche": continue
                vals.append(duel(P[(a,c,m)], P[(v,c,m)], 0.5))
        print(c, m, f"duel fragiles : {min(vals):.1f} - {max(vals):.1f} s")
        bv = [duel(P[(a,c,m)], P[("breche",c,m)], 0.5) for a in HEROES]
        print("   contre Brèche :", " ".join(f"{a[:4]} {x:.1f}" for a, x in zip(HEROES, bv)))
        bv = [duel(P[("breche",c,m)], P[(v,c,m)], 0.5) for v in HEROES]
        print("   Brèche contre :", " ".join(f"{v[:4]} {x:.1f}" for v, x in zip(HEROES, bv)))
