# Relecture du Fantassin sous Unreal (commit f1ef76a1, base c84fbae5)

Méthode : code lu et comparé à Godot, tests cloud, planches `vfx-preview` regardées. **Rien n'a été compilé ni vu dans Unreal** : notes plafonnées à 7.
Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/` (Unreal) et `src/gameplay/` (Godot).
Tests : `bash unreal/tools/cloud-tests/run.sh fantassin`, lancé une fois dans une copie : **11 / 11 verts**. Ils ne couvrent ni les menus, ni la fin de partie, ni les animateurs.

## Verdicts

| Écart | Verdict | Preuve |
|---|---|---|
| C01 Estoc chargé | **corrigé dans le code** | `Private/Combat/BSHeroCombat.cpp:878` (charge), `:952` (22 → 72 dégâts, 8 → 13 ticks) ; 2 marques : `Private/Combat/BSFantassinKit.cpp:65` et `:662` ; clic tenu : `Private/Match/BSMatchPlayerController.cpp:228-247`. Le critère « 0,9 s = 72 » est faux aussi pour Godot : 16 + 54 ticks, soit environ 1,17 s pour la charge pleine. |
| C02 Ultime et jauge | **corrigé dans le code** | `BSFantassinKit.cpp:259` (touche), `:723-735` (8 lames) ; touche reliée dans `BSMatchHeroRig.cpp` > `PressUltimate` ; jauge au HUD : `BSMatchHud.cpp:517` |
| C04 Lame montante | **corrigé dans le code** | `BSHeroCombat.cpp:986` (×1,15 au saut, ×1,5 après un finisher qui a touché), appelée au saut `:1089`, coup appliqué `BSHeroCombatComponent.cpp:592` |
| C16 Animateurs coupés | **corrigé dans le code** | `Private/Presentation/BSModelPresenter.cpp:34-35` (défaut 1), création dans `BeginPlay`. La condition posée par C16 (« après une partie complète sans erreur ») n'est pas démontrée dans ce que j'ai lu. |
| C19 Saut de pose | **rouvert** | `Private/Presentation/BSClipAnimInstance.cpp:141` : toujours `From = (Alpha >= 0.5f …) ? To : From`. Fichier non touché par le lot. |
| C20 Cadence non suivie | **corrigé dans le code** (chemin par défaut) | `BSModelPresenter.cpp:703` utilise `ScaledPhases`. Le chemin de repli (`:406`) reste non calé : visible seulement si l'animateur ne se crée pas ou si la variable vaut 0. |

## Réponse au point 5 : clic tenu

**Oui, l'Estoc part tout seul** dès que la charge a atteint 18 ticks (0,3 s), aux cartes comme à la fin de partie. Sous 18 ticks, la charge s'annule proprement.

## Combat du Fantassin : 7/10 (lu dans le code, effets en aperçu hors moteur)
Règles, valeurs et durées du kit conformes à Godot et aux JSON dans tout ce que j'ai comparé ; tests verts.
Plafond de 7 faute d'essai en moteur ; restent un coup non voulu aux interruptions et trois défauts de finition.

- [P1][certain] H23. L'Estoc chargé part seul à la fermeture des cartes — le joueur choisit une carte et le héros fonce jusqu'à 6,5 m droit devant, parfois dans le danger. Preuve : `BSMatchPlayerController.cpp:415-428` (l'ouverture vide les touches puis met `bAttackHeld` à faux), `BSCombatHud.cpp:78-97` (pause), puis au premier tick `BSHeroCombat.cpp:886-896` lit « relâché » et appelle `ReleaseCharge`. Godot : `player/local_input.gd:82-93` relit le bouton à la reprise ; clic gardé = la charge continue, clic relâché pour choisir = la ruée part aussi. Correction attendue : un relâchement forcé (cartes, menu, verrou) appelle `CancelCharge`, seul un vrai relâchement frappe. Critère de réussite : charge pleine, cartes ouvertes puis fermées, aucun `LungeStart`.
- [P2][certain] H23. Même ruée pendant le plan de fin — à la victoire (boss tué par une lame pendant une charge), le héros traverse le plan au ralenti. Preuve : `BSMatchDirector.cpp:1013` puis `BSMatchHeroRig.cpp:218-226` (`SetAttackHeld(false)`) ; rien n'arrête la simulation du héros, et ses lames continuent de voler. Godot : `match/match_server.gd:814-829` fige aussi le groupe « player ». Correction attendue : annuler la charge et figer le kit dans `Finish`. Critère de réussite : fin forcée avec clic tenu, héros immobile, plus aucun chiffre de dégât.
- [P2][probable] H24. Même ruée après le menu pause — Échap pendant une charge, puis reprise. Preuve : `BSMenuSubsystem.cpp:588` vide les touches ; l'action « Completed » qui suit doit mettre `SetAttackHeld(false)`. L'ordre exact dépend d'Enhanced Input en pause, à confirmer en moteur. Godot : clic gardé = la charge continue. Correction et critère : comme le premier défaut.
- [P2][certain] C21. Lancer en courant : le corps ne se tourne pas vers le viseur — la lame part devant, le héros se cale net vers sa direction de course. Preuve : `BSFantassinKit.cpp:329` pose le regard, écrasé le même tick par `BSHeroCombat.cpp:1114-1117`, puis appliqué sans lissage (`BSHeroCombatComponent.cpp:401-404`, `:927-932`). Godot : `player/hero_skill.gd:66` pose le corps au viseur, puis `hero_tick.gd:215-230` le ramène en douceur. Correction attendue : garder la direction du lancer pour le calage net de ce tick. Critère de réussite : course latérale, lancer, corps face au viseur à la première image.
- [P2][certain] C22. Fumée d'Emprise bleu foudre — l'arrachage laisse une boule bleue sur l'ennemi, proche de la couleur réservée à la foudre. Preuve : `Private/Vfx/BSVfxRecipes.cpp:760` teinte la fumée avec `R.Deep` (`#054D8C`, `Data/vfx.json:15`) ; visible sur la planche `t3f/img_emprise/planche_00.png`, images 2 à 4. Godot : `src/vfx/fantassin_fx.gd:525` utilise `MIST`, un bleu-vert. Art bible § 4 : foudre bleue, Fantassin turquoise. Correction attendue : teinte `MIST`. Critère de réussite : planche `fantassin_emprise` sans tache bleue.
- [P3][certain] C23. La charge ne se voit pas au début — aucune énergie pendant les 0,3 premières secondes de charge. Preuve : `Private/Vfx/BSVfxWorld.cpp:685-686` attend un ratio ≥ 0 (18 ticks). Godot : `player/hero_moves.gd` > `_charge_feedback` pulse dès le tick 8. Correction attendue : pulsation faible dès le tick 8. Critère de réussite : effet visible avant le seuil.

