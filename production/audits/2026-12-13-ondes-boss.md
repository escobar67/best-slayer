Audit extérieur des ondes de choc et impacts au sol des 4 boss (2026-12-13), agent sans contexte projet, lecture seule.
Demandé par Juan David dans le fil « Revoir les ondes de choc des boss, niveau AAA ». Corrections : voir la PR du fil.

# Audit des impacts au sol et ondes de choc des 4 boss (lecture seule, aucun fichier modifié)

## 1. Note : 4/10
La base technique est saine : la vague de pierre se soulève par déplacement de sommets, les gerbes de particules sont mises en réservoir, et l'arrivée en saut géant de la Mère-Crachat est réussie. Mais en combat, les impacts sont encore des taches de couleur plates qui débordent largement de la zone qui frappe. Ils ont tous le même son, une seule secousse uniforme et aucun arrêt sur image. En plus, l'onde à sauter est probablement invisible pour les joueurs invités en coop.

## 2. Constats

« Vu » = lu dans le code ou visible sur une capture. « Supposé » = déduit, à vérifier en jeu.

### P0 : cassent la lecture ou l'impression AAA

**P0-1. La lueur d'impact déborde de 2,3 à 2,6 fois la zone qui frappe.**
- Boss : Contremaître (pilon, chute, grappin), Recycleur (griffes, cubes), Astrarique (cadran).
- Preuve (vu) : `src/core/fx.gd:54-74` (`ring`) et `:231-233` (`impact`).
  - La flaque grandit de 0,9 à 2,3 × le rayon, le halo de 1,2 à 2,6 × le rayon.
  - Pour un pilon de 4 m de rayon, la lumière couvre environ 10 m.
- Capture : `boss-imposant-2026-12-11/fonderie-6-chute-impact-apres.jpg`. Un disque saumon plein déborde de la zone de 4,5 m. Le sol éclairci par l'additif rend un rose, pas un rouge.
- Problème : la règle « le visuel colle exactement à la zone » est violée, et l'effet se lit comme le cercle plat coloré interdit.
- Correction :
  - RETIRER `Fx.ring` des impacts de boss (`contremaitre.gd:426`, `grand_recycleur.gd:246`, `:288`, `astrarique.gd:333`).
  - Le remplacer par un `boss_impact(center, radius, signature)` dédié :
    - éclat central ≤ 0,35 × R, 0,12 s ;
    - poussière qui roule au sol de R à R + 0,5 m maximum ;
    - éclats de matière ;
    - OmniLight3D portée 1,2 × R, énergie 3 → 0 en 0,25 s, teinte désaturée ;
    - FxShock à 1,0 × R.
  - Aucun quad additif coloré au sol.

**P0-2. Le Cadran de l'Astrarique inonde tout le sol de violet alors que seul un secteur sur deux frappe.**
- Preuve (vu) : `astrarique.gd:333`, qui appelle `Fx.ring(_center, 14 m)`.
  - Lueur jusqu'à environ 32 m, halo jusqu'à environ 36 m.
  - Omni de portée 22 m, FxShock de 15 m.
- Capture : `zones-boss-2026-12-08/astrarique-dial-coup-apres.jpg`. L'écran est violet de bord à bord, impossible de dire quels quartiers ont détoné.
- Correction :
  - Détonation par secteur, sur les secteurs actifs uniquement : la marque du secteur passe en surbrillance blanc-violet 0,08 s, puis s'éteint en 0,3 s.
  - Un bourrelet de cristal (éclats violets) le long des deux rayons et de l'arc du secteur.
  - Une colonne de lumière courte (2 m, 0,2 s) au barycentre de chaque secteur.
  - Aucun effet sur les secteurs inactifs, qui deviennent le « couloir sûr » lisible.

**P0-3. La Presse du Recycleur, son coup le plus lourd, n'a aucun visuel d'impact.**
- Dégâts : 45 × 1,6.
- Preuve (vu) : `grand_recycleur.gd:105-119` ne joue qu'un son et une secousse. Capture `zones-boss-2026-12-08/grand_recycleur-press-coup-apres.jpg` : le sol est vierge au moment du coup.
- Correction : impact rectangulaire exactement 5 × 9 m.
  - Deux lignes de poussière qui jaillissent des bords longs.
  - Étincelles de métal sur le bord avant.
  - Écrasement du sol simulé par une bande sombre de 0,2 s.
  - Secousse 0,8 avec coup de caméra de 0,25 m vers le héros.
  - Arrêt sur image de 90 ms pour les héros touchés.

