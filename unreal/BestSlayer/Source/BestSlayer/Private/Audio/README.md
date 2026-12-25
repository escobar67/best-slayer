# Audio/ : sons et musique (portage de audio_service.gd et music_service.gd)

## Où sont les données

| Donnée | Fichier | Qui l'écrit |
|---|---|---|
| Sons (événements, bus, voix, musique) | `assets/data/audio.json` | jeu Godot, source unique |
| Sons d'attaque d'un héros | `assets/data/heroes/<id>.json > sfx` | jeu Godot |
| Déclencheurs Unreal → sons | `unreal/BestSlayer/Data/audio_cues.json` | fils Unreal |
| Assets | `/Game/BestSlayer/Audio/{sfx,music}/<nom>` | `unreal/tools/import_audio.py` |

## Format d'`audio_cues.json`

```json
"cues": { "<déclencheur>": "<valeur>" }
```

Valeur :
- `"petard_explosion"` : un événement d'`audio.json` ;
- `"hit+crit"` : plusieurs événements joués ensemble ;
- `"@sfx:dash|dash"` : son `dash` du héros (`heroes/<id>.json > sfx`), sinon l'événement `dash` ;
- `"@telegraph"` : préparation du type (`enemy_telegraphs` / `boss_telegraphs`) et sa voix ;
- `"@telegraph_only"` : préparation seule (tics de mèche) ;
- `"@vocal"`, `"@death"`, `"@shot"`, `"@read_dodge"` : tables du même nom d'`audio.json`.

Un déclencheur absent de la table qui porte le nom d'un événement d'`audio.json` joue cet événement.
Une règle `@` inconnue est une erreur de chargement (journal).

**Ajouter un héros ou un boss** : ses sons vont dans `audio.json` (+ `heroes/<id>.json > sfx`,
`boss_telegraphs`, `boss_vocals`) ; le code ne change pas. Une ligne dans `audio_cues.json` seulement pour
un déclencheur nouveau, puis une ligne de code là où il se produit :

```cpp
#include "Audio/BSAudioSubsystem.h"
UBSAudioSubsystem::Cue(this, TEXT("<déclencheur>"), <position>, TEXT("<type ou id>"));
```

`Who` = id d'ennemi, de boss ou de héros (sert aux règles `@`). Position omise (`bHasPosition = false`) : son
non spatialisé (interface).

## Déjà branché sans toucher au jeu (délégués existants)

