# Équilibrage par rôle (option A) — 2026-12-02

Suite de `equilibrage-20-vagues-2026-12-02.md` (PR #174). Juan David a choisi l'option A avec une consigne :
« il est normal que tous les persos ne font pas les mêmes dégâts. Sur une partie coop on va forcément avoir ceux qui
font des plus gros dégâts aux boss et ceux qui sont là pour éliminer vite les vagues. D'autres la défense etc. Il y a un
vrai juste milieu à avoir. » Il a ensuite validé un profil par rôle, un réglage des kits, et le passage de la règle F1
en indicatif.

## Décisions de Juan David

| Rôle (héros) | Dégâts sur boss / Fantassin | Dégâts en vague / Fantassin |
|---|---|---|
| Combattant (Fantassin, référence) | 1 | 1 |
| Rempart (Brèche) | 0,65 – 0,8 | 0,9 – 1,0 (avec sa survie et son contrôle) |
| Assassin (Demain-9) | 1,2 – 1,35 | 0,8 – 0,9 |
| Arcaniste (Sévère) | 0,8 – 0,9 | 1,2 – 1,35 |

**Plancher solo** : aucun héros ne met plus de 1,5 fois la durée maximale visée pour tuer un boss (≤ 135 s aux deux
premiers créneaux, ≤ 270 s au final). **F1** (score de puissance à ±5 %) devient indicatif. Données :
`assets/data/heroes/roles.json > damage_profile`.

## 1. Banc d'essai au mannequin (`tools/balance/banc_mannequins.gd`)

Le banc mesure les dégâts réels des kits dans le jeu, au niveau 1, sans objet ni ultime :
- **cible** : un mannequin au gabarit de collision du Contremaître ;
- **groupe** : 8 mannequins serrés ;
- **vague** : 8 mannequins étalés sur deux rangs.

Le bot frappe au rythme de `partie_mesuree.gd`, à sa portée, sans reculer. Le banc donne aussi la part des dégâts par
source.

Avant réglage, dégâts relatifs au Fantassin :

| Héros | Boss | Vague | Modèle / jeu sur boss |
|---|---|---|---|
| Fantassin | 1 (89) | 1 (438) | le modèle le **sous-estime** : 64 estimé, 89 mesuré. Sa Lame boomerang fait 47 % de ses dégâts sur boss, les recharges écourtées par Emprise ne sont pas comptées |
| Brèche | 0,66 | 0,68 | 0,93 |
| Sévère | 0,64 | 0,44 | 0,74 |
| Demain-9 | 0,66 | 0,38 | 0,77 |

**Réponse à la question de l'option A** (« le modèle se trompe » ou « le bot joue mal ») : c'est **surtout le modèle et
les kits**.
- Le modèle voyait les quatre héros à ±12 % l'un de l'autre. En jeu, le Fantassin domine grâce à sa Lame.
- Demain-9, l'Assassine, faisait **0,66** du Fantassin sur boss, à l'inverse de son rôle. Au banc, elle reste pourtant
  au contact tout le temps.
- Le bot avait aussi un défaut, désormais corrigé : avec 5,8 m de portée, Brèche était jouée comme une héroïne à
  distance qui recule.

## 2. Réglage appliqué (validé par Juan David)

| Héros | Avant → après |
|---|---|
| Brèche | combo 15/18/34 → 16/19/40 ; Remparts impériaux 26 → 42 ; onde de rupture 2,8 → 3,9 m |
| Demain-9 | combo 10/12/26 → 22/25/62 ; portée 2,15 → 2,4 m ; Aller-retour 23 → 34, marque 12 → 22, recharge 3,6 → 3,0 s |
| Sévère | croissants 12/15/34 → 11/14/32 ; séparation 2,6 → 3,4 m ; Sceau : 3 → 4 pulsations de 12 → 32, détonation 26 → 70, rayon 2,5 → 3,2 m, recharge 5,5 → 3,6 s ; flammèches (augment) 7 → 18 |

Après réglage, mesures du banc :

| Héros | Boss | Vague | Profil |
|---|---|---|---|
| Brèche | 0,77 | 0,92 | ✅ |
| Demain-9 | 1,29 | 0,82 | ✅ |
| Sévère | 0,84 | 0,80 | boss ✅ ; vague sous 1,2 **au banc** (écart connu, voir ci-dessous) |

**Sévère, deuxième passe le même jour.** La passe montrée à Juan David (Sceau 42, rayon 3,8 m, détonation 90,
recharge 3,2 s) donnait 0,90 / 0,95 au banc. En parties mesurées, elle finissait pourtant ses vagues **deux fois plus
vite** que les autres (22 à 40 s) et ses parties en 18 à 22 min : le banc la sous-estime, parce que de vrais ennemis
convergent dans son Sceau. Elle a été ramenée aux valeurs du tableau. En parties mesurées, ses vagues finissent
maintenant en 23 à 49 s, contre 46 à 65 s pour le Fantassin, soit environ 1,3 fois plus vite. C'est l'esprit du profil.

## 3. Parties mesurées après réglage (bot « moyen », Cour, solo, sans forge)

| Héros | Graine | Fin | Arrivée des boss | Durée des combats de boss |
|---|---|---|---|---|
| Brèche | 1 / 2 | 26:48 / 27:09 | 5:43, 13:36, 22:37 / 6:14, 15:04, 24:21 | 53, 251, 252 s / 58, 315, 168 s |
| Demain-9 | 1 / 2 | 27:55 / 35:30 | 6:30, 16:19, 24:28 / 8:44, 18:08, 27:29 | 73, 162, 206 s / 67, 562, 481 s (102 morts) |
| Fantassin (kit inchangé) | 1 / 2 | 31:50 / 24:45 | 8:29, 19:03, 28:39 / 7:22, 16:55, 22:29 | 61, 173, 191 s / 59, 95, 136 s |
| Sévère (2e passe) | 1 / 2 | 21:31 / 17:09 | 5:46, 14:22, 19:57 / 4:31, 10:29, 14:51 | 115, 127, 94 s / 30, 70, 138 s |

Le bot meurt énormément (33 à 102 morts). Il ne lit aucun télégraphe et n'utilise pas la forge. Ces durées sont donc
des plafonds, pas ce que vivra un joueur.

## 4. Modèle des tests recalé sur la mesure

- `tests/balance/balance_model.gd > rotation_dps` multiplie maintenant la part « combo » et la part « compétence »
  estimées par leur rapport mesure / estimation au niveau 1 (`heroes/<id>.json > balance > measured`). La croissance
  avec les niveaux et les objets reste celle du modèle.
- Le test des boss se règle sur les **vraies heures d'arrivée en solo** (8, 19 et 25,5 min, contre 10,5, 20,5 et 26
  avant) et sur les **fenêtres par rôle**, entre `min / boss_max(rôle)` et `max × 1,5`.
