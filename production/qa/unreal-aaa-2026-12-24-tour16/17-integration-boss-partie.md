# Vérification « Intégration », lot B (tête bbbc8a78)

Lu dans le code et comparé à Godot ; aucune image du moteur. Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`.
Tests hors moteur, tous verts : boss 15, match 35, match_deroule 10, vfx 34, audio 21, items 24, net 60, radome 18, crapaud 11, astrarique 15, ennemis 44, hud 19, breche 38, tutoriel 11.

## Écarts vérifiés

- **B29 tenu** : `Private/Bosses/BSBossBase.cpp:152-156` réévalue la cible à chaque pas de décision, hors préparation et coup (`IsTargetLocked`) ; dégâts notés par héros dans `ApplyResolvedHit` ; réglages `bosses.json > targeting` posés sur ceux des ennemis (`Private/Data/BSGameDataLoader.cpp`). Test `BossHatesWhoHurtsMost` vert.
- **B31 partiel : tenu en solo et chez l'hôte, pas chez l'invité.** Hôte : les deux boss naissent au même pas (`Private/Match/BSMatchDirector.cpp:900-905`), entrée complète et invulnérable, décision G-05 écrite. Invité : voir E97.
- **B32 tenu** : plus aucun test de décor (`Private/Bosses/BSContremaitre.cpp:339-364`) ; coup envoyé avec `bArea = false` (`:353`), donc la nouvelle règle du couvert (E75) ne le bloque pas. G-04 écrite.
- **B33 tenu** (à revoir en jeu) : poussière à chaque choc, vague au dernier, gerbe dorée avec le carillon (`BSMatchDirector.cpp:144, 527-541`, `Private/Vfx/BSVfxWorld.cpp`, `BossCorpse`). Branché aussi à l'Entraînement (`Private/Tutorial/BSPracticeStage.cpp:552-565`) et chez l'invité (`Private/Net/BSNetGuestWorld.cpp:933`), boss final compris : l'hôte attend la fin de la chute avant d'annoncer la victoire (`Private/Net/BSNetHostWorld.cpp:517`). Un jumeau qui tombe en premier n'a pas d'or, comme voulu.
- **B34 tenu** : voile, hachures, cadre violet, « PROTÉGÉE · DÉGÂTS ×0,1 », « OUVERTE ! FRAPPE » (`Private/UI/BSHudPaint.cpp`, `BossGuard`, `BossGuardLabel` ; `Private/UI/BSHudModels.cpp`, `GuardLabel`), dans les trois HUD : partie, invité, HUD court. G-10 écrite.
- **B35 tenu** : `sound_2` lu (`Private/Bosses/Astrarique/BSAstrariqueData.cpp:90`) et joué (`BSAstrarique.cpp:86-89`) ; `rift_close` existe dans `audio.json`. La copie de l'invité passe par le même `Tick` une fois morte.
- **B36 tenu** : `BSBossBase.cpp:689`, 2,4 m au-dessus du sol du disque ; tous les appelants donnent un centre au sol. Couloirs et secteurs restent sans limite, comme `in_corridor` dans Godot. Pas de test automatique du critère « 3 m ».
- **E86 tenu** : `XpScale = MidIndex + 1` (`Private/Match/BSMatchRun.cpp:305`), copié au jumeau, appliqué au butin du dernier boss et à la mort du premier jumeau (`BSMatchDirector.cpp:1169`, `RewardMidBoss`). Test vert.
- **E87 tenu** : `Private/Waves/BSWaveWorld.cpp:234-240` ; les flaques sont vidées à la mort de la Mère-Crachat (`BSCrapaud.cpp:268`), donc pas de zone interdite fantôme.
- **E88 tenu** : l'objet est donné avant de payer, refus « Tu en portes déjà le maximum » (`Private/Match/BSMatchEvents.cpp:728-734`), test vert (`BSMatchTest.cpp:563`). G-06 écrite.
- **E89 partiel : juste pour l'hôte, pas pour les invités.** Hôte : 0,30 sans gel si un allié tue, gel et coup de caméra si c'est lui (`BSMatchDirector.cpp:471-485`). Invités : voir E98.
- **H63 tenu** : relance à la main = compétence, lancer automatique en fin de garde non (`Private/Hero/Breche/BSBrecheKit.cpp:1125`, `Private/Items/BSHeroItemsComponent.cpp:370`). Tests verts. Aucun autre lecteur de `Step` sur cet événement.
- **S43 tenu** : `BSMatchDirector.cpp:841`, à la place du héros, envoyé aussi aux invités ; `HeroRespawn` garde son propre son.
- **S44 tenu** : plafond de 3 retiré (`Private/Match/BSMatchHeroRig.cpp:443`) ; restent les 4 voix par son et le dédoublonnage, comme Godot.
- **U79 partiel : tenu en solo et chez l'hôte** (`Private/Progression/BSProgressionSubsystem.cpp:809-826`), **pas chez l'invité** : voir U99.
- **R68 tenu** : `Private/Arena/Radome/BSRadomeArenaActor.cpp:523-526` et `Public/Arena/Radome/BSRadomeLayout.h:198`, (0 ; 9), regard au nord ; place dégagée vérifiée par un test.

## Fusions

- `BSNetGuestWorld.cpp`, `BSVfxWorld.cpp`, `BSPracticeStage.cpp` : les deux côtés sont là, rien en double. Vérifié par comparaison de chaque fusion (b9c82e29, 82c73870) avec ses deux parents : `AnnounceTint`, `HeroHurt`, chiffres par type, `Sectors`, couleurs daltoniennes, retouches de l'Entraînement et `BossCorpse` cohabitent.
- Protocole : resté à 102 alors qu'un message a changé, voir E99. `BossCorpse` n'ajoute aucun message (il suit les sons d'équipe existants).

## Image mort-boss.png

Conforme à la direction artistique : aucun anneau plat, aucun éclair au sol, or seulement avec la récompense, aucune lumière sur la poussière. Le deuxième choc et la vague se distinguent bien, la vague dit la masse du corps.
Sous la référence AAA : la vague est faite de petits paquets ronds, pâles et séparés, sans traînée ni sens de course ; à 0,7 s on voit des taches, pas une poussée d'air. La gerbe d'or est une étoile à branches fixes suspendue en l'air, puis des losanges clairsemés : c'est un éclat de butin, pas la victoire sur un boss.
L'aperçu ne montre ni le corps du boss ni l'or par-dessus la poussière, alors que les deux se chevauchent en jeu (carillon 0,45 s après le dernier choc). Note : 6/10 (aperçu hors moteur).

## Nouveaux écarts

- [P2][certain] **E97 — Double Boss en coop : l'invité voit une autre entrée que l'hôte** — chez l'invité, la caméra filme le second boss au lieu du premier, et le second arrive avec son entrée normale (Faille, saut, ou porte de forge pour un Contremaître, donc deux corps mis en scène sur le même seuil) au lieu de sortir de terre à sa place. Preuve : l'étiquette `BossTwin` n'est posée que chez l'hôte (`Private/Match/BSMatchDirector.cpp:1103`) ; l'annonce réseau du boss ne la porte pas (`Private/Net/BSNetHostWorld.cpp:664-665`) et `MakeFoe` ne la pose pas (`Private/Net/BSNetGuestWorld.cpp:1078-1091`) ; `UBSBossStage` donne alors la caméra aux deux et garde la dernière (`Private/Presentation/BSBossStage.cpp:245, 291-292, 907-913`). Correction attendue : envoyer « jumeau » dans l'annonce (un champ texte y est vide) et poser l'étiquette avant la naissance de la copie. Critère de réussite : avec Double Boss, l'invité voit la même entrée que l'hôte, caméra sur le premier, second sorti de terre à sa place.
- [P3][certain] **E98 — Fin de vague en coop : l'invité ne sent pas son propre dernier coup** — l'invité qui vide la vague n'a ni arrêt sur image ni coup de caméra ; à trois ou quatre joueurs, un invité qui n'a rien fait reçoit la secousse pleine (0,75) dès que le tueur est un autre invité. Preuve : `Private/Match/BSMatchDirector.cpp:485` envoie une seule force à tous les invités, sans dire qui a tué ; aucun gel ni coup de caméra de fin de vague dans `Private/Net/`. Godot : `src/core/feedback_service.gd:392-414`, jugé sur chaque poste. Correction attendue : envoyer l'emplacement du tueur et laisser chaque invité choisir. Critère de réussite : tueur invité, gel et coup `finisher` chez lui, 0,30 chez tous les autres.
- [P3][certain] **U99 — Réserve d'offres de l'invité : le niveau passe avant le boss, et le titre peut mentir** — avec un niveau puis une récompense de boss en réserve, l'invité ouvre d'abord le niveau. Avec deux niveaux puis un boss, le deuxième écran s'annonce « boss » mais montre les cartes du niveau, et le troisième l'inverse. Preuve : `Private/Net/BSNetGuestWorld.cpp:703-714` range les offres par ordre d'arrivée et `Private/Net/BSNetGuestRunWidget.cpp:199-211` montre toujours la première, alors que l'écran place le boss devant (`Private/UI/BSOfferModels.cpp:137-148`). Godot : `src/ui/levelup_model.gd:55-65`. Correction attendue : ranger les boss devant dans `Board.Offers`, sans déplacer l'offre affichée. Critère de réussite : niveau, niveau, boss en réserve donne boss, niveau, niveau, chaque titre avec ses cartes.
- [P3][certain] **E99 — Version du protocole non changée** — deux joueurs dont les versions encadrent le commit 1a80db8c peuvent se rejoindre ; l'ancien ne voit pas la détonation du Cadran de l'Astrarique. Preuve : `Public/Net/BSNetHandshake.h:12` vaut 102 depuis 4231c867, et `EBSNetStrike::Sectors` est ajouté après (`Public/Net/BSNetBossFx.h:76`) ; une valeur inconnue est jetée (`Private/Net/BSNetBossFx.cpp:135`). Correction attendue : passer à 103, une seule fois avec le champ de E97. Critère de réussite : une ancienne version est refusée avec le message prévu.
- [P3][probable] **V91 — Mort de boss : vague en taches et or trop mince** — la vague se lit comme des bouffées séparées et la gerbe d'or comme un butin ordinaire. Preuve : mort-boss.png, lignes 2 et 3 ; `Private/Vfx/BSVfxRecipes.cpp`, `CorpseFall` (19 traînées de 5 bouffées, une particule chacune) et `CorpseReward`. Correction attendue : bouffées étirées dans le sens de la course et reliées à leur base, étoile plus brève et braises d'or plus hautes et plus nombreuses, aperçu avec le corps et l'or posé sur la poussière. Critère de réussite : à 0,4 s on lit une poussée continue et inégale ; l'or se détache de la poussière à la caméra de jeu.

## Notes (plafond 7 sans image du moteur)

- Boss (B29 à B36) : 7/10 (lu dans le code)
- Déroulé (E86 à E89) : 7/10 (lu dans le code)
- Objets et offres (H63, U79) : 7/10 (lu dans le code)
- Sons (S43, S44) : 7/10 (lu dans le code)
- Arène, départ du Radôme (R68) : 7/10 (lu dans le code)
- Effets, mort de boss : 6/10 (aperçu hors moteur)
- Réseau, parité de l'invité : 6/10 (lu dans le code) : E97 à E99