Coups du héros (balayage, tourbillon, finisher, estoc, dash, plongeon), impact + critique, blessure ou esquive
lue, mort du héros, orbes renvoyées, préparation et mort des ennemis, tir du Tireur (départ de l'orbe),
préparation, apparition et mort des boss, début de vague et de partie, fin de partie (musique).

## À brancher : une ligne par propriétaire (commit séparé, autorisé après l'extinction du PC)

Chaque ligne s'ajoute juste après l'appel Blueprint cité (le Blueprint reste appelé).

| Fichier (appel existant) | Ligne à ajouter | Godot |
|---|---|---|
| `Private/Enemies/BSEnemyTypes.cpp` ~105, `ABSPetard::OnIntent` après `BP_OnFuseTick(...)` | `UBSAudioSubsystem::Cue(this, TEXT("enemy.fuse_tick"), GetActorLocation(), EnemyId.ToString());` | petard.gd:57 |
| `Private/Enemies/BSEnemyTypes.cpp` ~151, après `BP_OnExplode(At, ...)` | `UBSAudioSubsystem::Cue(this, TEXT("petard.explode"), At, EnemyId.ToString());` | petard.gd:79 |
| `Private/Enemies/BSEnemyTypes.cpp` ~66, `ABSTank` après `BP_OnSlam()` | `UBSAudioSubsystem::Cue(this, TEXT("tank.slam"), GetActorLocation(), EnemyId.ToString());` | tank.gd:151 |
| `Private/Enemies/BSEnemyTypes.cpp` ~75, après `BP_OnShieldBlock(From)` | `UBSAudioSubsystem::Cue(this, TEXT("tank.shield_block"), GetActorLocation(), EnemyId.ToString());` | tank.gd:167 |
| `Private/Bosses/BSContremaitre.cpp` ~322, `SetHookStep` : si `Step == EBSHookStep::Anchored` | `UBSAudioSubsystem::Cue(this, TEXT("contremaitre.hook_planted"), HookPoint, TEXT("contremaitre"), true);` | contremaitre.gd:271 |
| `Private/Bosses/BSContremaitre.cpp` ~605, après `BP_OnRamStart(RamDir)` | `UBSAudioSubsystem::Cue(this, TEXT("contremaitre.ram_start"), GetActorLocation(), TEXT("contremaitre"), true);` | contremaitre.gd:544 |
| `Private/Bosses/BSContremaitre.cpp` ~732, après `BP_OnLeapWhistle(LeapTo)` | `UBSAudioSubsystem::Cue(this, TEXT("contremaitre.leap_whistle"), LeapTo + FVector(0, 0, 600), TEXT("contremaitre"), true);` | contremaitre.gd:653 |
| `Private/UI/BSOfferScreenWidget.cpp` ~255, après `BP_OnOfferShown(...)` | `UBSAudioSubsystem::Cue(this, TEXT("ui.offer_open"), FVector::ZeroVector, FString(), false, false);` (le son de chaque rareté vient de la carte elle-même) | levelup_ui.gd:815, 954 |
| `Private/UI/BSOfferScreenWidget.cpp` ~202 et ~432, après `BP_OnSelectionMoved(...)` | `UBSAudioSubsystem::Cue(this, TEXT("ui.card_hover"), FVector::ZeroVector, FString(), false, false);` | levelup_ui.gd:579 |
| `Private/UI/BSOfferScreenWidget.cpp` ~233, après `BP_OnCardChosen(...)` | `UBSAudioSubsystem::Cue(this, TEXT("ui.card_pick"), FVector::ZeroVector, FString(), false, false);` | levelup_ui.gd:1058 |

Pas encore de système dans Unreal (lignes à poser quand il existera) : choc contre un mur (`enemy.wall_slam`,
enemy_base.gd:978), gemme d'expérience (`pickup.gem`, xp_gem.gd:67), montée de niveau (`hero.level_up`),
arrivée du Contremaître par la porte (BSBossArrival joue `bos_contremaitre_intro` et `bos_contremaitre_step` lui-même).
`match.gate_announce` n'est joué qu'en PvP dans Godot.

## Écarts connus (non tranchés, signalés)

- GDD R3 : coupe la voix « la plus ancienne ou la plus lointaine » ; le code Godot (et ce portage) coupe la plus ancienne.
- GDD R4 : volume ±2 dB ; le code applique ±1 dB (`volume_variation_db / 2`). Hauteur : GDD ±5 %, données 0,04 + `pitch_var`.
- GDD R1 : pas de bus Ambiance ; le code en a un (Ambiance → Effets).
- Non portés : musique privée (`_local`), boucle de PV bas (aucun son de battement dans les données publiques).
- Couche du type de dégât (S04) : jouée aux coups du héros seulement ; Godot (`_on_damage_taken`) la joue aussi
  pour les brûlures et dégâts sur la durée. À brancher sur l'événement de dégât générique quand il existera.
- Fracas des chocs au sol : joué par `ABSVfxWorld::BossImpact` (il connaît le son de chaque attaque) ; sans monde
  d'effets (`bs.Vfx.World 0`), pas de fracas.
- Ambiance : jouée en 2D, donc sans réverbération (Godot : bus Ambiance → Effets → réverbération).
- Réverbération d'arène : envoi fixe de 0,5 sur les sons spatialisés (`PanOnly`, pas de courbe par distance) ; Freeverb de Godot traduit en `UReverbEffect` par `FBSReverbParams::From` (correspondance
  approchée, à écouter sur le PC).