- La parité à 20 min devient « chaque héros dans la bande boss de son rôle, ± 0,1 ».

## 5. Écarts restants (listes exactes dans les tests)

| Écart | Où | Pourquoi on n'y touche pas aujourd'hui |
|---|---|---|
| Sévère sous 1,2 en vague **au banc** | `heroes_balance_test.gd` | En partie réelle, elle est dans l'esprit du profil (≈ ×1,3). |
| Boss 2 et final « trop courts » pour le Fantassin et Sévère **selon le modèle** (52 et 105 s) | `boss_ttk_test.gd` | Le modèle « moyen réel » compte la forge, les Failles et les Uniques, et il voit ces combats courts. Le bot, sans forge, les voit longs (Fantassin 95 à 173 s, 136 à 191 s). Les PV des boss ne bougent pas avant la partie à la main (option A, étape 2). |
| Demain-9 sous sa bande à 20 min **selon le modèle** (×0,73) | `power_curve_test.gd` | Ses objets la font moins monter que ceux du Fantassin. C'est à traiter par les objets (critique, coups de pied), pas par le kit de base. |

## À faire ensuite

1. **Partie à la main (Juan David)** avec Demain-9 puis Sévère, graine 1. À noter : durée du 1er boss, sensation des
   nouveaux coups de pied de Demain-9 et taille du Sceau de Sévère. Elle tranche entre le modèle (boss courts) et le
   bot (boss longs) pour les PV des boss.
2. **Rythme de partie** : un héros qui vide vite les vagues raccourcit la partie (Sévère : 17 à 21 min). En coop, ce
   sera la règle. Il faudra peut-être caler la cadence des vagues sur le temps plutôt que sur leur fin. C'est une
   question de design.
3. **Objets de Demain-9** (montée à 20 min) et **banc au niveau 10 avec un build type**, pour mesurer la croissance
   au lieu de l'estimer.
4. **Visuel** : l'onde de rupture de Brèche (3,9 m) et le Sceau de Sévère (3,2 m) s'agrandissent avec les données, mais
   je ne les ai pas regardés à l'écran.

Reproduire :

```
godot --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/balance/banc_mannequins.gd -- /tmp/banc.json
JOBS=2 tools/balance/lancer_parties.sh "$(command -v godot)" /tmp/parties fantassin:1:moyen breche:1:moyen severe:1:moyen demain_9:1:moyen
python3 tools/balance/rapport_parties.py /tmp/parties
```
