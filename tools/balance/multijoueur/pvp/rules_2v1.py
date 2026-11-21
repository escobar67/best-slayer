"""2 contre 1 : TTK avec i-frames par attaquant (30 ticks), globales G ticks, et plafond de PV perdus par seconde glissante."""
import math
exec(open('rules_half.py').read().split("for c in [")[0])
def ttk_2v1(a1, a2, v, G, cap_s):
    hp = v["hp"]; left = hp; t = 0; nxt = {0: 0, 1: 0}; last_global = -999; hist = []
    atts = [a1, a2]
    while t < 60 * 30:
        for i in (0, 1):
            if t >= nxt[i] and t - last_global >= G:
                d = pvp_hit(atts[i], v, atts[i]["avg_hit"])
                if cap_s is not None:
                    lost = sum(x for (tt, x) in hist if t - tt < 60)
                    d = min(d, max(0.0, cap_s * hp - lost))
                if d > 0:
                    hist.append((t, d)); left -= d; nxt[i] = t + 30; last_global = t
                    if left <= 1e-6:
                        return t / 60
        t += 1
    return None
for c in ["pvp_niveaux", "optimise"]:
    for m in [5, 15, 25]:
        out = []
        for (x, y, v) in [("demain_9","demain_9","demain_9"),("breche","demain_9","demain_9"),("severe","demain_9","fantassin"),("fantassin","fantassin","severe"),("severe","breche","breche")]:
            A1, A2, V = P[(x,c,m)], P[(y,c,m)], P[(v,c,m)]
            out.append(f"{x[:4]}+{y[:4]}->{v[:4]}: G6 {ttk_2v1(A1,A2,V,6,None):.2f} / G12+50% {ttk_2v1(A1,A2,V,12,0.5):.2f}")
        print(c, m, " | ".join(out))