## Contrôle AAA du 2026-12-22 (`production/qa/unreal-aaa-2026-12-22/7-sons.md`)

- S01 : signaux de l'animateur de boss → `UBSAudioSubsystem::BossAnimCue` (`BSModelPresenter.cpp`). Sauf les boss de
  `boss_own_sounds` (Astrarique) et les clips de `boss_clips_played_elsewhere` (intro, jouée par l'arrivée).
- S02 : chocs des boss → `UBSAudioSubsystem::BossSound` (`BSVfxWorld.cpp > BossImpact`), son de l'attaque sinon signature.
- S03 : boucles de présence (`audio.json > boss_soundscape`) collées au boss : niveau selon la vitesse, hauteur selon les
  rouages, voix au repos (Choisir, Se replacer) ; fondu de 1,5 s à la mort. Sauf `presence_loops_played_elsewhere`
  (scies du Recycleur, déjà jouées par `BSRecyclerShow`).
- S04 : son du type de dégât (`damage_type_events`) au coup (`BSMatchHeroRig.cpp`). S05 : renvoi de projectile (`hero.reflect`).
- S06 : `import_audio.py` importe les boucles de présence en boucle. S13 : priorité moteur par son (P1 → 4 … P4 → 1,
  musique 5) et `AudioMaxChannels=64` (Windows).
- S09 : à la chute du boss final, le thème du boss s'éteint au lieu de relancer celui des vagues.
- S10, S17 : sons manquants signalés une fois au journal (`ReportMissingSounds`), puis chaque nouveau manque.
- S12 : compresseur (−6 dB, 2:1 depuis le 2026-12-24) et limiteur (−0,3 dB) sur la sortie, comme `default_bus_layout.tres`.
- S15 : refus du menu → `ui.refuse` (son propre depuis le contrôle n° 3, voir plus bas).
- Non faits : S07 (kit du Fantassin pas encore en partie). S08 : voir « Musique propre à Unreal ».
- Faits le 2026-12-24 : S11 (`UBSAudioSubsystem::Hum`, boucle `portal_hum` collée au repère de la Faille, chez l'invité et au
  tutoriel aussi), S14 (survol, `ue_offer_open_1` ; choisir garde `card_pick_1.wav`), S16 (`low_health`, battement
  propre à Unreal, rythme de `FBSAudioRules::LowHealthBeat`). À écouter sur le PC.

## Contrôle AAA n° 3 du 2026-12-23 (`/mnt/project-files/unreal/controle-aaa-tour2/17-sons.md`)

- Sons propres à Unreal : `unreal/BestSlayer/Audio/sfx/ue_*.wav`, faits par `unreal/tools/derive_sounds.sh` (dérivés de
  la banque Godot, jamais modifiée, ou synthétisés). Leurs événements : `audio_cues.json > audio_overlay` (même format
  qu'`audio.json` ; un événement de même nom remplace l'original, les tables `enemy_*` s'ajoutent), lus par
  `FBSAudioDataLoader::LoadOverlay`. `import_audio.py` les importe dans `/Game/BestSlayer/Audio/sfx/`.
- S26 : refus = `ui_refuse` (bus Interface, 0,3 s, `min_interval_s` 0,25) partout : menus, refus en partie
  (`ABSMatchDirector::Refuse`), cartes verrouillées et relance refusée (`BSOfferScreenWidget.cpp`), entraînement
  (`BSTrainingController.cpp`). Si `BP_OnChoiceRefused` joue déjà un son dans le Blueprint, le retirer.
- Fichiers de `derive_sounds.sh` : attaque des annonces < 30 ms, fins à zéro, crête réglée en deux passes.
- E27 : Soigneur : annonce = gorge humide qui monte sur une inspiration (P2, sans atténuation : il n'attaque pas),
  soin = expiration chantée qui retombe sur un battement de cœur (300 Hz-3 kHz, lisible) ; annonce sous toutes les annonces d'attaque ;
  voix (créature douce), coups (plainte + gelée) et mort tirés de prises CC0 d'OpenGameArt jamais employées par la
  banque Godot. Volant : cri d'oiseau-machine CC0 (« Angry Robot Bird ») sur un souffle d'air (P1, atténuation en combat
  de boss), voix, coups et mort d'insecte CC0. Prises et crédits : `unreal/BestSlayer/Audio/sources/cc0/README.md`.
  Piqué et impact du Volant aussi (`volant_pique`, `volant_impact` : plus le dash du héros ni `breche_plunge`) ;
  joués par ABSVolant (volant.dive, volant.land). 2 variantes par annonce, sonie réglée en 2 passes, fondu de 3 ms à chaque attaque.
  À écouter sur le PC.
- Voix volée par le plafond de voix : fondu de 25 ms (`StopVoice`), plus de coupure franche.
- S23 : Mère-Crachat : départ et chutes des obus du mortier (décalées comme les impacts), verrouillage du laser,
  crachat de la gorgée (`mere_crachat.*`). Obus suivants de la salve : `mortar_land_quiet` (−18 dB, sans compression). `UBSAudioSubsystem::CueAfter` joue un repère après un délai.
- S24 : 2e charge du Contremaître → `boss.windup`. S19 : les scies du Recycleur se taisent à la fin de la partie.
- S25 : les secousses des boss prennent le maximum de l'image (plus d'addition). S22 : la mort du boss en mode
  « son seul » a son propre verrou (`bSoundDeathPlayed`).
- S27, S42 : au menu (`ABSMenuHubGameMode`) et au tutoriel (`ABSTutorialGameMode`), ni ambiance ni réverbération de la carte.
- S28 : le son de renvoi est joué par chaque orbe, à sa place (`ABSEnemyProjectile::ReceiveHeroHit`, `projectile.gd:169`) ;
  plus de son groupé aux pieds du héros (Fantassin, Demain-9, Sévère).

## Contrôle AAA n° 4 du 2026-12-23 (`/mnt/project-files/unreal/controle-aaa-tour2/24-sons.md`)

- S32 : secousses des boss au plancher (`ABSVfxWorld::OnBossFeltShake`), celles des ennemis et objets s'additionnent
  (`OnFeltShake`), comme `raise_shake` / `add_shake` de Godot.
- S30 : verrou du laser = `mere_crachat_lock` (prise du jeu + déclic et tintement aigus, P1). S31 : obus suivants de la
  salve = attaques courtes et claires (`ue_mc_mortar_quiet_*`). Les sons des chutes, du verrou et de la gorgée viennent
  de `BSCrapaud` seul (ABSAaaWorld::Toad ne les joue plus ; il joue encore `imp_mere_crachat` à l'œuf brisé). Départ du
  laser : seulement `bos_mere_crachat_attack_jet`, comme Godot.
- Renvoi : `reflect` remplacé par 3 prises (`ue_reflect_*`) avec variation de hauteur, pour les rafales de renvois.
- S34 : voix et mort du Soigneur remontées dans le médium. S35 : relance demandée pendant le verrou des cartes → refus.
  S36 : plus aucun fichier écrêté. S37 : soin sous les annonces d'attaque.

## Musique propre à Unreal (audit du 2026-12-24 : S3, S4, S18)

- **Fichiers** : `unreal/BestSlayer/Audio/music/<thème>_{0,1,2}.ogg`, faits par `unreal/tools/music/construire.py` (instruments :
  `banc.py` ; motif et formes courtes : `motif.py` ; boucles et couches : `couches.py`). Contrôle : `controle.py`, à relancer après
  chaque rendu. Crédits : `unreal/BestSlayer/Audio/music/CREDITS.md`.
- **Couches** : 0 = le morceau sans ses coups, aigu compris ; 1 = sa batterie, plus enclumes, tambours de frein, cliquets et archets
  graves ; 2 = orgue à vapeur, cordes, cuivres, et le motif là où l'harmonie l'accepte. La couche 2 porte aussi la
  relève : ce qui mène le pont d'un boss quand la mêlée monte. Les trois ensemble : -14 LUFS pour tous les thèmes, crête sous 0 dB.
- **Boucles** : le fichier part sur un premier temps et dure un nombre entier de mesures ; toute la piste boucle (pas de point de
  boucle à régler dans l'éditeur). La queue du morceau résonne par-dessus la reprise.
- **Tours** : un thème à plusieurs tours change de scène (`couches.py > SCENES`) : forge sans batterie, pont, archets serrés,
  et ses phrases changent d'ordre (`turn_orders`). Le pont suit le combat : en première phase il respire ; quand la mêlée monte
  (`boss_melee`), la relève y joue sa propre forge et ses cuivres. Rien ne saute dans la lecture, le calage tient.
- **Dernière phase** : le thème passe la main, sur la barre, à `boss_<id>_final` (`music_score > finale`, motif `mus_finale_<id>`) joué seul,
  trois à six temps avant). Il ne revient
  pas si le boss se soigne et sonne jusqu'à sa chute. Contremaître : cadence montée d'un ton, enclume doublée. Recycleur : son thème broyé
  en croches, un demi-ton plus haut. Mère-Crachat : la bande ralentit, le cœur bat double. Astrarique : le ciel à l'envers, cloches à trois
  contre quatre. Table absente ou fichier non importé : le thème continue, comme avant.
- **Fin** : une piste sans boucle joue une fois ; elle ne repart que si un autre thème est passé entre-temps (`bDone`).
- **Les baisses ne s'ajoutent pas** : filtre de vie basse fermé, une annonce ne creuse plus que `push_share`, et la
  musique perd `music_db` pour laisser le grave au battement du cœur ; au calme, les couches
  `prep` / `break` suffisent (`calm_music_db` ne vaut que pour une piste seule) ; en pause, un thème en couches ne prend pas de
  passe-bas ; les motifs ne creusent rien. Mesure d'une minute de boss : `python3 unreal/tools/music/minute_boss.py`.
- **Accords** : `chords_of` ôte les harmoniques puis choisit une triade par demi-mesure ; aucune voix ajoutée n'en frotte une autre d'un demi-ton.
  Les notes écrites sont dans `partitions.json`, relues par le contrôle.
- **Horloge** : `FBSMusicClock` lit le temps réel du monde ; l'arrêt sur image et le ralenti ne touchent pas la musique.
- **Réglages** : `audio_cues.json > audio_overlay > music_score` (couches par moment, tempo, tonique, gains, durée des motifs).
- **Moments** (`FBSMusicScenes`, sans moteur) : arrivée d'un boss = musique coupée, motif `mus_boss_<id>` seul, puis son thème sur
  son premier temps ; nouvelle phase = batterie coupée sous `mus_phase_<id>`, retour sur la barre ; pause des cartes = la batterie
  s'arrête et le morceau reste clair (plus de passe-bas) ; fin de partie = coupe nette, `bs_victoire`, `bs_defaite` ou `bs_egalite`.
- **Ultime prêt** : `UBSAudioSubsystem::UltimateReady` joue `mus_ultime_<tonique>` dans le ton du thème, sur la croche suivante.
- **Ajouter un thème** : la piste dans `assets/audio/music` ou `Audio/music`, une ligne dans `couches.py > THEMES`, puis tempo et
  tonique dans `music_score`. Un nouveau boss : aussi `motif.py > BOSS`, `boss_hold_s` et ses événements ; sa dernière phase :
  `couches.py > THEMES` (`<thème>_final`), `prepare`, `write_finale`, `motif.py > FINALES`, puis tempo, tonique, gain et `finale` dans `music_score`.

## Audit du 2026-12-24 (`audits/exterieur-2026-12-24/4-son.md`) : le corps, le danger, les lieux

- Règles pures : `BSWorldSoundRules` (tests `BestSlayer.Audio.Corps/Danger/Lieux/Mixage`). Branchement :
  `UBSWorldSoundSubsystem`, qui observe et ne touche à rien ; l'invité en coop entend donc la même chose sans message réseau.
- Corps (S2) : le pas tombe quand le pied se pose (os `LeftFoot` / `RightFoot`), sinon tous les `stride_m`. Son = sol de la
  carte × poids du corps, plus la tenue du héros. Sévère flotte : pas de pas, sa robe seulement. Table : `bodies`.
- Voix sans mots (S1) : `voix_<héros>_<moment>`, une seule bouche par héros (`mouth`) : la douleur coupe l'effort, jamais
  l'inverse. `voices > on` : false les éteint toutes ; la mort s'entend quand même (`mort_corps_<héros>`, bus Effets). Un
  seul acteur par héros : fiches dans `voices > casting`, tenues par `check_sounds.py`. Souffles : 10 à 15 par minute.
- Compétence prête (S10) : un grain. Il ne se perd jamais : plus bas (`ready > soft_db`) si le joueur enchaîne (`quiet_s`) ou
  s'il vient de sonner (`gap_s`). `min_s` reste sous la plus courte recharge de `assets/data/heroes/*.json` (test).
- Blessure : trois tailles selon la vie vraiment perdue. En coop, l'hôte l'envoie : `UBSMatchHeroRig::SoundHurt` (moi) et
  `BSNetMateFx::Hurt` (l'allié). Le coup rejoué chez l'invité ne sonne pas lui-même (`bHurtSoundElsewhere`).
- Attaque de boss (S7) : `bos_<boss>_windup_<attaque>` + courte signature `telegraph_court_<boss>`. **Attaque sans geste
  dédié : le jeu joue la longue annonce `telegraph_<boss>`** ; rien à déclarer. Un ennemi nouveau frappe avec `ennemi_frappe`
  (`enemy_strikes > *`). `check_sounds.py` liste les attaques qui attendent leur son.
- Raté de peu (S9) : `near_miss`. Frappe : l'ennemi est suivi tant qu'il frappe ; il faut qu'il soit passé à moins de
  `reach_m` et que rien n'ait touché. Tir : il faut qu'il soit passé et vole encore (`CanReceiveHeroHit`), donc ni éclaté sur
  moi, ni sur un mur, ni renvoyé. Un ennemi nouveau se déclare dans `reach_m`.
- Lieux (S13) : `places > maps > <carte>`, repère des fiches d'arène. Sans `every_s` : boucle placée. Avec : événement rare.
  Entre les vagues le fond monte (`calm_lift_db`) et la musique descend (`calm_music_db`).
- Mixage (S14) : la musique s'écarte devant P1 et P2 par une enveloppe (`music_push`), pas par la chaîne latérale du
  moteur : `FSubmixEffectDynamicsProcessorSettings` sait le faire, mais il faut un asset de submix pour la musique, qu'on
  ne peut pas créer sans l'éditeur. Compresseur général calmé (`master`) : −6 dB, 2:1.
  `budget_db_s` : une annonce seule a ses 6 dB, un combat de boss ne prend qu'environ 0,7 dB de moyenne (calcul). Les coups de
  boss ne creusent plus rien : leur annonce l'a déjà fait. L'ancien `DuckDb` du modèle ne sert que si `music_push` est éteint.
  Vie basse (S19) : `low_life_filter`.
- Contrôle : `python3 unreal/tools/check_sounds.py --mesures`. Refaire les sons : `derive_world_sounds.py`.

## Audit final du 2026-12-25 (`audits/final-2026-12-25/3-son.md`) : le danger se détache de la mêlée

- Règles pures : `BSDangerMix` (tests `BestSlayer.Audio.Premier.*`), réglages `fx_push`, `danger`, `night`. Tout se déduit de la
  place des sons et du héros local : hôte et invité ont chacun leur premier plan, sans message réseau.
- Premier plan (I3) : une annonce dont la zone couvre le héros (`danger > reach_m`, Élite et attaque tardive comprises) n'est jamais
  baissée, un boss non plus. Parmi celles qui ne peuvent pas le toucher, trois gardent leur force, le reste perd 3 dB. Nouvelle
  attaque ou portée plus longue : monter `reach_m`, `check_melee_mix.py` échoue sinon.
- Un registre par ennemi : Tireur 600 à 1600 Hz, mèche 1 à 2,7 kHz, Glaneur 0,8 à 1,3 kHz puis 1,9 kHz, Faucheur 1,3 à 3,5 kHz, Arpenteur 4 à 9 kHz, trois ou quatre raies
  franches chacun ; le plus fréquent (Faucheur) reste sous 4 kHz : trop aigu, il fatigue ; deux prises de suite d'un même ennemi sont à une tierce. Un nouvel ennemi prend une place libre.
- Retrait (B1) : une annonce qui couvre le héros écarte le reste, l'impact et le finisher du héros de 3 dB seulement. `punch_ms` : un
  coup garde son claquement entier. `budget_s` : la mêlée ne peut pas le tenir en permanence ; un boss, si.
- Foule : de `crowd_from` à `crowd_full` sons en cours, le secondaire (pas, morts, cris) naît plus bas, sauf les `crowd_near` sons les
  plus proches du héros. Annonces et événements nommés dans `fx_push > events` gardent leur niveau.
- Le joueur ne s'efface pas : tout son lancé par le héros de cet écran échappe à la foule et ne s'écarte pas de plus de `mine_db`.
  Jugé à la source (`FBSVoiceScope`, ouvert par `FAside`), jamais par une liste de noms : un nouveau son de héros n'a rien à
  déclarer. Un son lancé par un ennemi ou une matière touchée ouvre `FAside(..., false)`.
- Une annonce nouvelle s'appelle `telegraph_*` ou `bos_<boss>_windup_*`, priorité 1, ou se déclare dans `danger > also` ; elle
  s'ouvre à 6 dB au plus de son maximum dans ses 200 premières ms (`EDGE` dans `derive_world_sounds.py`, contrôlé).
- Pas des ennemis (I4) : `bodies > foes_max` plus proches ; `seen_db` de moins devant la caméra que dans le dos.
- Contrôles : `check_sounds.py` (fichiers), `check_melee_mix.py` (8, 15, 30 ennemis, mêlée serrée, boss : toute menace compte, cinq minutes ; `--rendu f.wav`
  pour l'entendre, `--ancien` sans les règles). Sons de cette passe : `derive_mix_sounds.py`.

## Reste à faire (hors de ce dossier)

- `Data/` n'est pas embarqué dans un jeu packagé (TODO déjà noté dans `Config/DefaultGame.ini`) : `audio_cues.json`
  et `partie_courte.json` en ont besoin (`DirectoriesToAlwaysStageAsNonUFS`).
- `SetBusVolume` attend l'écran des réglages et la sauvegarde du joueur (GDD CA-01).
- Calage des couches : horloge du mixeur (comme Godot). Si une dérive s'entend sur le PC, passer les départs sur Quartz.
- Les variantes importées d'un son sont mémorisées au premier jeu : après un réimport pendant une session de
  l'éditeur (PIE), relancer la session.
- À vérifier à la compilation PC : `UAudioMixerBlueprintLibrary::AddMasterSubmixEffect`,
  `FSubmixEffectDynamicsProcessorSettings`, `UReverbEffect`, `ActivateReverbEffect`, `SpawnSoundAttached` (ajoutés aux
  faux en-têtes du cloud, jamais compilés). `USoundWave::Duration` (durée réelle d'une piste en boucle) toujours public en 5.9.
