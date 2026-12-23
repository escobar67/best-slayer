# Tour 2 — Sévère : H02, H03, H04 (commit 656150b4, base c84fbae5)

Méthode : lecture du chemin complet, tests hors moteur relancés, aperçu logiciel refait avec la vraie caméra de jeu. Rien n'a été vu dans Unreal.

## Verdicts

### H02 cônes du Sceau : `corrigé dans le code`
- Cônes gardés par `!bRealFire` : `Match/BSMatchBody.cpp:244`. `bRealFire` = `ABSVfxWorld::Find(this)` (l.213), relu à chaque image, donc pas de piège d'ordre d'initialisation.
- `ABSMatchGameMode::StartPlay` crée bien le monde d'effets (`Match/BSMatchGameMode.cpp:140`), sauf `bs.Vfx.World 0` : les cônes reviennent alors, comme prévu.
- La vraie zone est posée, déplacée, pulsée et éteinte par `OnSevere` (`Vfx/BSVfxWorld.cpp`, `SealPlaced` à `SealCleared`, `Died`) et par `UnbindHero`.
- Reste à voir en jeu : le bord du Sceau se lit-il avec les seules flammes ?

### H03 charge de l'Éventail : `rouvert`
Le branchement est bon, mais « prête » ne se lit pas de façon fiable en conditions réelles (défaut H18). « Pleine » se lit.
- Ce qui marche : `ComboCue` et `Special` arrivent à `OnSevere` (mêmes énumérations, `static_assert`). `FeedHero` retient les éclats une image seulement (`BeginFrame` vide `Held` et `HeldTongues`), donc rien ne reste allumé.
- Arrêts vérifiés dans `Hero/Severe/BSSevereKit.cpp` : coup reçu (`ReceiveHit`), mort (`Die`), réapparition (`Respawn`), dash, compétence et ultime (`MovesCancel`), saut (`OnJump`). Tous passent par `CancelCharge`, donc `bCharging` retombe.
- Coût : au plus 5 lames et 6 flammes tenues, sous les plafonds (40 et 128). Négligeable à la lecture, non mesuré.

### H04 sphères des projectiles : `corrigé dans le code`
- `GetBolts` n'est lu que si `!bRealFire` (`Match/BSMatchBody.cpp:233`). Chaque éclat garde sa lame et sa traîne (`FeedHero`, `SevereBolt`).
- Les sphères des croissants partent aussi. Sans vrai modèle d'éclat, `SevereCrescent` dessine toujours chaque croissant : aucun ne disparaît.

## Demain-9 et Brèche
Pas de régression trouvée. Leurs branches de `DrawKit` et de `FeedHero` sont inchangées ; les ajouts communs (`Hold(FBSVfxTongue)`, `HeldTongues`) ne servent qu'à la charge de Sévère. Tests hors moteur : vfx 16/16, severe 33/33, demain9 28/28, breche 33/33, match 31/31 ; `check-engine.sh` : 242 fichiers, 0 erreur. Ce n'est pas une compilation Unreal.

## Nouveaux défauts