**P0-4. L'onde à sauter est probablement invisible pour les invités en coop (supposé fort).**
- Preuve (vu) :
  - `ShockwaveFx.make` ne pose ni le groupe `fx` ni la méta `fx_ring`.
  - `host_replicator.gd:184-190` ne rejoue que `fx_ring`.
  - `_update_shockwaves` ne tourne que chez l'autorité (`boss_base.gd:435`).
- Problème : l'invité prend des dégâts d'une vague qu'il ne voit pas. C'est un problème d'équité grave.
- Correction : un événement réseau `E_FX "shockwave"` avec les paramètres `(centre, r0, r1, dur, width, jump_h, delay, signature)`, et l'avance locale de la vague chez l'invité. Ce n'est que du visuel : l'autorité serveur ne change pas.

**P0-5. La secousse de boss ne passe pas aux invités et n'atténue pas avec la distance.**
- Preuve (vu) : `boss_base.gd:337-340` appelle `add_shake` sur tout le groupe `player`, depuis la boucle autoritaire.
  - Chez l'hôte, le héros d'un invité n'a pas de caméra locale (supposé) : l'invité ne ressent rien.
  - Un héros à 35 m reçoit la même secousse qu'au contact. Les ennemis normaux, eux, ont déjà `shake_near` (atténuation `(1 − d/R)²`).
- Correction : remplacer les valeurs en dur (0,3 / 0,5 / 0,7 / 0,9) par `feedback.json > boss_impacts > <boss>.<attaque> {trauma, radius_m, kick_m, hitstop_ms}`, appliquées localement chez chaque client via `Feedback.shake` + `add_kick_m`, comme le fait déjà `boss_leap_arrival.gd:286-295`.

**P0-6. Un seul son pour tous les impacts des 4 boss.**
- Preuve (vu) : `audio.json > boss_slam` = un seul fichier (`boss_slam_1.wav`), sans `pitch_var`. Il sert aussi à :
  - `wall_slam`, `boss_corpse_fall` ;
  - la plongée du héros, la porte, l'arrivée ;
  - le départ de charge du bélier (`contremaitre.gd:537`) ;
  - le grappin planté ;
  - le Pendule et l'Alignement de l'Astrarique.
- Problème : `boss_impacts` ne sert qu'aux coups que le boss reçoit, jamais à ses propres attaques.
- Correction : 3 couches par impact et par boss.
  - Attaque transitoire (0–40 ms) : tôle et enclume (Contremaître), cisaille et presse hydraulique (Recycleur), cristal et cloche (Astrarique), chair et éclaboussure (Mère-Crachat).
  - Corps grave : 40–120 Hz, 300–600 ms.
  - Queue : réverbération ou débris qui retombent, 0,8–1,5 s.
  - 3 à 4 variantes par couche, `pitch_var` 0,06.
  - Une couche « onde qui roule » en boucle, panoramique sur le front, qui s'atténue avec `k`.
  - RETIRER `boss_slam` du départ de charge (y mettre un jet de vapeur et des pas qui s'emballent) et du grappin planté (y mettre un clang métallique sec).

**P0-7. La fin de vague devient invisible mais frappe toujours.**
- Preuve (vu) : `shockwave_fx.gd:109`. `fade` tombe à 0 sur les 25 derniers % du trajet, la crête s'aplatit, et `discard < 0,03` rogne la bande. Pourtant `ring_hits` frappe à pleine bande jusqu'à `dur` (`boss_base.gd:372`).
- Exemple : à k = 0,95, crête à 20 % pour un coup à 100 %.
- Correction : garder `fade = 1` tant que la vague frappe. Ajouter un fondu de 0,15 s APRÈS `dur` (vague qui retombe en poussière, sans dégâts), soit `dur + 0,15` côté visuel seulement.

**P0-8. Le profil visible de la crête ne colle pas à la bande qui frappe.**
- Preuve (vu) : `profile()` donne un visible de x ∈ [-1,46 ; +0,91] × demi-largeur, alors que la frappe couvre [-1 ; +1].
  - Le front visible arrive 9 % trop tard.
  - Le dos dépasse de 46 %.
- Correction : un profil asymétrique, mais une découpe exactement sur [-1 ; +1] (smoothstep sur 5 cm au bord).
  - Un liseré de poussière claire au front (x = +1) pour marquer la limite exacte qu'on saute.
  - Le dos peut traîner en poussière non solide (alpha), pas en pierre opaque.

### P1

**P1-9. La même vague de pierre et braise pour les 4 boss.**
- Preuve (vu) : `shockwave_fx.gd`, dont la seule variable est `ember`. Les « 3 ondes de feu » du Meltdown sont la même pierre avec des points orange (`grand_recycleur.gd:147`).
- Correction : un paramètre `signature` (voir section 3) qui change la matière, le profil, l'émissif et les débris.

**P1-10. La braise forme des taches de léopard, pas des fissures.**
- Preuve : vu sur `boss-retours-2026-12-10/grand_recycleur-onde-1.jpg` et `fonderie-6`. `smoothstep(0.55, 0.9, value noise)` produit des blobs.
- Correction : un bruit cellulaire (Voronoi F2 − F1 < 0,04) étiré dans la tangente du front.
  - Émission ×4 sur 0,15 s au passage, puis refroidissement vers rouge sombre en 0,4 s.
  - Pas de motif « racines » : des segments courts tangentiels seulement.

**P1-11. Les débris du front sont affamés.**
- Preuve (vu) : `shockwave_fx.gd:116-128` demande jusqu'à 12 DEBRIS + 6 SMOKE toutes les 0,06 s, alors que le réservoir est de `POOL_MAX` = 10 par type et que la vie est de 0,45 à 0,7 s.
  - Après la première salve, presque tout est omis : le front « hoquette ».
  - Les gerbes des coups du héros sont volées pendant ce temps.
- Correction :
  - Un seul GPUParticles3D dédié par vague, en émission continue, `EMISSION_SHAPE_RING` (rayon mis à jour, `amount` 64, `explosiveness` 0).
  - OU un `POOL_MAX` distinct pour les boss (24).
  - Viser 40 éclats par mètre de front et par seconde au maximum.

**P1-12. Coût de rendu de la vague.**
- Preuve (vu) : un plan de jusqu'à 161² sommets (≈ 52 k triangles), opaque avec `discard` sur 36 × 36 m (pas d'early-z). Le Meltdown en crée 3 dès le départ, même pendant le délai.
- Correction :
  - Un maillage en anneau (ruban de 128 segments × 12 sections) mis à l'échelle, ≈ 3 k triangles.
  - Créer le nœud au moment où son délai expire.

