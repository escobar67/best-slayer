# Mesure réseau du PvP Débordement — 2026-12-16 (lot 10, passe v2)

Chiffres MESURÉS, pas estimés. Rapports bruts (JSON + texte) : `production/qa/net/mesure-pvp-2026-12-16/`.
Cette passe remplace celle de la v1 (même date) : le rembobinage, l'outil et l'appariement des coups ont changé
après l'avis du juge réseau (`juge-lot10-reseau.md`, 5/10). Les chiffres de la v1 ne sont plus valables.

## Ce qui a été mesuré

- **Montage** : un hôte et un invité du vrai jeu, sans écran (Godot 4.7.2 Linux), ENet sur 127.0.0.1, mode
  `debordement`, 4 héros (hôte, invité en Demain-9, 2 bots de l'hôte). 90 s de mesure par profil.
- **Liaison** : aller-retour ajouté de 0 / 50 / 100 / 150 ms, 1 % de perte simulée.
- **Deux séries** : le jeu tel qu'il est (série A), puis la même chose avec `--no-fallback`, qui empêche le
  passage au débit de repli de 15 instantanés par seconde (série B, fichiers `-sansrepli`).
- **Pilotage** : les deux héros humains sont tenus par le cerveau des bots PvP (outil seulement), Brèche tenue
  ouverte.
- **Appariement** : chaque coup est apparié par son identifiant (image d'entrée de l'invité contre
  `net_input_tick` de l'hôte, tolérance 8 ticks). Plus de fenêtre de 250 ms.
- **Commande** : `GODOT=… tools/net/mesure_pvp.sh <lag_ms> 0.01 90 [--no-fallback]`.

Ce que ce montage ne dit PAS : le comportement sur un vrai réseau (Wi-Fi, gigue réelle, 4 PC).

## Résultats

Temps en millisecondes ; « méd » = médiane ; n = nombre de coups.

Série A, le jeu tel qu'il est :

| Aller-retour ajouté | RTT méd / p95 / p99 | Gigue | Coup de l'invité → appliqué chez la victime méd / p95 | Coup de l'hôte → vu par l'invité touché méd / p95 | Coup porté → confirmé chez l'attaquant méd / p95 | Rembobinage |
|---|---|---|---|---|---|---|
| +0 | 8 / 14 / 17 | 3,8 | 48 / 55 (n=83) | 40 / 72 (n=76) | 89 / 118 | 133 |
| +50 | 62 / 67 / 75 | 3,1 | 70 / 116 (n=76) | 67 / 97 (n=77) | 137 / 190 | 150 (plafond) |
| +100 | 115 / 122 / 126 | 4,8 | 98 / 130 (n=68) | 94 / 128 (n=82) | 200 / 231 | 150 (plafond) |
| +150 | 162 / 173 / 183 | 5,7 | 118 / 148 (n=67) | 115 / 137 (n=71) | 240 / 274 | 150 (plafond) |

Série B, sans débit de repli :

| Aller-retour ajouté | RTT méd / p95 | Coup de l'invité → victime méd / p95 | Coup de l'hôte → invité touché méd / p95 | Porté → confirmé méd / p95 |
|---|---|---|---|---|
| +0 | 9 / 16 | 47 / 166 (n=49) | 51 / 59 (n=49) | 83 / 208 |
| +50 | 62 / 73 | 71 / 144 (n=57) | 68 / 85 (n=81) | 137 / 211 |
| +100 | 115 / 123 | 99 / 120 (n=90) | 95 / 115 (n=77) | 185 / 223 |
| +150 | 160 / 172 | 116 / 205 (n=93) | 118 / 135 (n=73) | 241 / 309 |

Débit, instantanés et interpolation :

| Profil | Hôte montant / descendant (ko/s) | Instantanés par seconde | Temps au débit de repli | Perte vue par ENet moy. / max | Arrêts d'interpolation chez l'invité |
|---|---|---|---|---|---|
| A +0 | 11,96 / 6,92 | 17,6 | 46 s | 4,6 % / 7,8 % | 18 (350 ms) |
| A +50 | 11,14 / 6,90 | 17,6 | 46 s | 4,6 % / 7,8 % | 9 (150 ms) |
| A +100 | 11,10 / 6,90 | 17,6 | 46 s | 4,7 % / 7,8 % | 6 (800 ms) |
| A +150 | 11,57 / 6,88 | 18,7 | 26 s | 3,6 % / 6,0 % | 9 (600 ms) |
| B +0 | 13,03 / 6,80 | 20,1 | 0 s | 4,9 % / 7,8 % | 24 (1 100 ms) |
| B +50 | 12,50 / 6,87 | 20,1 | 0 s | 4,6 % / 7,8 % | 6 (100 ms) |
| B +100 | 12,29 / 6,94 | 20,1 | 0 s | 4,7 % / 7,7 % | 6 (150 ms) |
| B +150 | 12,45 / 6,95 | 20,1 | 0 s | 3,3 % / 5,5 % | 3 (100 ms) |

Interpolation effective chez l'invité : 100 ms dans toutes les passes. Environ 37 paquets perdus par la perte
simulée à chaque passe.

Rembobinage et justesse de visée. « Écart » = distance entre l'endroit où l'invité voyait sa cible quand il a
frappé et l'endroit où l'hôte l'a jugée.

| Profil | Requêtes rembobinées | Cibles ajoutées / retirées | Écart avec rembobinage méd / p95 (cm) | Écart sans rembobinage méd / p95 (cm) |
|---|---|---|---|---|
| A +0 | 361 | 22 / 13 | 0,1 / 23 | 0,8 / 92 |
| A +50 | 336 | 7 / 3 | 0,1 / 21 | 0,1 / 68 |
| A +100 | 363 | 2 / 2 | 0,3 / 33 | 0,7 / 76 |
| A +150 | 394 | 2 / 2 | 0,7 / 17 | 2,4 / 17 |
| B +0 | 223 | 3 / 0 | 0,1 / 13 | 0,2 / 52 |
| B +50 | 257 | 2 / 2 | 0,1 / 12 | 0,1 / 17 |
| B +100 | 460 | 15 / 3 | 0,1 / 69 | 0,1 / 146 |
| B +150 | 444 | 20 / 5 | 3,0 / 90 | 3,1 / 145 |

Prédiction de l'invité :

| Profil | Coups prédits | Refusés par l'hôte | Appliqués sans prédiction | Délais négatifs | Écart moyen de position |
|---|---|---|---|---|---|
| A +0 | 107 | 24 (22 %) | 1 | 0 | 3,9 cm |
| A +50 | 106 | 30 (28 %) | 3 | 2 | 6,4 cm |
| A +100 | 109 | 41 (38 %) | 3 | 1 | 4,8 cm |
| A +150 | 100 | 33 (33 %) | 6 | 1 | 4,1 cm |
| B +0 | 59 | 10 (17 %) | 4 | 1 | 1,1 cm |
| B +50 | 75 | 18 (24 %) | 2 | 0 | 3,1 cm |
| B +100 | 134 | 44 (33 %) | 2 | 0 | 1,2 cm |
| B +150 | 137 | 44 (32 %) | 10 | 0 | 1,1 cm |

## Contrôle de l'outil

Retard injecté contre retard mesuré sur le RTT : +50 → +54, +100 → +107, +150 → +154. Le plancher de 8 ms sans
retard est le temps d'une image.

## Lecture

- **Délai d'un coup** : la moitié du RTT plus 35 à 40 ms dans chaque sens. À +100 ms : 98 ms pour atteindre la
  victime, 200 ms pour que l'attaquant voie la confirmation.
- **Formule du recul** : RTT + interpolation + tampon de prédiction, plafonné à 150 ms. L'interpolation vaut
  deux périodes d'instantané : 100 ms à 20 par seconde, 133 ms à 15. **Le plafond de 150 ms est atteint dès
  17 ms d'aller-retour** à 20 instantanés par seconde, et dès 0 ms au débit de repli. Autrement dit, avec ce
  plafond, presque tous les invités sont rembobinés de 150 ms, et au-delà de 17 ms de RTT l'invité vise une
  cible plus ancienne que ce que l'hôte accepte de remonter (retard non compensé : RTT − 17 ms environ).
- **Interpolation** : les 66 ms du réglage ne respectent pas la règle des 2 périodes à 20 instantanés par
  seconde (2 × 50 = 100 ms). Le code applique donc le plus grand des deux : 100 ms mesurés. Pour tenir 66 ms il
  faudrait 30 instantanés par seconde, soit environ +50 % de débit descendant (≈ 18 ko/s par invité) : proposé,
  pas fait. Valeur proposée pour le réglage : **100**.
- **17,3 à 19,2 instantanés par seconde, 4,6 % de perte ENet** : ENet compte 3 à 8 % de perte sur 127.0.0.1
  même sans retard ni perte simulés (passe témoin : 6,2 %). Ce sont de fausses pertes : ENet n'est servi qu'une
  fois par image, les accusés arrivent trop tard et il renvoie des paquets fiables déjà reçus. Au-dessus de
  5 %, l'hôte passe au débit de repli (15 par seconde), d'où une moyenne entre 15 et 20 : 46 s sur 93 au repli
  donnent 17,6. Hypothèse appuyée par la passe témoin et la série B, pas prouvée sur un vrai réseau.
- **Le rembobinage vise plus juste** : l'écart au p95 est divisé par 2 à 4 dans 5 passes sur 8, par 1,4 à 1,6
  dans 2 (B +50, B +150), et il est égal dans A +150. Les médianes sont presque nulles avec ou sans rembobinage, parce que la victime ne bouge
  pas pendant la fenêtre dans plus de la moitié des coups (combat de mêlée entre bots) : la mesure ne
  départage que les coups sur cible mobile.
- **Pourquoi la v1 retirait plus de touches qu'elle n'en ajoutait** (20 à 37 ajoutées, 30 à 51 retirées) :
  elle rembobinait toutes les requêtes, y compris celles des projectiles, qui volent dans le présent de l'hôte.
  Ramenée dans le passé, la cible n'était plus sous le projectile. Elle reculait aussi de RTT/2 au lieu du RTT.
  En v2, seuls les coups directs sont rembobinés : 73 ajoutées contre 30 retirées sur les 8 passes, et moins
  de retraits que d'ajouts dans 5 passes, égalité dans 3.
- **Débit** : 11 à 12 ko/s descendant par invité avec repli, 12,3 à 13 sans ; 7 ko/s montant.

## Réserves

- **Un coup prédit sur quatre à un sur trois est refusé par l'hôte** (17 à 38 %), et le taux monte avec le
  retard. Le retour local de touche s'affiche donc pour des coups qui ne comptent pas. Les causes ne sont pas
  séparées : garde, invulnérabilité, cible sortie de la fenêtre de 150 ms. À creuser avant de juger le ressenti.
- Écart maximal de prédiction de 28 à 31 m dans 3 passes : attribué à une téléportation du héros par l'hôte
  (réapparition), non vérifié cette fois.
- Il reste 0 à 2 délais négatifs par passe dans l'appariement (sur 49 à 93 coups).
- Une autre session a lancé une suite de tests Godot sur la même machine pendant une partie des passes : la
  consigne « rien d'autre en parallèle » n'a pas été tenue de bout en bout. Les p95 et les arrêts
  d'interpolation peuvent en être gonflés.
- Une passe par profil, 49 à 93 coups : les p95 bougent d'une passe à l'autre. Les séries A et B ne se
  comparent pas coup pour coup.
- Les invités sont pilotés par un bot de mêlée. Les tirs (Brèche, Sévère) ne sont pas rembobinés et ne sont
  pas mesurés ici.
- Pas de gigue simulée, pas de passe à 3 invités, pas de passe sous Windows.

## Commande pour Windows (4 PC, Godot 4.7.2)

Sur chaque PC, ouvrir une invite de commandes dans le dossier du projet :

```bat
cd %USERPROFILE%\Documents\best-slayer-neuf
```

PC hôte (attend 3 invités, mesure 120 s) :

```bat
tools\net\mesure_pvp.bat host --clients=3 --seconds=120
```

Les 3 autres PC (remplacer l'adresse par celle de l'hôte, affichée par `ipconfig` sur le PC hôte) :

```bat
tools\net\mesure_pvp.bat join --ip=192.168.1.10 --seconds=120 --hero=demain_9
```

- Godot est cherché dans `C:\Program Files\Godot\Godot_v4.7.2-stable_win64_console.exe`, puis
  `…win64.exe` ; ailleurs, faire `set GODOT=chemin\vers\Godot.exe` avant.
- Port par défaut du jeu (option `--port=N`, la même partout) ; le pare-feu de l'hôte doit laisser passer l'UDP.
- Sur un vrai réseau, ne pas mettre `--lag` ni `--loss` : on mesure la liaison telle qu'elle est.
- `--hero=demain_9` : un héros de mêlée, le seul cas où le rembobinage agit (Brèche et Sévère tirent des projectiles).
- `--no-fallback` (sur l'hôte) : garde 20 instantanés par seconde, pour comparer avec le repli à 15.
- Rapports : `reports\mesure-pvp\mesure-host.json` et `.txt` sur le PC hôte (rapport complet), `mesure-join.*` sur
  les invités.