- [P1][certain pour le code, probable pour la gêne en jeu] H18. Les croissants au repos noient le signal « prête » — autour de Sévère tournent deux grandes lames de feu, même couleur et même forme que les petits éclats de la charge, et elles passent devant la main. Preuve : `Vfx/BSVfxWorld.cpp:913` appelle `SevereCrescent` pour toutes les phases, `Orbit` comprise ; `Vfx/BSVfxRecipes.cpp:1108-1116` les dessine dressées, énergie × 0,7. Aperçu refait avec les croissants : `t2-severe-avec-croissants.png` (colonnes : 0,25 s ; 0,40 s ; 0,60 s en haut et 1,10 s en bas ; 1,90 s). Position des croissants dans l'aperçu : approchée. Calcul à part avec la formule d'orbite et `severe.json` : un croissant passe à moins de 100 px (en 1080p) de l'éventail 34 % du temps, et dans 58 % des fenêtres « prête → pleine » (0,7 s). Les images livrées ne montrent aucun croissant. Godot : `src/gameplay/player/severe_crescents.gd:566` (`blade.visible = flying`) et `:232` (gaine de feu cachée en orbite) : au repos, éclat d'obsidienne sans feu. Correction attendue : pas de lame de feu en orbite quand le vrai éclat est affiché, ou au moins l'éteindre pendant la charge. Critère de réussite : captures début, prête et pleine, croissants visibles, distinguables sans le son. Cet écart existait avant ce lot ; il fait échouer H03.
- [P2][probable] H19. À pleine charge, l'éclat de droite couvre la tête de la cible — l'éventail ouvert à 48° place une lame très claire juste au-dessus du viseur. Preuve : `Data/vfx.json > severe_charge` (`hand_side` 0,62, `shard_open_deg` 48, `shard_reach` 0,62) projeté avec la caméra de `hero_controller.json` (3,9 m, épaule 1,1 m, −10°) et 70° de champ vertical : centre de la lame à +8 px en largeur et 96 px au-dessus du viseur en 1080p, là où se trouvent tête et buste d'un ennemi à 6 m. Image : `t2-severe-camera-jeu.png`, colonne de droite. Le viseur lui-même reste libre. Godot : braises et flamme brève, rien de tenu. Correction attendue : resserrer ou décaler l'ouverture côté viseur. Critère de réussite : ennemi visé à 6 m entièrement visible, charge pleine tenue.
- [P2][certain] H20. La preuve livrée n'est pas prise depuis la caméra de jeu — elle ne permet pas de juger la lisibilité. Preuve : `unreal/tools/vfx-preview/preview.cpp:480` place la caméra à (−560, 60, 330) cm avec 80° de champ horizontal ; le jeu est à 3,9 m, 1,1 m à droite, environ 102° en 16:9. Il manque aussi la lévitation (22 cm), les croissants et des ennemis. Correction attendue : cadre de jeu dans l'aperçu. Critère de réussite : planche refaite avec ces trois éléments, puis capture Unreal.
- [P3][certain dans le code] H21. Partie finie clic tenu : l'Éventail part tout seul — `Finish` verrouille les entrées (`Match/BSMatchDirector.cpp:1013`), ce qui relâche le clic (`Match/BSMatchHeroRig.cpp:221`), et `TickChargeInput` lance `ReleaseCharge` si la charge est prête. Le joueur voit une salve de feu dans le plan de fin. Antérieur à ce lot. Godot : non vérifié. Correction attendue : annuler la charge au verrouillage. Critère de réussite : fin de partie en charge, aucun projectile.
- [P3][probable] H22. Repli incomplet — si le matériau lumineux et son repli manquent, `Dress` cache le maillage mais `Find` répond toujours : ni feu ni formes provisoires, donc Sceau et éclats invisibles. Preuve : `Vfx/BSVfxWorld.cpp:139` (`Dress`) et `:89` (`Find`). Seulement si les matériaux n'ont pas été générés sur le PC. Correction attendue : `bRealFire` faux si la couche lumineuse est cachée. Critère de réussite : sans matériau, les formes provisoires reviennent.

## Lisibilité et danger
- Prête contre pleine : la différence est nette (petit bouquet serré, puis éventail large qui bat) quand aucun croissant ne passe devant.
- Confusion avec un danger : risque faible. L'orange feu est réservé (art bible § 4, `#FF8A1F`) et la rampe de Sévère en est proche (`#FF6B1A`), mais Godot a la même, et le signal reste à la main, jamais au sol. À revoir en foule avec un Pétard.

## Lot Sévère : 6/10 (aperçu hors moteur et lu dans le code)
H02 et H04 sont propres et sans régression trouvée. H03 est bien branché et s'éteint toujours, mais son palier « prête » se perd dans les croissants au repos.
Plafond de 7 tant que rien n'a été vu dans Unreal.

Ce qui est déjà bon : le nombre d'éclats affichés est celui qui partira (`FanShards` partagé) ; toutes les annulations sont couvertes ; les réglages sont dans les données.
