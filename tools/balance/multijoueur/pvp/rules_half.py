"""Coups pour tuer avec les règles PVP proposées : armure contre tous les types, coup amorti (F-P2), i-frames 0,5 s par attaquant."""
import sys, math
exec(open('ttk_pvp.py').read().split("names = ")[0])
names = {"fantassin": "Fantassin", "breche": "Brèche", "severe": "Sévère", "demain_9": "Demain-9"}
S, B, C = 0.15, 0.4, 0.35
def pvp_hit(att, vic, raw):
    red = min(vic["arm"] / (vic["arm"] + 100), 0.6)
    redh = min((vic["arm"]/2) / (vic["arm"]/2 + 100), 0.6); d = raw * (att["phys"] * (1 - red) + (1 - att["phys"]) * (1 - redh))
    hp = vic["hp"]
    d = min(d, S * hp) + B * max(0.0, d - S * hp)
    return min(d, C * hp)
for c in ["pvp_niveaux", "optimise"]:
    for m in [0, 5, 15, 25]:
        if m == 0 and c != "pvp_niveaux": continue
        print(f"\n## {c} {m} min : coups pour tuer (duel, 0,5 s entre deux coups) ; avant -> après")
        print("att\\vic | " + " | ".join(names[v] for v in HEROES))
        for a in HEROES:
            row = []
            for v in HEROES:
                A = P[(a, c, m)]; V = P[(v, c, m)]
                n0 = math.ceil(V["hp"] / taken(A, V, A["avg_hit"]))
                n1 = math.ceil(V["hp"] / pvp_hit(A, V, A["avg_hit"]))
                row.append(f"{n0} -> {n1} ({(n1-1)*0.5:.1f} s)")
            print(names[a], "|", " | ".join(row))
