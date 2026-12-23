# Relecture n° 2 des sons (commit c41ffce8, base c84fbae5)

Limite : lu dans le code, rien d'écouté ni compilé avec MSVC. Plafond 7. Parcours vérifié : partie complète, `ABSMatchGameMode`, réglages par défaut.

## Verdict par numéro

| N° | Verdict | Preuve |
|---|---|---|
| S01 | **rouvert** (certain, P1) | Le son dépend de l'animateur, éteint par défaut. Voir ci-dessous. |
| S02 | **rouvert** (certain, P1) | Pilon, saut, griffes et cubes sonnent. Presse, charge au mur, Fonte et bond de la Mère-Crachat restent muets. |
| S03 | **corrigé dans le code** | Boucles posées dès l'apparition (`BindActor` → `StartPresence`), hors animateur ; `TickPresence` gère pause, fondu de mort et voix au repos. La boucle est attachée au boss : elle part avec lui au changement de niveau. Restes : S18, S19. |
| S04 | **corrigé dans le code** | `BSMatchHeroRig.cpp`, `PlayImpact` : type « feu » de la Sévère (`BSSevereKit.cpp:8, 566`), « faille » de Demain-9 et de la Brèche. Écart admis par `Audio/README.md` : pas de couche sur les brûlures. |
| S05 | **rouvert** (certain, P3) | Le son part, mais aux pieds de la Sévère et non à l'orbe : `BSSevereKit.cpp:620` émet `Feet`, repris tel quel par `BSMatchHeroRig.cpp:490`. Deux orbes renvoyées à moins de 40 ms au même point ne font qu'un son (`dedup_ms`). Le critère était un `reflect` par orbe, à sa position. |
| S06 | **corrigé dans le code** | `import_audio.py` : toute boucle de `boss_soundscape`, dont `rec_scies_loop`, est importée en boucle. Sans effet tant que l'import n'est pas relancé sur le PC. |
| S09 | **corrigé dans le code** | `TickMusic` mémorise le boss final tombé et met ses couches à 0. Tempo des thèmes de boss à 0 : le fondu (1,5 s) part aussitôt, sans thème `arena_*` avant `victory`. |
| S10 | **corrigé dans le code** | `ApplyArenaReverb` part avec l'arène posée dans la carte. Restes : S20. |
| S12 | **corrigé dans le code** | Les deux effets sont ajoutés à la sortie dans l'ordre de Godot (compresseur puis limiteur) et retirés dans `Deinitialize` : pas d'empilement à la relance. Reste : S21. |
| S13 | **rouvert** (probable, P2) | Les télégraphes sont protégés (`bAlwaysPlay`), mais les 64 voix sont sans doute ramenées à 32. Voir ci-dessous. |
| S15 | **rouvert** (certain, P2) | Refus audible, mais c'est exactement le son de validation. Voir ci-dessous. |
| S17 | **rouvert** (certain, P2) | L'avertissement sort à chaque partie, même quand l'import est complet. Voir ci-dessous. |

Bilan : 6 corrigés (S03, S04, S06, S09, S10, S12), 6 rouverts (S01, S02, S05, S13, S15, S17).

## Compte des événements

Script : `compte.py` (script non conservé). Il repart des 267 lignes de la table de la relecture n° 1 (retrouvées : 155/12/75, plus 9 replis, 14 hors mode, 2 orphelins), lit la valeur par défaut de l'animateur et les appels à `BossImpact`, puis applique les nouveaux branchements, relus à la main.

| État | Joués | Partiels | Muets |
|---|---|---|---|
| Relecture n° 1 | 155 | 12 | 75 |
| Maintenant, réglage par défaut (`bs.Anim.Animators` = 0) | **169** | **4** | **69** |
| Maintenant, avec `bs.Anim.Animators 1` | 219 | 3 | 20 |

La troisième ligne est un maximum : elle suppose que chaque clip de boss est importé. Replis, hors mode et orphelins ne bougent pas. L'écart entre les deux dernières lignes est S01 : 50 événements `bos_*` (49 muets, 1 partiel).
« Joué » veut dire « au moins un appel » : `boss_impact_grand_recycleur` compte comme joué alors que la Presse et la Fonte ne le demandent pas.

## Sons de combat : 5/10 (lu dans le code)
Présence, voix au repos, couche de feu et une partie des chocs sont de vrais gains, joués par défaut.
Mais dans la partie que lance le joueur, trois boss attaquent, marchent, changent de phase et meurent toujours sans leur son, et leurs coups les plus lourds restent muets.

