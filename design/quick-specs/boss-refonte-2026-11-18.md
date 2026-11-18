# Refonte des boss — brief de travail (2026-11-18)

Demande de Juan David : « Les boss sont encore trop simplistes, redesign les complètement, attaques etc. Reprends la DA
du jeu […] Il faut qu'ils soient emblématiques. » Réponses à mes questions : **pas de cadre de lore** (« Oublie
l'histoire de panthéon, gothique… Reste sur la DA VISUELLE du jeu. Les boss doivent correspondre à ce qu'on voit »),
attaques : **« Tout réinventer »**, livraison : **« Les quatre d'un coup »**.

Lecture retenue : mêmes identifiants et noms (contremaitre, mere_crachat, grand_recycleur, astrarique), même famille
visuelle que les ennemis du jeu (fer sombre riveté, laiton, chiffons rouges, lueur à la couleur du danger ; Astrarique
en pierre pâle et or comme l'arène), mais silhouettes refaites, 3 à 5 fois la taille d'un héros, et kits d'attaques
entièrement nouveaux. Les anciennes attaques disparaissent.

## Contrat modèle ↔ jeu
- Clips : `windup_<id>` (étiré sur la préparation) et `attack_<id>` ; `recover` pour l'Astrarique ouverte.
- Accessoires : `bosses.json > <boss> > props > <nom>` → `res://assets/models/bosses/props/bos_prop_<nom>.glb`
  (hook 1,2 m pointe −Z origine à l'anneau ; egg 1,3 m origine au sol ; cube 2×2×2 m origine en bas ; saw Ø 2,4 m
  debout axe X ; weight Ø 2,2 m origine au centre). Repli sur une primitive si le fichier manque.
- Tailles : Contremaître ~5,5 m (capsule r 1,7 h 5,2) ; Mère-Crachat ~4,5 × 6 m (cylindre r 2,6 h 4,2) ;
  Grand Recycleur ~7 × 7 × 6 m (boîte 6 × 6,5 × 5,5) ; Astrarique ~7 × 5 m (boîte 4,5 × 6 × 4,5).
- Les scripts n'animent plus les primitives (cachées) ; `Body` ne sert qu'à l'orientation.

## Kits
**Contremaître** (10:00, mêlée, rouge) : `hook` Grappin (ligne 14 m, 0,7 s ; touché = tiré + coup de pilon, passer
`_attack` à "pilon" ; raté = ancré 1,6 s) · `pilon` Marche du pilon (3 cercles r 3,5 à 0,55 s, 3ᵉ = onde 2→11 m ; 4 en
phase 2 ; clip en boucle 0,55 s) · `chain` Moulinet (couronne 4–9 m, 0,8 s, 2 tours de 0,9 s, clip en boucle) ·
`furnace` Coulée (phase 2 : 5 couloirs orange en étoile 12 m, 0,9 s, brûlent 2 s, puis essoufflé 1,5 s déséquilibre
×1,5 ; clip non bouclé 3,6 s). Phase 2 : siffle 2 Faucheurs ; hook raté → chain à 50 %.
**Mère-Crachat** (20:00, distance, vert) : `mortar` Mortier (5 cercles r 2,2, flaques 6 s, 10 max ; 8 en phase 2) ·
`jet` Jet (16 × 1,6 m, balaie 100° en 2,2 s, boucle) · `brood` Couvée (3 œufs, éclosent en Tireurs après 4 s, œuf
brisé = déséquilibre) · `gulp` Gorgée (phase 2 : aspire 1,4 s + ravale les flaques, 1 orbe par 3 flaques (1 à 4),
dégâts de face ×2 pendant l'aspiration, boucle). Phase 2 : bond entre 3 positions à 120°.
**Grand Recycleur** (final, 3 phases, orange) : P1 `claws` Griffes (2 cercles r 3,5 puis central 4,5 + onde) ·
`press` Presse (rectangle 5 × 9 m, 0,9 s, mâchoire coincée 1,5 s) · `cubes` Compactage (3 cubes obstacles, 5 max) ;
P2 `saws` Scies (2 disques 6 s, rebonds, sautables) · `magnet` Aimant (rappelle les cubes en ligne droite) ;
P3 `meltdown` Fonte (3 ondes de feu à intervalles irréguliers, puis exposé 2,5 s ×1,5).
**Astrarique** (Cour des astres morts, violet) : fermée = blindée (×0,3), ouverte = vulnérable (clip `recover`) ·
`orbits` Orbites (2 anneaux d'orbes r 5 et 9, 5 s) · `pendulum` Pendule (3 lignes 24 × 2,5 m, 0,7 s ; 4 en phase 2) ·
`alignment` Alignement (3 marques puis rayon 30 m, puis s'ouvre) · `dial` Cadran (4 quartiers r 14, 2 opposés puis
les 2 autres 0,8 s après, puis s'ouvre ; 6 secteurs en phase 2).

## Notes techniques relevées dans le code (lecture de l'ai-programmer, non exécutée)
- `_end_attack` enchaîne toujours via `chain` des données : pour 50 %, tirer dans le flux `boss` puis
  `_begin_attack("chain")`. Pour hook→pilon : affecter `_attack` sans `_begin_attack`, lire les valeurs dans
  `boss["attacks"]["pilon"]`.
- Les télégraphes internes à la phase active doivent appliquer eux-mêmes `min_telegraph` (0,5 s).
- `_cleanup_effects()` (Étourdi, phase, mort) : y retirer télégraphes, crochet, couloirs ; flaques et œufs survivent
  à l'Étourdi et partent à la mort (`_on_death`).
- `hazard.gd` : soit explosion, soit zone durable → deux zones par crachat. Renforts : `get_parent().spawn_boss_add`.
- Déplacer un héros : `move_and_collide`. Œufs : `LAYER_ENEMY`, `combat_profile()`, `on_damage(final, packet)` ;
  attention au groupe `enemy` (compté par wave_manager, match_server, music_service).
- Saut : héros en l'air si `global_position.y >= jump_height`. ×2 de face : surcharger `incoming_multiplier`.
- Tests : `boss.call("_enter", 1)`, `set_physics_process(false)`, `player.set("_hurt_ticks", 0)`,
  `Rng.authority_override = -1` en `after_test`. `enemy_base` lit `$Body/Mesh` et `$HealthBar3D` : à garder.
- `boss_ttk_test.gd` lit `arena_waves.json > mid_boss_health`, pas les attaques : durées inchangées (65/65/134 s).

## Avancement
Voir `production/session-state/active.md`.