Lame perdue ? Pas de cas trouvé : mort et réapparition la retirent, un mur la fait revenir, la pause la fige, une durée de vie de 5 s la borne. Seuls les obstacles `WorldStatic` l'arrêtent (`BSHeroCombatWorld.cpp:34`) ; je n'ai pas vérifié les portes mobiles.

Ce qui est déjà bon :
- Rappel, Tranche de retour, éventail, éclat d'Emprise, plafond de recharge, invulnérabilité : même logique que Godot.
- Planches : aucun cercle plat ni éclair au sol ; lame, montante et Tempête lisibles, en turquoise.
- HUD, sons et objets liés à la lame sont branchés, et les objets autrefois retirés sont de nouveau proposés.

## Animation : 6/10 (lu dans le code)
Les bons gestes, départs, arrêts et réactions sont branchés et calés sur la cadence réelle.
C19 reste ouvert et le réglage passe à 1 pour tous les ennemis et boss sans preuve en moteur dans ce lot.

- [P2][probable] C19. C19 : saut de pose sur fondu interrompu — ruée juste après un coup, le corps saute d'une pose à l'autre. Preuve : `BSClipAnimInstance.cpp:141`. Les animateurs enchaînent plus de clips courts (départ, arrêt, réception), donc le cas devient plus fréquent. Correction attendue : repartir de la dernière pose calculée. Critère de réussite : ruée 50 ms après un coup, image par image, sans saut.
- [P2][certain] C24. Réaction au coup coupée pendant une charge — touché en chargeant, le héros perd son geste de douleur au tick suivant. Preuve : `BSHeroCombat.cpp:882-884` émet `ChargeCancel` après le coup, et `Private/Animation/BSHeroAnimator.cpp` > `OnChargeCancel` remet la tenue à 0, y compris celle du clip de coup. Godot : même défaut (`player/hero_animator.gd:600-603`). Correction attendue : ne lever la tenue que si le clip en cours est la charge. Critère de réussite : geste de coup tenu 0,3 s.
- [P3][probable] C25. Boss figé sur la fin de son cri — après l'entrée, s'il reste sur place, il garde la dernière pose au lieu de respirer. Preuve : `Private/Animation/BSBossAnimator.cpp` > `OnSpawn` retient « idle » ; la mise en scène joue ses clips sans le prévenir (`BSModelPresenter.cpp` > `SetStagedClip`), puis `Tick` ne relance pas « idle » car il le croit en cours. Se débloque au premier pas ou coup. L'ancien chemin lisait le clip réellement joué. Correction attendue : `ClearStagedClip` remet à zéro le clip courant de l'animateur. Critère de réussite : fin d'entrée de chaque boss, reprise en garde visible.
- [P3][certain] R33. Course non contrôlée à l'import — l'animateur demande le clip `run`, absent des `required_clips` de `unreal/tools/models.json` (qui citent encore `ual__Jog_Fwd_Loop`). La bibliothèque source le contient, donc pas de panne attendue ; mais s'il manquait, le héros glisserait en pose de repos sans erreur (`BSHeroAnimator.cpp` > `PlayLoop`). Correction attendue : l'ajouter. Critère de réussite : `check_models.py` échoue sans lui.

Animateurs allumés, ce que j'ai vérifié :
- Sévère, Demain-9 et Brèche : non touchés, leur présentateur rend la main avant (`BSModelPresenter.cpp` > `BeginPlay`).
- Ennemis : les 4 modèles du dépôt ont leurs 6 clips ; un clip absent est ignoré, sans plantage.
- Boss et Fantassin sans « idle » importé : retour aux règles simples, avec un avertissement au journal.

Ce qui est déjà bon :
- Impact du geste calé sur le premier tick actif, gel sur coup respecté.
- Croix du dos cachée pendant le vol ; croix d'énergie si la lame 3D n'est pas importée.
- Les gestes de charge, montante, lancer et ultime suivent les mêmes règles que Godot.
