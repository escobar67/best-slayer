# Relecture n° 3 des sons (commit 33417912)

Limite : lu dans le code, rien d'écouté ni compilé avec MSVC. Plafond 7. Parcours suivi : partie complète (`ABSMatchGameMode`), réglages par défaut. Tests cloud relancés et verts : audio 19, boss 10, crapaud 11, recycleur 12, menus 14, animation 32, vfx 21, severe 36. Ils couvrent les règles pures, pas les appels moteur décrits ici.

Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/Private/`, sauf mention contraire.

| N° | Verdict | Preuve |
|---|---|---|
| S01 | **tenu** | `bs.Anim.Animators` vaut maintenant 1 (`Presentation/BSModelPresenter.cpp:34-35`) : l'animateur du boss est créé et ses signaux vont à `BossAnimCue` (`:1266-1268`). Animateur éteint : un seul animateur, pour le son (`:322-328`). Pas de double lecture entre les deux chemins. Reste : S22, réglage à 0 seulement. |
| S02 | **partiel** | Les quatre cas signalés sonnent : Presse (`Vfx/BSVfxWorld.cpp:595`), mur (`:584`), ondes de Fonte (`Bosses/BSBossBase.cpp:758-760`), bond (`Bosses/BSCrapaud.cpp:720`). Le critère « un fracas par zone qui frappe » n'est pas atteint : le mortier de la Mère-Crachat reste muet (S23). |
| S05 | **tenu** | `Match/BSMatchHeroRig.cpp:575-578` joue à `TargetActor`, rempli par `Hero/Severe/BSSevereKitComponent.cpp:162`. Deux orbes à plus de 1,5 m font deux sons. Demain-9 et le Fantassin gardent le défaut : S28. |
| S13 | **tenu dans le code, à mesurer** | `Config/DefaultEngine.ini:37` et `:39-43` : 64 voix sur la plate-forme et sur la qualité audio. La règle du plus petit des deux et la syntaxe de `QualityLevels` restent à confirmer sur le PC (vague pleine). |
| S15 | **tenu** | `UI/Menus/BSMenuSubsystem.cpp:843` → `ui.refuse` → `shield_block` ; la validation garde `hero_lock` (`:846`). Restes : S26. |
| S17 | **tenu** | Couches facultatives sorties du compte (`Audio/BSAudioSubsystem.cpp:820-822, 895, 1297`). Tous les fichiers cités par `audio.json > events` et tous les thèmes d'arène, de boss et de fin existent : aucun avertissement attendu après un import complet. |
| S18 | **tenu** | Vitesse relue tant qu'elle est inconnue (`Audio/BSAudioSubsystem.cpp:1172-1178`). Recycleur : 1,6 m/s, donc −11 + 4 = −7 dB en marche. |
| S19 | **partiel** | Boucles et voix au repos coupées (`Audio/BSAudioSubsystem.cpp:1143-1148, 1204`). La scie du Grand Recycleur, jouée ailleurs, continue : voir ci-dessous. |
| S20 | **tenu** | `ApplyArenaReverb` appelé pour toute arène créée, une fois par carte (`Audio/BSAudioSubsystem.cpp:191-199`, garde `ReverbMapId`). |
| S21 | **tenu** | `KneeBandwidthDb = 0` sur le limiteur (`Audio/BSAudioSubsystem.cpp:1246`). |

Bilan : 8 tenus (dont S13 à mesurer), 2 partiels (S02, S19), aucun rouvert. Nouveaux : S22 à S29.

## Sons de combat : 6/10 (lu dans le code)
Trois boss parlent enfin dans la partie du joueur, et leurs chocs les plus lourds ont leur fracas au bon moment.
La Mère-Crachat perd encore quatre sons, dont l'impact de son attaque la plus fréquente et le verrou de son laser. Une charge du Contremaître part sans annonce sonore.

- [P2][certain] S23. Mère-Crachat : mortier, verrou et crachat muets — cinq crachats (huit en phase 2) tombent sans bruit ; le moment où le laser se fige, donc où il faut sortir du couloir, n'est pas dit à l'oreille. Preuve : `Bosses/BSCrapaud.cpp` n'appelle jamais `UBSAudioSubsystem` et n'a qu'un seul `BossImpact` (`:720`, le bond). Départ du mortier `:153-165`, chute `:314` (`BP_OnMortarSplash`, aucun abonné C++), verrou `:441-449`, fin de Gorgée `:644-645`. Godot : `mere_crachat.gd:140` (`explosion`), `:296-298` (`boss_impact_mere_crachat` à chaque chute, décalé de 45 ms par rang), `:354` (`bos_mere_crachat_lock`, priorité 1), `:465` (`explosion`).
  Correction de ma source : la relecture n° 2 disait le mortier muet « voulu ». C'est faux. Le `sound: ""` de `feedback.json` évite un doublon, car `_lob` joue déjà le son. Correction attendue : ces quatre appels. Critère de réussite : un impact par crachat, égrenés ; un son au verrou, à la position visée.
- [P2][certain] S24. Seconde charge du Contremaître sans annonce sonore — en phase 2, il se retourne contre le mur et repart 0,6 s plus tard sans prévenir l'oreille. Preuve : `Bosses/BSContremaitre.cpp:701-707` n'appelle que `BP_OnRamRetarget` ; l'état reste « Active », donc `PollBosses` (`Audio/BSAudioSubsystem.cpp`, passage en Windup) ne voit rien. Godot : `contremaitre.gd:599` rejoue `play_boss_telegraph`. Correction attendue : `Cue("boss.windup")` à cet endroit. Critère de réussite : deux annonces pour deux charges.
- [P2][certain] S19, reste. La scie du Grand Recycleur continue sur l'écran de défaite — sifflement sans fin et crépitements répétés, alors que le reste du boss s'est tu. Preuve : `Presentation/BSBossStage.cpp:326` appelle `TickSaws` à chaque image ; `TickWhine` (`Presentation/BSRecyclerShow.cpp:323-333`) ne coupe le son que si le boss est mort ou si `Power` vaut 0, or `Power` reste à 1 (`:301`). `Finish` fige le boss par `CustomTimeDilation` (`Match/BSMatchDirector.cpp:1136-1139`), sans effet sur ce sous-système. Les crépitements suivent (`BSRecyclerShow.cpp:492`). Correction attendue : appeler `Silence` et arrêter les crépitements quand `Feed->IsOver()`. Critère de réussite : silence complet du boss.
  Détail : pour les autres boss, le fondu dure environ 2,5 s réelles et non 1,5 s, car il suit le ralenti de fin (0,3 pendant 1,5 s, `BSMatchDirector.cpp:45-46`).
- [P2][certain] S25. Les secousses de boss s'additionnent au lieu d'être un plancher — la troisième onde de Fonte ou le troisième pilon secoue plus que le premier. Preuve : `Presentation/BSBossStage.cpp:690` garde bien le maximum dans une même image, donc la Presse, le mur et l'Astrarique ne sont pas doublés ; mais `:755` fait ensuite `Shake.Add`, qui ajoute au reste (`Public/Combat/BSFeedbackModels.h:49`). Godot : `boss_impact_fx.gd > _feel` appelle `raise_shake` (`hero_camera.gd:442`), qui monte au niveau voulu sans s'ajouter. Ce lot rend l'écart plus sensible en ajoutant trois ondes à 0,4. Correction attendue : plancher pour `HandleFelt`. Critère de réussite : trois pilons, trois secousses de même force.
- [P2][certain, hors réglage par défaut] S22. Animateur éteint, le boss ne joue plus son clip de mort — il reste figé dans sa dernière pose. Preuve : avec `bs.Anim.Animators 0`, `TickBossAnimator` met `bDeathPlayed` à vrai (`Presentation/BSModelPresenter.cpp:1210-1214`), puis `TickBoss`, appelé juste après (`:415-422`), voit ce même drapeau et ne lance pas « death » (`:670-677`). Régression de ce lot. Le joueur n'est pas touché ; la partie de secours de `unreal/tools/matin.ps1:205-207` l'est. Correction attendue : un drapeau séparé pour le son. Critère de réussite : mort visible et sonore avec le réglage à 0.
- [P3][certain] S28. Orbe renvoyée par le Fantassin ou Demain-9 : un seul son, aux pieds du héros — S05 n'a été corrigé que pour la Sévère. Preuve : `Audio/BSAudioSubsystem.cpp`, `HandleOrbsReflected` (position du héros, une fois quel que soit `Count`) ; `Hero/Demain9/BSDemain9Kit.cpp:855` et `Match/BSMatchHeroRig.cpp:585`. Godot : `projectile.gd:169`, à chaque orbe. Correction attendue : même traitement que la Sévère. Critère de réussite : deux orbes éloignées, deux sons.

Vérifié sans défaut :
- Son et coup : l'animateur passe après le jeu dans la même image ; le son d'attaque part avec la frappe, comme dans Godot.
- Boss mort : ondes vidées dans `Die`, aucun son d'attaque ensuite. Boss étourdi : attaque et zones annulées ; des ondes de Fonte déjà lancées continuent, comme dans Godot.
- Coût : l'animateur « pour le son » n'est créé qu'avec le réglage à 0, pour les boss seulement, sans pose calculée. Négligeable.

Ce qui est déjà bon : Astrarique sans doublon (`boss_own_sounds`) ; coup de talon silencieux comme prévu ; un seul fracas pour le choc au mur.

## Musique et ambiances : 6/10 (lu dans le code)
Écho posé dans tous les cas, présence des boss juste en marche, musique propre à la fin de partie.
La musique ne monte toujours pas en intensité (S08, ouvert) : c'est ce qui bloque la note.

- [P3][probable] S27. Le Parvis entend la forge — bruit de fond et écho de la Fonderie dans le hub. Preuve : `GoToHub` recharge la carte courante (`UI/Menus/BSMenuSubsystem.cpp:832`), par défaut `L_Fonderie`, où l'arène est posée ; `OnWorldBeginPlay` lance l'ambiance sans condition et l'écho dès qu'une arène est trouvée (`Audio/BSAudioSubsystem.cpp:167-171`). Le hub est à 2 km de là (`UI/Menus/BSMenuHubActor.cpp:20`). Godot : ambiance et écho coupés en quittant l'arène (`wave_manager.gd:206-207`), rien dans `hub.gd`. Correction attendue : ni ambiance ni écho d'arène sous `ABSMenuHubGameMode`. Critère de réussite : hub avec sa seule musique.

Vérifié sans défaut : en pause, les sons du monde et la présence se figent, la musique passe au filtre grave, l'interface reste audible.

Ce qui est déjà bon : pistes de fin jouées une fois ; fondu du boss final sans retour du thème de vague ; ambiances propres aux deux arènes.

## Interface et mixage : 7/10 (lu dans le code)
Alerte d'import juste, refus distinct, limiteur dur, plafond de voix relevé aux deux endroits.
Plafond atteint : rien n'a été entendu ni mesuré dans le moteur.

- [P3][certain] S26. Le refus en partie reste le son de validation, et le refus du menu est mal rangé — trois points :
  - En partie, un achat ou une interaction refusés jouent encore `hero_lock` (`Match/BSMatchDirector.cpp:135-138`), le son qui valide un héros et lance la partie (`UI/Menus/BSMenuHome.cpp:367, 431`). Chaque appui relance un fichier de 3 s, jusqu'à quatre superposés.
  - `ui.refuse` pointe vers `shield_block`, sur le bus Effets : le curseur Interface ne le règle pas, et Effets à 0 le rend muet. Il sort environ 4 dB plus fort que la validation (−24,5 contre −29 dB en moyenne ; niveaux mesurés sur les fichiers, plus réglages).
  - Toucher une carte trop tôt, ou relancer sans relance disponible, reste muet (`UI/BSOfferScreenWidget.cpp:133-139, 264-268`).
  Correction attendue : un événement de refus propre, bus Interface, court, avec un délai minimal, utilisé partout. Critère de réussite : même « non » au menu et en partie, réglé par le curseur Interface, sans empilement.
- [P3][certain] S29. La notice du son contredit le code — `Audio/README.md:97` dit encore « refus du menu → `hero_lock` ». Sans effet pour le joueur ; à corriger pour éviter un retour en arrière.

Foule de 60 ennemis, lecture du modèle de voix (`Audio/BSVoiceModel.cpp`) : la musique et la présence ne prennent pas de place dans les 48 voix du jeu. Les pas de boss (priorité 2, quatre au plus) peuvent couper un impact de priorité 3 ou 4 quand les 48 sont pleines, jamais une annonce. C'est la règle de Godot. Restent environ 10 voix de marge sous 64 : assez sur le papier, à mesurer.
Refus maintenu au clavier : la touche de validation ne se répète pas ; seul un appui répété relance le son.

Ce qui est déjà bon : annonces protégées dans le modèle et dans le moteur ; compresseur puis limiteur retirés à la fermeture ; sons d'interface audibles en pause.

## À regarder en premier sur le PC
1. Nombre de voix réelles en vague pleine avec boss (S13).
2. Mère-Crachat : aucun son au verrou du laser ni à la chute des crachats (S23).
3. Défaite contre le Grand Recycleur : scie encore audible (S19).