**P1-13. Aucun arrêt sur image ni coup de caméra directionnel sur les impacts de boss.**
- Preuve (vu) : aucun appel dans `src/gameplay/bosses/`. Le seul arrêt est le « hurt » du héros touché (80 ms).
- Correction :
  - Héros touché par un coup lourd : 110–140 ms.
  - Gros impacts : arrêt de 40 ms du modèle du boss au contact (pilon final, chute, presse, crash du bélier).
  - `add_kick_m` de 0,15 à 0,35 m depuis le point d'impact.

**P1-14. La secousse s'additionne et sature.**
- Preuve (vu) : `hero_camera.gd:350`, `min(shake + amount, 1)`. La chute donne 0,5 (`_impact`) + 0,9 = 1,0 plafonné, et le pilon 0,5 × 3 à 4. Tout finit au maximum : plus de hiérarchie.
- Correction :
  - Prendre `max(shake, amount)` pour les boss.
  - Barème : pas 0,1 ; impact moyen 0,35 ; impact lourd 0,55 ; finale 0,8.
  - Retirer le doublon de `_tick_leap`.

**P1-15. La chute du Contremaître en combat n'a pas la grammaire de son arrivée.**
- Preuve (vu) : `_tick_leap` utilise `sin(k·π)` (montée et descente symétriques), sans sifflement, sans souffle avant contact, sans écrasement, sans réplique.
- Correction :
  - Apex tenu 0,25 s, puis chute en ease-in (les 0,18 dernières secondes à environ 35 m/s).
  - Son de sifflement 0,6 s avant l'impact.
  - Rafale de poussière 0,15 s avant le contact.
  - Ombre portée qui se resserre sur la zone (diamètre 1,0 → 0,6 × R, sombre, non colorée).
  - Contact : écrasement de 0,2 s, fissures dans la zone de 4,5 m uniquement, puis l'onde.
  - Réutiliser le code de `boss_leap_arrival.gd`.

**P1-16. Le bond de phase 2 de la Mère-Crachat (2,5 m) atterrit en silence.**
- Preuve (vu) : `mere_crachat.gd:184-191`. Rien à l'atterrissage, alors qu'un crapaud géant qui atterrit est sa signature.
- Correction, sans dégâts (zone inchangée) :
  - Éclaboussure de bile.
  - Anneau de poussière humide de 0,15 s.
  - Secousse 0,3 atténuée.
  - Son « chair lourde » + « splash ».

