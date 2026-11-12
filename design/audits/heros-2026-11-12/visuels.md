# Audit visuel des 4 héros — 2026-11-12

> Périmètre : effets et animations des héros (pas l'éclairage des arènes). Lecture seule, Godot non lancé.
> **État audité** : branche `claude/2026-11-12-augments-par-kit`, commit `332b3d4`, plus le travail non commité en cours
> sur les augments (`kit_bolts.gd`, `roster_kit.gd`, `player.gd`, `severe_crescents.gd` modifiés pendant l'audit, vus en diff
> vers 17 h 35 UTC). Je cite donc des **noms de fonctions**, pas des numéros de ligne.
> **Sources des notes** : lecture du code + 9 captures de `production/qa/evidence/` (Fantassin coup 1, coup 3, compétence,
> ultime ; Brèche coup 3, compétence ; Sévère coup 3, onde aérienne, sceau). Ce qui est « déduit du code » n'a pas été vu en jeu.
> **Non vérifié** : aucune capture de Demain-9 n'existe ; les 46 PNG de `tools/_shots/` (antérieurs aux nouvelles armes) n'ont
> pas été regardés ; `tools/art/bake_roster_motion.gd`, `tools/blender/rig_breche.py`, `hero_dash.gd` non lus.
> Coûts en appels de dessin : **estimés à la lecture, non mesurés**.

Notes de lisibilité : **A** = se lit d'un coup d'œil depuis la caméra de jeu ; **B** = se lit mais manque de poids ou de
distinction ; **C** = ne se lit pas ou se confond avec autre chose.

---

## 1. Matrice par héros

### 1.1 Fantassin (`hero_animator.gd`, clips Mixamo du GLB + `quaternius/ultimate`)

| Action | Animation | Effet visuel | Note |
|---|---|---|---|
| Coup 1 | `attack_1` (0,42 s, calé sur l'impact par `_play_synced`) | `SwordArc.spawn` (`slash_arc.gdshader`, bleu, aileron vertical) + `ImpactSparks` ×5 + `_pulse_sword` (aura `weapon_aura.gdshader` + émission) | **B** — arc net mais fin ; l'épée très claire domine (capture) |
| Coup 2 | `attack_2` | Même arc, sens inversé | **B** — idem |
| Finisher | `attack_3` (0,65 s, préparation 22 ticks) | Arc plus large incliné 30°, étincelles ×9, pulse 4,8 ; aucun effet au sol | **B/C** — la capture « coup 3 » est presque identique à « coup 1 » (même pose, même arc) : soit le finisher ne se distingue pas, soit la capture est mal calée |
| Impact sur l'ennemi | — | Étincelles (`FeedbackService._sparks`), flash blanc ennemi, chiffre, arrêt 45/90 ms, secousse 0,25/0,5, losanges de Rouille | **B** — complet, mais l'arrêt sur image ne fige pas la pose (voir F1) |
| Attaque en dash | `attack_1` rejoué en 0,32 s | Arc rayon 2,4 + images rémanentes et sillon (`dash_trail.gd`) + écrasement | **B** — bonne traînée ; le clip est une taille, pas un estoc |
| Plongeon | `attack_3` ralenti ×0,35 puis ×2,4 à l'atterrissage | Anneau turquoise + halo + fissures (`Fx.ring` → `Fx.impact`), pulse, secousse 0,6 | **B** — impact lisible ; rien pendant la chute, clip bricolé |
| Compétence | `throw` (0,45 s) | Croix du dos lancée (`boomerang.gd`), copies fantômes toutes les ~0,03 s, `OmniLight3D`, flash turquoise au rattrapage | **B** — sur la capture la lame est une tache blanche saturée, la croix ne se lit pas |
| Ultime | Rien pendant la charge (0,3 s), puis `quaternius/ultimate` (0,56 s) | Charge : anneau + colonne (`fx_pillar.gdshader`). Libération : 8 lames d'énergie, 2 anneaux, colonne, `Fx.nova` 8 éclairs, arrêt 60 ms | **B/C** — colonne et éclairs pâles et fins, lames = petites taches blanches au loin, héros en pose neutre (capture `heros-wide_storm`) |
| Passif (Rouille) | — | `rust_marks.gd` : `Label3D` ◆◇◇ orange ; anneaux orange à l'arrachement | **B** — lisible de près ; orange identique aux explosions ennemies (voir F6) |
| Dash | `dash` (0,22 s) | 8 images rémanentes (`hero_ghost.gdshader`), sillon, 7 étincelles, FOV +12°, écrasement | **A** |
| Dégâts subis | `hit` (0,3 s) | Flash rouge, secousse 0,7, arrêt 80 ms, recul, clignotement | **B** — le clip `hit` coupe aussi un clip d'attaque en cours (voir F9) |

### 1.2 Brèche (`roster_animator.gd`, `breche_quaternius.res`)

| Action | Animation | Effet visuel | Note |
|---|---|---|---|
| Coup 1 / Coup 2 | `Punch_Cross` / `Punch_Jab` étirés sur 21 ticks | Copie du rempart qui part et revient (`_launch_remparts`, 0,16 s aller) ; **aucune traînée, aucun arc, aucune flambée d'aura** (branche morte, voir F2) | **C** — un objet ivoire qui file 5,8 m en 0,16 s sans traînée ; déduit du code |
| Finisher | `Shield_OneShot` | Deux remparts convergent, onde de faille (`breche_fault_wave.gdshader`), secousse 0,48 | **B** — l'onde lit l'impact ; sur la capture « coup 3 » on ne voit qu'une pose de repos |
| Impact sur l'ennemi | — | Étincelles violettes, flash, chiffre violet ; **ni arrêt sur image ni secousse** sur les coups 1 et 2 | **C** — pas de poids pour un tank |
| Attaque en dash (bélier armé) | `Shield_Dash` puis `Shield_OneShot` calé à 34 % | Anneau + fissures par ennemi percuté, onde de faille en fin, secousse 0,62 | **B** |
| Plongeon | `Shield_OneShot` | Onde de faille rayon 4,3, secousse 0,6, arrêt 90 ms si touche | **B** |
| Compétence (garde puis lancer) | `Idle_Shield_Loop` puis `OverhandThrow` | Garde : remparts ramenés devant + un anneau de 0,3 s. Lancer : deux remparts en V | **C** — de dos, les remparts en garde sont cachés par le corps (capture) ; aucun signe durable de garde ni de charge accumulée ; lancer chargé identique au lancer simple |
| Ultime | Charge = `Idle_Shield_Loop` (pose de repos), puis `Shield_OneShot` | Anneau + colonne ; onde de faille rayon 8,3 avec `OmniLight3D`, colonne, nova, secousse 1,0 ; pas d'arrêt sur image | **B** — grosse onde, mais aucune préparation lisible |
| Passif (Acier résonant) | — | Aucun | **C** |
| Dash | `Shield_Dash` (0,23 s) | Anneau 1,4 + fissures, étincelles, images rémanentes violettes | **B** |
| Dégâts subis | `Hit_Chest` | Flash, secousse, arrêt 80 ms. En garde : `Hit_Chest` joue aussi, sans effet de blocage | **B** hors garde, **C** en garde |

### 1.3 Sévère (`roster_animator.gd`, 15 clips propres au GLB)

| Action | Animation | Effet visuel | Note |
|---|---|---|---|
| Coup 1 / Coup 2 | `Cast_Left` / `Cast_Right` | Croissant lancé en courbe (`severe_crescents.gd`), traînée = `Fx.beam` + 2 `Fx.flame` toutes les 0,05 s, aura de flammes | **B** — traînée présente ; croissants petits et beiges sur la capture, le « rouge flamme » ne se lit pas |
| Finisher | `Cast_Split` | Les croissants garés s'écartent, anneau + fissures sous chacun, secousse 0,42 | **B** |
| Impact sur l'ennemi | — | Étincelles orange, flash, chiffre orange ; **ni arrêt sur image ni secousse** sur les coups 1 et 2 | **B/C** |
| Attaque en dash | `Dash` | Trait + anneau rouge + flambée d'aura (`_show_sword_arc`), un anneau par ennemi touché (`on_dash_hit`) | **C** — anneau rouge au sol de même couleur que la frappe du Tank (voir F6) |
| Attaque aérienne | `Air_Cast` (26 ticks) | Zone annoncée (anneau long), croissants qui piquent, fissures + 9 éclairs + colonne + anneau, arrêt 90 ms | **A** pour la forme, **C** pour la couleur (grand anneau rouge-orange, capture) |
| Compétence (Sceau) | `Seal` (0,38 s) | Tore fin statique (alpha 0,65) + un anneau par pulsation | **C** — rien n'évoque la braise ; la capture « sceau » est masquée par l'écran de niveau (voir F12) |
| Ultime | `Charge` (1 s) puis `Crown` | Croissants en vrille devant elle, colonne ; cône additif plat qui s'étend en 0,34 s, colonne, nova | **B** — bonne préparation ; cône = simple éventail plat, pas d'arrêt sur image |
| Passif (Braise royale) | — | Aucun (donnée réduite à un nom) | **C** |
| Dash | `Dash` (0,23 s) | Anneau, étincelles, images rémanentes | **B** |
| Dégâts subis | `Hit_Chest` (clip propre) | Flash, secousse, arrêt 80 ms | **B** |

Remarque de pose : sur la capture « coup 3 », les bras sont écartés à l'horizontale (allure de pose en T). À confirmer en jeu.

### 1.4 Demain-9 (`roster_animator.gd`, `demain_9_motion.res`) — aucune capture, tout est déduit du code

| Action | Animation | Effet visuel | Note |
|---|---|---|---|
| Coup 1 | `kick_jab` (13 ticks) | Un trait vert-jaune de 0,13 s (`Fx.beam`) | **C** — trait fin à hauteur de cheville |
| Coup 2 | `kick_hook` | `SwordArc` vert-jaune, largeur 0,22 | **B/C** — arc très fin |
| Finisher | `kick_heel` (25 ticks) | Arc 62°, anneau violet de marque sur la cible, arrêt 90 ms, secousse 0,5 | **B** |
| Impact sur l'ennemi | — | Étincelles, flash, chiffre, arrêt 45/90 ms | **B** |
| Attaque en dash | `kick_skate` (0,26 s) | Trait vert-jaune, images rémanentes, anneau de marque par cible | **B** |
| Plongeon | `kick_drop` puis recalé à 0,38 s | Anneau vert-jaune + fissures, secousse 0,6 | **B** forme, **C** couleur |
| Compétence (Aller-retour) | `Slide_Start` à l'aller, `kick_skate` au retour | Pas instantané de 4,8 m (`_step`) : un trait violet de 0,22 s ; repère au sol = capsule aplatie | **C** — téléportation sans image rémanente ; retour sans arrêt sur image ni secousse |
| Ultime | Charge `Crouch_Idle_Loop` (0,25 s), `kick_skate`, puis `kick_mma` recalé ×3 | Colonne + nova ; chaque pas = trait + anneau ; chaque écho = **un anneau** | **C** — les « échos temporels » sont des anneaux, aucune silhouette ; le héros clignote pendant ses pas (voir F7) |
| Passif (Temps volé) | — | Aucun signe du soin | **C** |
| Dash | `Slide_Start` (0,23 s) | Anneau, étincelles, images rémanentes | **B** |
| Dégâts subis | `Hit_Chest` | Flash, secousse, arrêt 80 ms | **B** |

---

## 2. Problèmes de fiabilité (du plus grave au moins grave)

**F1 — Arrêt sur image : saut visuel et transformations périmées** (`FeedbackService.hitstop` / `release_all`).
Le gel passe `body`, la caméra et les corps ennemis en `top_level`, puis restaure la transformation locale **mémorisée au début**.
Conséquences déduites du code : (a) la simulation continue, donc à la fin du gel le corps saute jusqu'à sa vraie position ;
pendant une percée (26 à 34 m/s) cela fait 1,2 à 3 m en 45 à 90 ms ; (b) toute rotation ou échelle posée pendant le gel
(`_start_attack`, `_squash`) est écrasée par l'ancienne valeur ; un écrasement qui se termine pendant le gel peut laisser une
échelle résiduelle ; (c) l'`AnimationPlayer` n'est pas figé, la pose continue de bouger ; (d) croissants, remparts lancés et
lame boomerang ne sont pas gelés. À confirmer en jeu, image par image.

**F2 — Effets écrits mais jamais affichés pour Brèche.** Dans `_show_sword_arc`, la branche `"breche"` (2 éclairs + anneau +
`WeaponAura.pulse`) n'est jamais atteinte : Brèche ne passe ni par `_start_dash_attack` ni par l'appel du combo (son combo
appelle `_fire_rempart_combo`). La « flambée à chaque coup » notée dans `HANDOFF.md` n'existe donc pas pour elle. Pour Sévère,
la flambée ne se déclenche que sur l'attaque en dash, pas sur ses coups 1 à 3.

**F3 — Pas d'arrêt sur image ni de secousse sur les coups à distance.** `_breche_hit`, `_crescent_hit`, `_return_to_anchor`,
`_area` appellent `Combat.hit` sans `_hit_stop` ni secousse (sauf convergence, bélier, séparation). Trois héros sur quatre
frappent sans le poids décrit par le GDD Feedback (« chaque coup claque »).

**F4 — Maillages hors budget.** Art bible §8 : héros 15 à 25 k triangles. Mesuré dans les GLB : Demain-9 **421 850**, Brèche
**96 011**, Fantassin 59 296 (épée et lames comprises), Sévère 29 986. Le contour (`outline.gdshader` en passe suivante) et
l'ombre redessinent ces maillages, et `dash_trail.gd` en affiche jusqu'à 8 copies pendant un dash (atténué par
`lod_bias = 0.08` et les LOD d'import). Risque direct sur l'objectif 60 i/s avec 60 ennemis.

**F5 — Nœuds créés à chaque tick au lieu d'être réutilisés.** Traînée des croissants : 3 nœuds, 3 matériaux et un
`ImmediateMesh` toutes les 0,05 s par croissant en mouvement (environ 240 créations par seconde pendant l'ultime à 4 croissants).
Lame boomerang : une copie de maillage et un `ShaderMaterial` toutes les ~0,03 s par lame, plus un `OmniLight3D` par lame
(8 à 20 lumières pendant l'ultime). `Fx.ring` crée un `TorusMesh` et un matériau par appel. Tous se libèrent bien par tween ;
le problème est le coût et l'absence de regroupement, pas une fuite.

**F6 — Couleurs qui enfreignent le code couleur ou se confondent** (décision à prendre par le créateur / l'art-director, je ne
choisis aucune teinte) :
- Sévère : anneaux au sol `Color(1.0, 0.25, 0.06)` avec `Fx.ring`, soit la même primitive et presque la même couleur que la
  frappe du Tank (`tank.gd` : `Color(1.0, 0.25, 0.15)`). Zone annoncée de l'attaque aérienne orange comme l'explosion du Pétard.
- Fantassin : anneaux de Rouille `Color(1.0, 0.55, 0.15)` identiques à l'explosion du Pétard (`petard.gd`). Épée
  `Color(0.22, 0.72, 1.0)` très proche du bleu foudre `#3FA8FF` ; trois teintes pour un héros (bleu épée, turquoise énergie,
  orange rouille). L'art bible §4 dit « ultime du Fantassin : orange », le code le fait turquoise.
- Demain-9 : `Color(0.74, 0.96, 0.30)` pour les coups et le plongeon, proche du vert acide réservé aux tirs ; le reste du kit
  est violet. Deux identités pour un héros.
- Brèche `Color(0.70, 0.39, 1.0)` et Demain-9 `Color(0.72, 0.46, 1.0)` : accents quasi identiques, tous deux dans le violet Faille.
- `dash_trail.gd` > `_spawn_sparks` : étincelles rouille et turquoise du Fantassin (constantes `RUST`, `ENERGY`) émises pour
  **tous** les héros.
- Valeurs en dur alors que `feedback.json` les porte : flash de rattrapage (`flash.catch` orange, code turquoise), flash de
  coup reçu, secousses des kits (0,28 à 1,0).

**F7 — Le héros clignote pendant son ultime.** `_release_ultimate` prolonge `_hurt_ticks`, et `_physics_process` masque `body`
un tick sur deux par blocs de 3 dès que `_hurt_ticks > 0`. Demain-9 clignote pendant ses trois pas (15 ticks), le Fantassin
pendant 12 ticks, et 3 s avec la Cape du Dernier Souffle. Le clignotement de dégât sert aussi de signe d'invulnérabilité voulue.

**F8 — Mort : l'animation est écrasée.** `_die` joue `death` / `Death01` **et** aplatit `body` à `(1.5, 0.1, 1.5)` en 0,3 s :
le clip de mort n'est pas visible.

**F9 — Clips qui se coupent.** Fantassin : `_on_health` joue `hit` à toute baisse de PV, y compris les dégâts « soft » (brûlure)
qui n'interrompent pas l'attaque : le clip d'attaque est coupé alors que le coup continue (pas de priorités dans
`hero_animator.gd`, contrairement à `roster_animator.gd`). Brèche en garde : `Hit_Chest` joue sur un coup bloqué. Brèche court
avec `Walk_Loop` accéléré à ×1,65 (plafond atteint : 5,9 m/s pour une foulée de 3,5), léger glissement des pieds.

**F10 — Double rempart à forte vitesse d'attaque.** `_launch_remparts` duplique le rempart d'origine sans vérifier qu'une copie
du même côté est encore en vol (vol 0,44 s). Au rythme de base les coups ne se chevauchent pas ; avec environ +30 % de vitesse
d'attaque, ou un lancer de compétence juste après un coup, deux copies du même rempart sont visibles. Déduit du calcul des phases.

**F11 — Effets liés à la cadence d'image.** Traînée du boomerang dans `_process` avec un minuteur remis à 0,025 s : espacement
de 28 à 33 ms selon la cadence, une copie par image sous 40 i/s. Tout ce qui bouge en `_physics_process` (héros, croissants,
remparts, lame, caméra, FOV) est rafraîchi à 60 Hz sans interpolation physique (réglage absent de `project.godot`) : saccade
sur un écran à plus de 60 Hz. La secousse tire un bruit blanc par tick au lieu du bruit lisse prévu par le GDD (F2).

**F12 — Preuves visuelles insuffisantes.** `severe-arene-dash-2026-11-12.png` et `severe-arene-sceau-2026-11-12.png` sont le
même fichier (même empreinte) et montrent l'écran « NIVEAU 2 ! ». Aucune capture de Demain-9, ni du dash, du plongeon ou de
l'ultime de Brèche.

Points vérifiés sans défaut : tous les clips appelés par `roster_animator.gd` existent dans les bibliothèques (y compris
`Hit_Chest` et `Death01` de Sévère) ; les émissions des armes ne sont pas écrasées par `Toon.flash` ; les repères persistants
(`_anchor_fx`, `_zone_fx`, `_cone`, copies de remparts) sont bien libérés à l'expiration, à la mort et dans `reset()` ;
l'épée et les lames du Fantassin sont attachées aux os (`RightHand`, `Spine2`). Le chemin en dur de `_set_back_blades_visible`
n'a pas pu être vérifié sans le moteur.

---

## 3. Manques

**Sans anticipation lisible**
- Fantassin : finisher (22 ticks de préparation sans montée d'aura), charge d'ultime (aucun clip pendant 0,3 s), plongeon.
- Brèche : charge d'ultime jouée avec la pose de repos ; garde sans signe durable ; charge accumulée invisible.
- Sévère : Sceau (tore fin posé d'un coup). L'ultime et l'attaque aérienne ont une vraie préparation.
- Demain-9 : aller de la compétence (instantané), charge d'ultime (0,25 s accroupi).

**Sans impact (ni flash dédié, ni arrêt sur image, ni secousse)**
- Brèche coups 1 et 2, lancer de compétence. Sévère coups 1 et 2, pulsations et détonation du Sceau, ultime (pas d'arrêt).
- Demain-9 : retour sur l'ancre, pas et échos de l'ultime. Brèche et Sévère : ultime sans arrêt sur image (le Fantassin en a un).
- Aucun héros : déformation de l'ennemi à l'impact, marque durable au sol.

**Sans traînée**
- Remparts de Brèche (aller et retour). Pieds de Demain-9 (trait de 0,13 s). Pas éclair et retour de Demain-9.
- Chute du plongeon (Fantassin, Brèche, Demain-9).

**Identité de couleur qui ne se lit pas**
- Brèche : personnage et remparts ivoire, le violet n'apparaît que par liserés (captures).
- Sévère : robe cramoisie, croissants petits et beiges ; ses effets au sol parlent la langue des dangers ennemis.
- Demain-9 : partagé entre vert-jaune et violet, et violet identique à celui de Brèche.
- Fantassin : bleu, turquoise et orange à la fois.
- Passifs de Brèche, Sévère et Demain-9 : aucun signe visuel.

---

## 4. Plan d'amélioration priorisé

Budget de référence : 2 000 appels de dessin, 60 i/s avec 60 ennemis sur RTX 4060. Unités de coût actuelles (estimées) :
`Fx.ring` bref = 3 appels (tore, halo, fissures) ; `Fx.beam` = 4 (4 surfaces) ; `Fx.nova` à 8 éclairs = 32 ;
traînée d'un croissant ≈ 22 appels simultanés ; ultime de Sévère à 4 croissants ≈ 90 ; ultime du Fantassin ≈ 55 à 60 ;
dash du Fantassin avec attaque ≈ 100. Aucun de ces pics ne menace seul les 2 000 appels ; le coût est surtout en création de
nœuds (F5) et en triangles (F4).

### A. Faisable par code et shader seuls

| # | Action visée | Ce qu'on ajoute ou corrige | Fichiers | Taille | Appels de dessin |
|---|---|---|---|---|---|
| 1 | Tous les impacts | Refaire l'arrêt sur image : figer la pose (`AnimationPlayer` en pause) au lieu de détacher le corps, ne plus restaurer de transformation périmée, inclure croissants, remparts et lame | `src/core/feedback_service.gd`, `player.gd` | M | 0 |
| 2 | Coups à distance de Brèche, Sévère, retour de Demain-9 | Arrêt sur image + secousse lus dans `feedback.json`, éclat d'impact au point de contact, flambée d'aura à chaque lancer (rebrancher la branche morte F2) | `roster_kit.gd`, `player.gd`, `feedback.json` | S | +1 à 3 par touche, 0,2 s |
| 3 | Effets au sol des héros | Forme propre aux héros (disque plein ou motif, pas le tore des télégraphes) et couleurs lues dans les données ; corriger les étincelles de dash, le vert-jaune de Demain-9. Teintes à fixer par le créateur / l'art-director | `fx.gd`, `dash_trail.gd`, `player.gd`, `roster_kit.gd`, `severe_crescents.gd`, `feedback.json` | M | 0 net |
| 4 | Traînées d'armes (croissants, lame boomerang, remparts, pieds de Demain-9) | Un émetteur `GPUParticles3D` ou un ruban par arme, créé une fois et réutilisé, à la place des nœuds par tick ; retirer la lumière par lame d'ultime | nouveau `src/vfx/weapon_trail.gd`, `severe_crescents.gd`, `boomerang.gd`, `roster_kit.gd` | M | Croissant ≈ 22 → 1 à 2 ; ultime Sévère ≈ 90 → 8 ; ultime Fantassin ≈ 56 → 16 |
| 5 | Compétence et ultime de Demain-9 | Silhouettes d'écho : réutiliser la réserve d'images rémanentes (`hero_ghost.gdshader`) à l'ancre, à chaque pas et à chaque écho | `dash_trail.gd`, `roster_kit.gd` | M | +1 par silhouette, 8 au plus (dépend de l'entrée 11 pour les triangles) |
| 6 | Finishers et charges d'ultime | Montée progressive de l'aura pendant la préparation, particules convergentes ; arrêt sur image à la libération pour Brèche et Sévère | `weapon_aura.gd`, `player.gd`, `roster_kit.gd` | S | +1 à 2 pendant la charge |
| 7 | Garde de Brèche | Voile de bouclier visible de dos tant que la garde dure, intensité selon la charge accumulée, éclat au blocage, lancer chargé distinct | `roster_kit.gd`, `roster_animator.gd`, nouveau shader de bouclier | M | +1 à 2 pendant la garde |
| 8 | Sceau de braise | Disque à motif animé (shader), pulsation, décalque de brûlure après la détonation (nœud `Decal`, Forward+) | `roster_kit.gd`, nouveau shader | M | +2, décalque limité à 4 à l'écran |
| 9 | Ultime, mort, coups reçus | Supprimer le clignotement pendant l'invulnérabilité voulue (lueur de bord à la place), retirer l'aplatissement à la mort, priorités de clips pour le Fantassin | `player.gd`, `hero_animator.gd` | S | 0 |
| 10 | Impact sur l'ennemi | Déformation brève du corps touché dans le sens du coup, anneau d'onde au sol sur finisher. Fichier ennemi : à faire avec le responsable gameplay | `enemy_base.gd`, `fx.gd` | S | +1 sur finisher |

### B. Exige un nouvel asset ou une nouvelle animation (accord préalable : `assets/models/` et `assets/animations/` sont réservés)

| # | Action visée | Ce qu'on ajoute | Fichiers | Taille | Appels de dessin |
|---|---|---|---|---|---|
| 11 | Demain-9 et Brèche | Décimation aux normes (≤ 25 k triangles) et recuisson des textures, comme pour Sévère | `tools/blender/`, `assets/models/characters/` | L | Inchangé ; triangles ÷ 17 (Demain-9) et ÷ 4 (Brèche) |
| 12 | Clips manquants | Voir section 5 | `assets/animations/`, outils de cuisson | L | 0 |

Compromis à connaître : l'entrée 4 réduit les appels et les créations de nœuds mais les particules GPU ajoutent du
recouvrement en transparence ; garder des textures petites et peu de particules par émetteur. L'entrée 8 ajoute des décalques
qui ne fonctionnent qu'en Forward+.

**API Godot** : `docs/engine-reference/godot/modules/rendering.md` ne décrit ni `GPUParticles3D`, ni `Decal`, ni les rubans de
particules. Ces classes existent depuis la 4.0 d'après mes connaissances, mais leur comportement en 4.7 est **non vérifié** :
à contrôler dans l'éditeur 4.7.2 avant d'écrire le code. Deux points de la référence comptent ici : depuis la 4.6 le halo
(glow) est calculé avant le tonemapping, donc l'intensité des effets additifs devra être réglée à l'œil ; depuis la 4.4
`restart()` des particules accepte `keep_seed`. Les nouveaux shaders devront être préchauffés comme le fait déjà `dash_trail.gd`.

---

## 5. Animations : les 3 clips manquants les plus utiles par héros

**Fantassin** (rig Mixamo, 10 clips dans le GLB + `ultimate`)
1. Estoc de percée pour l'attaque en dash (aujourd'hui `attack_1` accéléré).
2. Plongeon en trois temps : chute lame vers le bas, frappe au sol, récupération (aujourd'hui `attack_3` ralenti puis accéléré).
3. Charge d'ultime (0,3 s) et rattrapage de la lame (aucun clip aujourd'hui).
Piste : nouveaux clips Mixamo sur le même rig, par la chaîne déjà utilisée pour `attack_1` à `attack_3`
(`tools/blender/build_fantassin.py`). Autre piste déjà dans le dépôt : `roster_quaternius.res` contient `Sword_Dash`,
`Sword_Heavy_Combo`, `Sword_Attack`, `Sword_Regular_A/B/C`, `Roll`, `Spell_Simple_Enter`, inutilisés ; leur adaptation au rig du
Fantassin est **non vérifiée** (seul `ultimate` l'a été, outil non identifié).

**Brèche** (`breche_quaternius.res`, 12 clips)
1. Frappe au sol à deux remparts pour l'ultime et le plongeon (`Shield_OneShot` sert aujourd'hui à 4 actions : finisher,
   plongeon, ultime, fin de bélier).
2. Entrée en garde et encaissement d'un coup bloqué (aujourd'hui pose de repos, puis `Hit_Chest`).
3. Course lourde (`Jog_Fwd_Loop` existe dans `roster_quaternius.res` mais pas dans sa bibliothèque).
Piste : recuire sa bibliothèque depuis la bibliothèque Quaternius déjà présente, avec les outils existants
(`tools/art/bake_roster_motion.gd`, `tools/blender/rig_breche.py`, non lus).

**Sévère** (15 clips écrits par poses dans `tools/blender/build_severe.py`)
1. Attaque en dash propre (aujourd'hui le clip `Dash`).
2. Rappel des croissants / détonation du Sceau (geste de fermeture, aucun aujourd'hui).
3. Poses de lancer retravaillées, bras moins à l'horizontale (allure de pose en T sur la capture).
Piste : ajouter des entrées à la table de poses du script et reconstruire le GLB ; c'est la voie la moins coûteuse des quatre.

**Demain-9** (`demain_9_motion.res` : coups de pied Mixamo adaptés par `tools/art/bake_demain_9_motion.gd` + clips Quaternius)
1. Aller et retour distincts pour la compétence (aujourd'hui `Slide_Start` et `kick_skate`).
2. Trois frappes d'écho différentes et une vraie charge pour l'ultime (aujourd'hui `kick_mma` recalé trois fois,
   `Crouch_Idle_Loop`).
3. Réception au sol après plongeon ou saut (roulade ou appui), aucun clip d'atterrissage.
Piste : ajouter des clips Mixamo à la table `MIXAMO` de l'outil de cuisson et recuire la bibliothèque. À faire après la
décimation du modèle (entrée 11).

---

## Divergences à trancher avant de coder

- Art bible §5 : couleurs d'accent par rôle (Rempart bleu acier, Assassin violet…) contre le code (Brèche violet). `HANDOFF.md`
  signale que l'art bible doit être réécrite pour la direction « Cour des Astres Morts ».
- Énergie du Fantassin : turquoise (art bible §5), bleu (épée, décision récente), orange (ultime, art bible §4).
- GDD Feedback, règle 10 : toutes les durées, intensités et couleurs dans `feedback.json` ; les kits en portent encore en dur.
