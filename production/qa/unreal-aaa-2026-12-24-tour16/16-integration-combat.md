# Vérification « Intégration » : E73 à E85, H62, C50 à C55 (tête bbbc8a78)

Chemins : `unreal/BestSlayer/Source/BestSlayer/Private/` sauf mention ; Godot = `src/gameplay/`. Lecture du code et tests hors moteur relancés (ennemis 44/44, combat 45/45, Brèche 38/38, objets 24/24, verts). Rien n'a été compilé dans Unreal ni vu dans le moteur.

## Verdicts
- **E73 : partiel.** Tenu pour le corps : les quatre héros ignorent les corps vivants (`Combat/BSHeroCombatComponent.cpp:154-159`, `Hero/Common/BSRosterKitComponent.cpp:230`, `Hero/Demain9/BSDemain9KitComponent.cpp:204`, `Hero/Breche/BSBrecheComponent.cpp:210`), sans retour à « Block ». Les coups passent encore, car les requêtes sont par type d'objet (`Enemies/BSEnemyBase.cpp:551-637`, `BSEnemyProjectile.cpp:109-137`). Les cubes et balises restent solides. Il manque la caméra (C56), la poussée de retombée des boss (B38) et la prédiction de l'invité (E96).
- **E74 : tenu.** `BSTargetSelector.cpp` suit `enemies/target_selector.gd` ; branché dans `Enemies/BSEnemyBase.cpp:431-460`, élites `BSEliteComponent.cpp:75`, boss `BSBossBase.cpp`, garde de Brèche `BSBrecheCharacter.cpp:21-24`.
- **E75 : partiel.** Tenu pour le Pétard et les ondes (`BSEnemyBase.cpp:462-482, 620-627` ; `BSBossBase.cpp:656, 759`). Il manque la bonne étiquette sur deux coups du Contremaître (B37).
- **E76 : tenu.** L'explosion divise par DamageScale pour les ennemis (`BSEnemyBase.cpp:637`).
- **E77 : tenu.** `BSSeparation.cpp` suit `separation.gd` ; appliqué hors piqué du Volant (`BSEnemyBase.cpp:484-505`).
- **E78 : tenu.** Plus de garde sur l'apparition (`BSEnemyBase.h:75`, ApplyResolvedHit).
- **E79 : tenu.** L'étourdissement ne teste plus l'armure ; le test reste pour l'armement et le choc (`BSEnemyBase.cpp:685, 846`) ; la mèche du Pétard s'éteint (`BSEnemyTypes.cpp`, OnPhaseEntered).
- **E80 : tenu.** `Combat/BSHeroCombatWorld.cpp:334`, `Hero/Breche/BSBrecheComponent.cpp:1338`.
- **E81 : tenu.** Cône avec corps du héros et bande de hauteur (`BSEnemyBase.cpp:575-606`).
- **E82 : tenu.** KillXp (`Match/BSMatchPlay.cpp`, vers 181), test 16.
- **E83 : tenu.** `Match/BSPlayActors.cpp:87-93`, plafond lu dans feedback.json.
- **E84 : tenu.** Arrêt au premier héros touché (`BSEnemyBase.cpp:566-569`) ; le Volant en garde plusieurs comme `volant.gd:344`.
- **E85 : tenu.** `Match/BSMatchDirector.cpp:1228` ; mèche propre et chute exclues, comme Godot.
- **H62 : tenu.** `Items/BSItemFeed.cpp:30-31`, étiquettes réelles de Brèche ; `BSHeroItemsComponent.cpp:370-373`.
- **C50 : tenu.** Vibration par force de secousse pour les quatre kits et les boss ; demandes simultanées fusionnées au maximum (`BSVfxFeedback.cpp:195-219`).
- **C51 : tenu.** `Combat/BSHeroCombatComponent.cpp:534-540`.
- **C52 : tenu.** ApplyMelee teste le décor si bArea, vrai pour l'onde seule (`BSHeroCombat.cpp:619`).
- **C53 : tenu.** `Bosses/BSBossCamera.cpp:25`, comme `boss_focus.gd:146-149`.
- **C54 : tenu.** BaseMoveSpeed (`BSHeroCombat.cpp` vers 821, `BSMatchPlay.cpp:155`).
- **C55 : tenu.** BodyDir = avant de l'acteur (`BSHeroCombatComponent.cpp` vers 261, `BSHeroCombat.cpp:714`).

