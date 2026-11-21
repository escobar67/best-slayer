"""Distance de recul réelle (player.gd) : 15 ticks d'étourdissement à 30 m/s², puis 60 m/s² au sol (cible nulle)."""
def dist(K, kr=0.0, stun=15):
    v = K * (1 - kr); d = 0.0; dt = 1 / 60; t = 0
    while v > 0:
        a = 30.0 if t < stun else 60.0
        v = max(0.0, v - a * dt); d += v * dt; t += 1
    return d
for K in [8.4, 14, 15.5, 20, 24, 32, 36]:
    print(K, round(dist(K), 2), "v2/60 =", round(K * K / 60, 2))
k = 10.0
while dist(k) < 4.0: k += 0.05
print("K pour 4 m :", round(k, 2))
print("Brèche kr 0,4, K 36 :", round(dist(36, 0.4), 2))
