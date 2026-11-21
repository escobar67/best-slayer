exec(open("rules_duel_cap.py").read().split("lo, hi")[0])
import math
pairs=[("demain_9","demain_9"),("severe","demain_9"),("breche","severe"),("severe","breche"),("fantassin","fantassin"),("breche","demain_9")]
for a,v in pairs:
    row=[]
    for c,m in [("pvp_niveaux",5),("pvp_niveaux",15),("pvp_niveaux",25),("optimise",25)]:
        A,V=P[(a,c,m)],P[(v,c,m)]
        n0=math.ceil(V["hp"]/taken(A,V,A["avg_hit"])); n1=math.ceil(V["hp"]/pvp_hit(A,V,A["avg_hit"]))
        row.append(f"{n0} -> {n1} ({duel(A,V,0.5):.1f} s)")
    print(a,v," | ".join(row))