## Nouveaux écarts
- [P1][certain] **C56 — La caméra bute sur les ennemis et s'écrase sur la tête du héros** — Quand un ennemi ou un boss passe entre la caméra et le héros, l'image saute vers l'avant. Depuis E73 le héros peut se tenir DANS un ennemi : la sonde part alors dans sa capsule et la caméra tombe au pivot. Preuve : bras à collision sur ECC_Camera (`Game/BSPlayableHero.cpp:30-32`, `Match/BSMatchHeroRig.cpp:64-66`) ; aucun ennemi, boss ni héros n'ignore ECC_Camera (seuls `BSMenuHubActor.cpp:412`, `BSTutorialStage.cpp:220`, `BSPvpArenaActor.cpp:337` le font) ; Config/ ne change pas le profil « Pawn », qui bloque Camera d'origine (réglage du moteur connu, non relu ici : moteur absent). Pivot à 1,6 m, capsules de boss de 3,4 à 7,8 m. Godot : bras limité au décor (`player.tscn:54-56`). Le premier cas existait avant E73, qui l'aggrave. Correction attendue : ECC_Camera en Ignore sur les capsules des ennemis, boss, héros et de leurs répliques en ligne. Critère de réussite : héros au centre d'un Tank puis sous le Contremaître, la longueur du bras ne change pas ; un mur la raccourcit toujours.
- [P2][certain] **B37 — Le saut et le dernier coup de pilon du Contremaître s'arrêtent derrière un pilier** — La zone annoncée au sol couvre le héros, mais il ne prend rien ; les premiers coups de pilon, eux, passent. Preuve : GroundImpact donne le nom d'effet comme étiquette du coup (`Bosses/BSBossBase.cpp:696-700`) ; `BSContremaitre.cpp:443-444` envoie « pilon_final » et `:750` envoie « leap », absents de `exempt_tags` (`assets/data/enemies.json:26`), comparés à l'identique (`BSEnemyBase.cpp:462`). Godot marque toujours « pilon » (`contremaitre.gd:427-431`, saut compris). G-03 dit « sauts de boss compris », ce qui contredit Godot pour le saut et ne couvre pas le dernier pilon. Correction attendue : séparer l'étiquette du coup (« pilon ») du nom d'effet, et corriger la phrase de G-03. Critère de réussite : derrière un pilier mais dans le disque, les trois coups de pilon et le saut touchent tous.
- [P2][certain] **B38 — Le boss éjecte encore le héros en retombant** — À la fin d'un saut du Contremaître ou d'un bond de la Mère Crachat, un héros dessous est déplacé d'un coup jusqu'au bord, même après une esquive réussie. Preuve : ShoveHeroesOut (`BSContremaitre.cpp:319, 748, 757-772` ; `BSCrapaud.cpp:253, 744, 780`), prévu quand les corps se bloquaient ; déplacement jusqu'à environ 2,9 m sous le Contremaître. Rien d'équivalent dans Godot (`contremaitre.gd:655-668`, `mere_crachat.gd:194-229`). Correction attendue : retirer ces appels. Critère de réussite : héros invulnérable sous le point de chute, sa position ne change pas à l'atterrissage.
- [P2][probable] **E96 — L'invité en ligne accroche sur les œufs** — En traversant un œuf, l'invité peut être ramené en arrière par à-coups. Preuve : le rejeu `Net/BSNetHeroDriver.cpp:626-643` n'ignore que son corps et le canal Pawn, alors que l'œuf bloque (`BSCrapaudEgg.cpp:21`) et que le vrai héros l'ignore (`BSCrapaudEgg.cpp:42-49`). Correction attendue : ajouter au rejeu les acteurs que la capsule ignore. Critère de réussite : avec 100 ms de latence, traverser un œuf sans recalage.

## Notes (plafond 7 sans image du moteur)
- Ennemis (ciblage, coups, séparation) : 7
- Collisions du héros et caméra : 5,5 (C56, E96)
- Boss : 6,5 (B37, B38)
- Attaques du héros, objets, manette : 7

Il ne faut pas revenir sur E73 : la règle est celle de Godot, il faut la compléter.