- [P1][certain] S01, sons d'animation des boss jamais joués en partie complète — le pilon, la presse ou le jet part sans son d'attaque ; pas, étourdissement, phase et mort propres muets aussi. Preuve : `BSModelPresenter.cpp:34-35` met `bs.Anim.Animators` à 0 ; `:278` ne crée l'animateur que si ce réglage ou `bUseAnimators` est vrai ; `bUseAnimators` vaut faux (`BSModelPresenter.h:47`) et n'est mis à vrai nulle part, `BSMatchBosses.cpp` compris ; ni `Config/` ni le mode de jeu n'y touchent. `TickComponent` prend donc `TickBoss`, qui n'émet aucun signal, et `BossAnimCue` n'est appelé que dans `TickBossAnimator` (`:1113-1115`). Même effet pour `bos_astrarique_hit`. Piège : `unreal/tools/matin.ps1:216` lance la partie de contrôle avec `bs.Anim.Animators=1`, donc le contrôle du matin entendra ce que le joueur n'entend pas. Godot : `boss_model.gd:377, 392`, toujours actif. Correction attendue : émettre ces sons aussi quand l'animateur est éteint (depuis l'état du boss), ou activer l'animateur pour les boss après contrôle visuel. Critère de réussite : sans aucun réglage de console, chaque attaque, pas, phase et mort des trois boss demande son événement une fois.
- [P1][certain] S02, les chocs les plus lourds restent muets — la plaque du Recycleur s'abat (45 dégâts), le Contremaître s'écrase contre le mur, trois ondes de Fonte partent, la Mère-Crachat retombe : pas de fracas. Preuve :
  - Presse : `BSRecycleur.cpp:458` → `PressSlam` (`BSVfxWorld.cpp:490`), qui ne joue rien. Godot : `grand_recycleur.gd:119` → `boss_impact_fx.gd`, `rect` → `_feel`.
  - Charge au mur : `BSContremaitre.cpp:693-695` appelle `RamCrash` (sans son) et `BP_OnImpact("ram_crash")`, sans `BossImpact`. Godot : `contremaitre.gd:589`.
  - Fonte : `Shockwave` (`BSVfxWorld.cpp:422`) ne joue rien. Godot : `boss_base.gd:398-399` joue le ressenti `meltdown_wave` au départ de chaque onde.
  - Bond : `BSCrapaud.cpp:250, 718` n'appelle que `BP_OnHopLanded` ; aucun appel à `BossImpact` dans ce fichier, donc `boss_impact_mere_crachat` ne joue jamais. Godot : `mere_crachat.gd:199`.
  Le mortier muet, lui, est voulu (`sound: ""` dans `feedback.json`). La secousse de ces attaques, réglée dans `boss_impacts.attacks`, passe par le même appel : à vérifier en même temps. Correction attendue : jouer le son de la signature dans ces quatre cas. Critère de réussite : un fracas par Presse, par choc au mur, par onde de Fonte et par bond.
  Précision sur la relecture n° 1 : `boss_fonte_vague` n'est pas joué par Godot non plus. `_feel` prend la signature du boss (« ferraille »), pas celle de l'onde ; le son attendu à parité est `boss_impact_grand_recycleur`.
- [P3][certain] S18. La présence monte trop peu en marche — la chaîne et le moteur se distinguent moins quand le boss avance. Preuve : le boss est créé en différé (`BSMatchDirector.cpp:864`) ; sa vitesse n'est lue qu'à `BeginPlay` (`BSBossBase.cpp:64`), or `StartPresence` (`BSAudioSubsystem.cpp:1038`) s'exécute à la création et retombe sur 4 m/s. Vitesses réelles : 1,6 (Recycleur), 2,4 (Mère-Crachat), 2,8 (Contremaître, Astrarique). Le Recycleur gagne au plus 1,6 dB au lieu de 4, le Contremaître 7 au lieu de 10. L'ordre création puis `BeginPlay` vient de ma connaissance du moteur. Godot : `boss_soundscape.gd`, `move_speed` lue à chaque image. Correction attendue : lire la vitesse dans `TickPresence`. Critère de réussite : Recycleur à −7 dB en marche avant atténuation.
- [P3][probable] S19. Le boss continue de gronder et de crier sur l'écran de défaite — preuve : `Finish` fige le boss (`CustomTimeDilation = 0`) sans le tuer, l'écran de fin ne met pas en pause (`BSMenuSubsystem.cpp`, `Push`), donc `TickPresence` continue ; si le boss est figé en Choisir ou Se replacer, une voix part toutes les 4 à 11 s. Comportement de Godot non établi ici. Correction attendue : fondu de la présence en phase Défaite. Critère de réussite : silence du boss 1,5 s après l'écran.
- [P3][certain] S05, renvoi d'orbe joué au mauvais endroit — voir le tableau. Godot : `projectile.gd:169`. Correction attendue : position de `Info.TargetActor`. Critère de réussite : deux orbes renvoyées à 3 m l'une de l'autre font deux sons, chacun à sa place.

Ce qui est déjà bon : pas de doublon trouvé avec l'Astrarique ni avec les arrivées (`boss_own_sounds`, `intro` écartée) ; coup de talon du Contremaître et mortier silencieux comme prévu ; trois touches sonores au plus par image.

