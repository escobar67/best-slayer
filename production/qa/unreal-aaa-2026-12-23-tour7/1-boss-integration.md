# Relecture t7 : reprises de l'intégration, arrivées et morts de boss (commit 240329bd)

| N° | Verdict | Preuve |
|---|---|---|
| C35 | tenu (non vu) | `Private/Presentation/BSRosterPresenter.cpp:466-494` : décalage du corps ajouté aux remparts tenus, pas à ceux en vol |
| C36 | tenu (non vu) | `Private/Match/BSMatchDirector.cpp:700-706`, `BSMatchMarker.cpp:365` ; la séquence est lancée avant (`BSMatchHeroRig.cpp:654-672`, SyncLife). Reste un fil de 1 mm au lieu d'un trait caché |
| C37 | tenu | `Private/Combat/BSHeroCombatComponent.cpp:364-365,404-405,927` : cap gardé jusqu'à la lecture par l'image, quel que soit le nombre de pas |
| C38 | **partiel** | réapparition pendant une entrée : boss cadré. Cas inverse (entrée pendant un plan du héros) : caméra bloquée, voir C46 |
| C39 | tenu | `Private/Match/BSMatchHud.cpp:262` passe par CinematicOf ; texte `BSMenuOptions.cpp:143` |
| C40 | tenu | `Private/Match/BSMatchPilot.cpp:328-333` |
| C41 | tenu | `Private/Game/BSPlayerController.cpp:124,163-176,194-240`, reprise dans `BSMenuSubsystem.cpp` (GiveInputBack, Tick) ; aide lue à chaque image, `BSPlayableHero.cpp:92` |
| C42 | **partiel** | ruban lisse, croissant et Moulinet de lame lisibles ; Tempête, 3e image : gerbe blanche pure sur la tête (`t7-fantassin-tempete.jpg`, ligne 2) |
| C21 | tenu | reste levé par C37 |
| H16 | tenu (non vu) | reste levé par C35 |
| B18 | tenu | `BSVfxRecipes.cpp` (AstralLine) : dalles séparées et aiguilles dressées ; planche astral : aucune ligne brisée |
| B19 | tenu (non vu) | 21 vraies pièces, `BSBossRemains.cpp` (AddPart, Burst), `BSPlayAstrarique.cpp:18-33` ; coût : B27 |
| B21 | **partiel** | bon en partie ; chaîne accrochée en l'air (B25), corps qui s'enfonce encore à l'entraînement (B26) |
| B22 | tenu (non vu) | style Ground, `BSBossStage.cpp` (BeginStage), `BSBossArrival.cpp` (StepGround) ; doublon : B28 |

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`. Aucune compilation Unreal, rien vu ni entendu dans le moteur.

## Reprises de l'intégration (C35-C42) : 6/10 (lu dans le code, effets en aperçu hors moteur)
Six points sur huit sont bien repris, par des corrections courtes.
La reprise de C38 crée un défaut pire que celui qu'elle corrige : une caméra qui ne revient pas.

- [P1][certain dans le code, fréquence faible] **C46. Caméra figée quand un boss arrive pendant un plan du héros** (régression de 240329bd) — le héros est filmé (mort ou réapparition), le boss apparaît : l'image reste sur la caméra du plan, immobile. Le joueur ne voit ni l'entrée ni son héros se déplacer, jusqu'à une autre prise de vue (prochain plan du héros hors entrée, gros plan du Recycleur, fin de partie). Preuve : `Private/Hero/Control/BSHeroLensComponent.cpp:136-142` rend MayTakeView faux dès que le boss tient la vue ; `:342-347` met alors `bOwnsView = false` et annule le plan ; GiveBack (`:210-219`) sort aussitôt puisque `bOwnsView` est faux, donc SetViewTarget(héros) n'est jamais appelé. Avant ce commit, cette branche ne servait que si une autre caméra avait déjà pris l'image. Quand : les boss de mi-partie arrivent à l'horloge (600 et 1200 s, `Private/Waves/BSWaveFlow.cpp:233`), même en pleine vague, alors que mort et retour durent plus de 3 s ; aussi à l'entraînement si un boss est appelé pendant l'arrivée. Godot : non comparé. Correction attendue : dans cette branche, si la vue est encore la caméra du plan, la rendre au héros avant de lâcher. Critère de réussite : boss lancé à chaque instant des plans de mort et de retour, vue rendue au héros en une image, boss cadré.

## Arrivées de boss : 6,5/10 (aperçu hors moteur et code)
Cinq arrivées distinctes ; la sortie de terre est lisible, orange et grise, sans anneau. Le boss est invulnérable pendant son entrée : il ne peut pas être tué là. Un héros à terre ne fait pas attendre deux fois.
Retenu par un doublon visible (B28), par C46, et par l'absence de toute vue en jeu.

- [P2][certain] **B28. Cônes de repère sur la nouvelle sortie de terre** — dans une arène sans porte, trois cônes lisses et lumineux, bleu froid, le plus haut de 5,4 m, surgissent au centre à l'instant zéro et s'effacent en 1,4 s, alors que le Contremaître ne sort qu'à 1,3 s et ne crève le sol qu'à 4 s. Preuve : condition restée `Arrival == "door" && !bDoor`, `Private/Match/BSMatchDirector.cpp:977-981` et `Private/Tutorial/BSPracticeStage.cpp:368-372` ; formes `BSMatchMarker.cpp:124-131` ; taille 3,6. Godot : non comparé. Correction attendue : ne poser ce repère que si aucune mise en scène ne joue. Critère de réussite : rien d'autre que dalles et poussière avant la percée.

## Morts et dépouilles de boss : 5,5/10 (aperçu hors moteur et code)
Bonne structure : vraies pièces, chute au pas fixe (même résultat à 30, 60 et 144 i/s), lumières qui meurent, dissolution, boss final gardé. Boss tué en plein saut : reposé au sol avant sa dépouille.
La chaîne du Contremaître, demandée par le créateur, est fausse à l'écran ; l'entraînement garde l'ancien enfoncement.

- [P1][certain] **B25. Chaîne du Contremaître accrochée en l'air** — à sa mort, la chaîne quitte le poing et pend d'un point fixe à environ 5,8 m du sol pendant qu'il s'effondre. Preuve : `Private/Presentation/BSBossRemains.cpp` (TickRope) lit la main par `GetBoneLocation(chaine_1)`, mais `BSClipAnimInstance.cpp` (LayRope) vient de poser ce même os sur le premier point de la corde : la corde se suit elle-même. Mesure : dans le clip `death` de `bos_contremaitre_robot.glb` (échelle 3,15), cet os passe de 5,8 m (0,3 s) à 1,2 m (fin). Essai avec la vraie corde : écart final main-chaîne de 0 cm avec la main animée, 514 cm avec l'os relu, et aucun maillon au sol. Le test `depouilles` ne le voit pas : il fournit la main lui-même. Godot : `src/vfx/chaine_au_sol.gd` lit la pose animée avant de la modifier. Correction attendue : partir de l'os parent (LeftHand) avec le décalage du clip, ou lire la pose avant LayRope. Critère de réussite : premier maillon à moins de 5 cm du poing à chaque image, chaîne couchée à la fin.
- [P2][certain] **B26. Deux boss s'enfoncent encore dans le sol à l'entraînement** — le Contremaître et la Mère-Crachat glissent sous le sol de 4,4 à 6 s, puis disparaissent avant leur dissolution (8 s). Preuve : `Private/Tutorial/BSPracticeStage.cpp:532-556` n'est arrêté que par HoldsBody, vrai seulement si des pièces partent (`BSBossStage.cpp:113-119`, ThrowsPieces) ; ces deux boss ont `pieces: []`. Godot : dissolution (`bosses.json`, `vanish`). Correction attendue : supprimer SinkCorpse, comme dans la partie. Critère de réussite : quatre boss tués à l'entraînement, aucun corps qui descend.
- [P2][calcul certain, gêne probable] **B27. Mort de l'Astrarique très lourde** — chaque pièce est une copie du boss entier : 21 copies + le corps × 40 572 triangles = environ 890 000 triangles et 1,07 million de sommets déformés à chaque passe, ombres comprises, tous créés dans la même image. Dure 14 s, ou jusqu'à la fin s'il est boss final. Preuve : `BSBossRemains.cpp` (AddPart) ; `bos_astrarique_tripo.glb`. Le Recycleur en a 4, acceptable. Godot : vrais morceaux découpés dans un fil à part (`boss_shatter.gd`, split_surface). Correction attendue : morceaux statiques préparés à l'import, au moins sans ombre pour les petits et créés sur plusieurs images. Critère de réussite : pas d'image au-delà de 16,6 ms à l'éclatement.
- [P3][certain] **V25. Flaque de la Mère-Crachat posée d'un coup** — à taille finale dès la première image, avant que les gouttes ne retombent. Preuve : `t7-morts-boss.jpg`, ligne 1, image 1 (0,06 s) ; `BSRemains.cpp` (Splash) ne lit pas `grow_s`. Godot : `bosses.json`, `puddle.grow_s` = 2,2 s. Correction attendue : étalement progressif. Critère de réussite : la flaque grandit sous le ventre en 2 s.

## Ce qui est déjà bon
- Aucun cercle plat ni éclair au sol sur les planches ; violet, orange et vert restent à leur place.
- Pièces qui se couchent à plat, renvoyées par les murs ; effets et maillages détruits avec le boss.
- L'aide au cap (C37) existait déjà sous la même forme pour Brèche et Demain-9.

## Contrôles et limites
- `run.sh depouilles arrivee_boss vfx heros_controle match` : 88 tests sur 88. Ils ne couvrent ni C46, ni B25, ni B26, ni B28.
- `check-engine.sh` non terminé en 110 s : pas de résultat.
- Planches relues : mort, arrivée, astral, Fantassin (3 sur 5), héros (1 sur 2). Elles ne montrent ni les modèles, ni la chaîne, ni les pièces.
- Pause : lue dans le code seulement (ces effets avancent avec le temps du monde).