**P1-17. L'impact du Mortier n'existe pas comme instant.**
- Vu : `boss-sol-2026-12-12/mere_crachat-apres-2-mortar.jpg`. Des flaques vertes à motifs de petits cercles, avec une annonce et une flaque active trop proches (même vert).
- Problème : le son est `boss_projectile_impact` identique ×5 à 8 et simultané ; la flaque est typée « faille » mais verte.
- Correction :
  - Splash vertical (gouttes, 0,25 s) et anneau d'éclaboussures limité au rayon de 2,2 m.
  - Flaque qui naît opaque puis se calme.
  - Décaler les impacts de 30 à 60 ms (visuel et son seulement).
  - RETIRER les petits cercles du motif (cercles plats colorés interdits) au profit de bulles en relief.
  - Le type de dégâts `faille` dans un visuel vert acide est à arbitrer (ne pas changer les dégâts sans accord).

**P1-18. Le crash du bélier n'a pas de « mur ».**
- Vu : `boss-imposant-2026-12-11/fonderie-3-belier-crash-apres.jpg`. Rien au contact du mur, le couloir rouge est encore là.
- Problème (code) : `_ram_crash` = son, secousse et onde seulement.
- Correction :
  - Au point de contact mur (raycast déjà disponible) : éclats de pierre du mur, nuage de poussière qui retombe 1,2 s, étincelles de métal sur le pare-chocs.
  - Son de mur en couches (pierre fendue + tôle froissée).
  - Couloir effacé 0,1 s avant le contact.

**P1-19. Les trois vagues du Meltdown partent en silence.**
- Preuve (vu) : `grand_recycleur.gd:142-149`. Un seul son et une seule secousse à t = 0 ; les vagues à 0,6 et 1,5 s n'ont ni son, ni secousse, ni flash.
- Correction : à chaque départ de vague, un souffle de soupape et un « whump » grave, un flash de lumière orange (énergie 4, 0,2 s) depuis le cœur, et une secousse de 0,3. Le cœur pulse 0,25 s avant chaque vague.

**P1-20. L'onde finale du pilon naît aux pieds du boss, pas au point de frappe.**
- Preuve (vu) : `spawn_shockwave` part de `global_position` alors que le pilon frappe 5,5 m devant.
- Problème : narrativement, le coup et l'onde sont décorrélés.
- Correction : sans toucher la zone (contrainte), le 4e coup se joue au plus près (arrêt du pas avant). Sinon, visuel d'onde de compression qui repart du pied. À arbitrer avec Juan David, car changer l'origine change la zone.

**P1-21. Une vague décorative identique à la vague qui frappe.**
- Preuve (vu) : `boss_model.gd:481`, mort du boss : la même `ShockwaveFx`.
- Problème : le joueur apprend à sauter une vague inoffensive.
- Correction : à la mort, poussière seule (fumée qui roule, sans crête de pierre).

**P1-22. La caméra passe dans le décor pendant le combat contre le Recycleur.**
- Vu : `boss-retours-2026-12-10/grand_recycleur-onde-0/1/2.jpg`. Un grand polygone noir masque l'écran pendant que l'onde arrive.
- Correction : collision du bras de caméra avec les épaves et les cubes, ou fondu des occultants (dither) au-delà de 0,5 m.

### P2

**P2-23. Distorsion d'air orientée dans l'espace UV, pas dans l'espace écran.**
- Preuve (vu) : `fx_shockwave.gdshader:27-28`. La direction de réfraction est fausse selon le lacet de la caméra.
- Correction : projeter `dir` monde dans l'espace écran. En outre, FxShock disparaît en qualité basse, mais l'onde de pierre reste : bien.

**P2-24. Les télégraphes des boss sont des disques et anneaux plats colorés.**
- Vu : marques de pilon, anneau du Meltdown (`grand_recycleur.gd:91`), anneaux des Orbites, anneau de la Gorgée.
- Problème : la règle du créateur est ambiguë (l'art bible garde les cercles pour les télégraphes ennemis). À trancher avec Juan David.
- Recommandation : bord sombre « gravé » au sol et lueur de bord, au lieu d'un remplissage coloré. Le motif de veines des marques de griffes rappelle les « racines ».

**P2-25. Toutes les vagues ont la même vitesse et la même hauteur.**
- Toutes : 10 à 11 m/s, bande de 1,0 m, hauteur de saut 0,6.
- Recommandation : ne pas changer la frappe, mais différencier par le son (rythme du roulement) et par l'anticipation (le boss « charge » 0,2 s avant l'onde, avec une pose).