## Musique et ambiances : 6/10 (lu dans le code)
Le retour du thème de vague à la victoire est réglé et les deux arènes ont chacune leur écho.
La musique ne monte toujours pas en intensité (S08, non traité et annoncé comme tel).

- [P3][certain] S20. Pas d'écho si la Fonderie est posée dans une carte sans arène — preuve : `MapId` vaut déjà « fonderie » au départ (`BSAudioSubsystem.h`), et `HandleActorSpawned` (`BSAudioSubsystem.cpp:191`) n'appelle `ApplyArenaReverb` que si `Stage.MapId != MapId`. Sans effet sur `L_Fonderie`, où l'arène est posée (`build_fonderie.py`). Correction attendue : appliquer l'écho à toute arène créée. Critère de réussite : écho présent dans une carte vide où le jeu pose la Fonderie.

Ce qui est déjà bon : fondu du boss final mémorisé même si le corps disparaît ; un boss intermédiaire rend bien la main au thème des vagues ; réverbération retirée quand on quitte le niveau.

## Interface et mixage : 6/10 (lu dans le code)
Le compresseur et le limiteur sont bien branchés sur la sortie, les télégraphes sont protégés.
Mais l'alerte d'import est fausse à chaque partie, le refus se confond avec la validation, et le plafond de voix n'est sans doute pas relevé.

- [P2][certain] S17, fausse alerte à chaque lancement — le journal annonce des sons absents même quand tout est importé ; l'alerte ne dit donc plus rien. Preuve (`BSAudioSubsystem.cpp:161-166, 839, 1229`) : `EnsureTheme` essaie d'abord les couches `<thème>_0`, `_1`, `_2` par `SoundFor`, qui range chaque échec dans `Sounds` ; `ReportMissingSounds` compte tous ces vides. Aucun fichier de couche n'existe dans `assets/audio/music/`. Quatre thèmes chargés avant le bilan (`arena`, `hub`, `victory`, `defeat`) donnent 12 faux manques, puis trois avertissements de plus pour chaque thème d'arène ou de boss ouvert ensuite. Correction attendue : ne pas compter les couches facultatives quand la piste unique existe. Critère de réussite : aucun avertissement après un import complet, total exact si on retire un fichier.
- [P2][certain] S15, « non » et « oui » ont le même son — appuyer sur un héros verrouillé joue le son d'un héros validé. Preuve : `BSMenuSubsystem.cpp:799` et `:802` donnent tous deux `hero_lock` ; `BSMenuHome.cpp:363` (refus) et `:367` (validation) répondent au même bouton. Le retour reste sur `skill_hover` à −24 dB. Godot : `lobby_select_screen.gd:390` réserve `hero_lock` à la validation. Correction attendue : un son de refus distinct. Critère de réussite : refus et validation reconnus les yeux fermés.
- [P2][probable] S13, le plafond de voix reste sans doute à 32 — des coups et des morts peuvent être coupés dans la foule avec la musique et la présence du boss. Preuve : `DefaultEngine.ini` règle `AudioMaxChannels=64` pour Windows seulement ; d'après la documentation d'Epic, le moteur retient la plus petite valeur entre ce réglage et celui de la qualité audio globale. Le projet ne règle pas la qualité audio ; sa valeur par défaut est 32 de mémoire, non confirmée. `EnginePriority` n'est appelée que par les tests : la priorité P2 à P4 n'existe qu'après un nouvel import. Correction attendue : régler aussi `[/Script/Engine.AudioSettings]` à 64 et relever la valeur sur le PC. Critère de réussite : plus de 32 voix actives mesurées en vague pleine. Source : https://dev.epicgames.com/documentation/en-us/unreal-engine/windows-settings-in-the-unreal-engine-project-settings
- [P3][probable] S21. Genou du limiteur oublié — preuve : `ApplyMasterDynamics` met `KneeBandwidthDb = 0` au compresseur, pas au limiteur, qui garde 10 dB par défaut (documentation Epic 5.0). Un limiteur à genou large près de 0 dB peut réduire de travers les crêtes. Effet rare, car le compresseur passe avant. Godot : limiteur dur. Correction attendue : genou à 0 sur les deux. Critère de réussite : crête à −0,3 dBFS sans pompage.

Source du genou : https://docs.unrealengine.com/5.0/en-US/PythonAPI/class/SubmixEffectDynamicsProcessorSettings.html

Ce qui est déjà bon : effets de sortie retirés à la fermeture du niveau ; sons d'interface sans écho ; plancher et protection des télégraphes.

## API audio à confirmer à la compilation
Aucune signature ne me paraît fausse, de mémoire et d'après la documentation 5.0 pour le processeur de dynamique ; je n'ai pas pu vérifier la version 5.9. À surveiller en premier : `AddMasterSubmixEffect` et `RemoveMasterSubmixEffect` (nom « Master », possible remplacement par « Main »), `USoundWave::Duration` lu directement. Relancer `Play` juste après `SpawnSoundAtLocation` redémarre le son : pas de doublon attendu, à écouter.