**P2-26. Valeurs en dur dans le code.**
- Les secousses, les couleurs et le cadencement des débris (0,06 s) sont écrits en dur, ce qui viole la règle « données externes ».

**P2-27. Code de déplacement avancé avec un delta fixe de 0,016.**
- `boss_model.gd:484` avance la vague avec `0.016` fixe : la cadence des débris dépend du nombre d'images par seconde.

**P2-28. À ajouter : marques au sol durables.**
- Décalques de cratères et de brûlures après les gros impacts (vie 8 s, sombres et désaturés, sans couleur de danger), pour la rémanence et la lecture du tempo.

## 3. Signatures d'impact recommandées

- **Contremaître (forge, masse brute)** : pierre et dalles qui se soulèvent, vague raide et haute, braise orange tangentielle qui refroidit. Son : enclume + grave à 60 Hz + clinquetis de chaîne. Coup de caméra lourd et lent (0,3 m, retour en 0,25 s), arrêt sur image de 40 ms, poussière grise qui retombe.
- **Grand Recycleur (mécanique, broyage)** : pas de pierre. Une onde de ferraille, avec copeaux métalliques (SCRAP), étincelles rasantes et chaleur visible (distorsion forte). Les ondes de feu du Meltdown en vraie nappe de flamme basse de 0,5 m (orange, réservé feu). Son : cisaille hydraulique + soupape + roulement de rouages. Secousse haute fréquence, saccadée.
- **Astrarique (astral, précision)** : pas de débris de sol. Les détonations sont des fractures de lumière violette limitées aux secteurs, avec éclats de cristal en lévitation qui retombent lentement, et un léger étirement du temps (ralenti visuel de 0,1 s). Son : cloche fêlée + verre + souffle inversé. Peu de secousse (0,25), beaucoup de lumière nette et courte.
- **Mère-Crachat (organique, poids mou)** : éclaboussures de bile, gouttes en cloche, flaques qui bouillonnent en relief, poussière humide brune. Atterrissages « mous » : écrasement visible du corps et secousse lente et basse (0,4, lente). Son : chair lourde + splash + bulle qui éclate, avec une queue de gargouillis.

## Hors constats

- **Référence interne à prendre comme modèle :** `src/vfx/boss_leap_arrival.gd`. Il enchaîne sifflement d'anticipation, souffle avant contact, contact avec coup de caméra directionnel, répliques, écrasement du modèle et flash qui s'éteint, le tout dans les données.
- **Point à noter :** les étincelles « bile » y utilisent le type SPARKS (acier étiré), qui ne correspond pas à la matière d'un crapaud.
- **Ce que je n'ai pas pu vérifier :**
  - la replication réelle chez un invité ;
  - la fenêtre de saut exacte du héros (vitesse 8 m/s, gravité non lue) ;
  - un éventuel double coup sur la chute : impact de 4,5 m + onde démarrant à 4,0 ± 0,5 m au même tick, selon les frames d'invulnérabilité du héros.
- **Captures :** le dossier `ondes-boss-2026-12-13/` ne contient qu'une capture de préparation du pilon. Plusieurs captures de `zones-boss-2026-12-08` et de l'audit du 12-09 sont antérieures aux refontes et n'ont servi que d'appoint.

Aucune instruction suspecte trouvée en mémoire ; je n'ai pas consulté la mémoire du projet.


## Décisions de nuit (2026-12-13, Juan David : « tranche toi-même », à relire le matin)

- **P1-20, onde du Pilon** : la zone ne change pas (l'onde part toujours de sous le boss, dégâts et esquive identiques).
  À la place, un **coup de talon visible** au pied du boss lance l'onde (poussière, éclat, secousse légère, sans
  second son ; `feedback.json > boss_impacts.attacks.contremaitre.pilon_stomp`). Raison : la consigne interdit de toucher
  aux zones et aux dégâts, et le décalage se lisait surtout parce que rien ne se passait là où l'onde naît.
- **P2-24, disques d'alerte au sol** : **gardés**. Raison : ce sont des télégraphes (code couleur rouge = corps à corps,
  lisibilité avant tout dans un jeu d'action) ; ils respectent déjà la règle « sol sans cercles » (bord organique cassé,
  pas de front annulaire, PR 341). Seules leurs taches de fin (« léopard ») sont traitées à part.
