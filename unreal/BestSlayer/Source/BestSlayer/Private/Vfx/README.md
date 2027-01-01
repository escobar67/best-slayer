# Vfx/ : effets visuels et règles de ressenti

Portée de `src/vfx/` et de `src/core/feedback/`. Rien ici ne change le jeu.

| Fichier | Rôle |
|---|---|
| `BSVfxSim` | Simulation sans moteur : particules, flammes, lames, ondes, zones, traînes, lumières |
| `BSVfxRecipes` | Une fonction par effet (boss, ennemis, orbe, zones, quatre héros) |
| `BSVfxRecipes::TrapArc` | Foudre des pylônes, tenue image par image (`Sustain`) au-dessus des têtes : trait fin à l'annonce, qui s'épaissit, puis brisé tant qu'il blesse. Rien au sol |
| `BSVfxRecipes::FantassinStormRelease` | Ultime du Fantassin en deux temps : une grande lame suit l'épée (0,1 s), la pierre éclate au retour au sol (`StormLandS`). À changer avec le geste (`gestes.json`) |
| `BSDemainFx` | Effets tenus de Demain-9 : traîne du dash, lance qui suit la ruée, charge, temps de l'ancre |
| `BSVfxConfig` | Réglages lus dans `assets/data` et `unreal/BestSlayer/Data/vfx.json` |
| `BSVfxFeedback` | Budget de lisibilité, limite de flashs, vibrations de manette |
| `BSVfxWorld` | `ABSVfxWorld`, le seul fichier moteur : affiche la simulation et s'abonne au héros et aux orbes |

## Brancher (fil d’intégration)

1. Matériaux : ajouter `setup_vfx_materials.py` à la liste des scripts de `unreal/tools/matin.ps1` (étape 3). Rapport :
   `Saved/vfx_materials.json`. Sans eux, la lumière utilise `M_CombatFx` ; poussière, débris et cratères restent cachés.
2. `BSGameMode.cpp`, juste après le `SpawnActor<ABSCombatFx>` :
   `World->SpawnActor<ABSVfxWorld>(ABSVfxWorld::StaticClass(), FTransform::Identity);` et `#include "Vfx/BSVfxWorld.h"`.
   Cette ligne suffit pour les quatre héros et l'orbe du Tireur.
3. Une ligne par temps fort, juste après l'événement `BP_*` déjà présent (`#include "Vfx/BSVfxWorld.h"`) :

| Fichier | Après | Ligne |
|---|---|---|
| `BSBossBase.cpp` | `BP_OnImpact(Feel, Center, RadiusCm);` | `ABSVfxWorld::BossImpact(this, Feel, Center, RadiusCm);` |
| `BSBossBase.cpp` | `BP_OnShockwave(W.Id, …);` | `ABSVfxWorld::Shockwave(this, W.Id, W.Center, BSUnits::Meters(W.R0), BSUnits::Meters(W.R1), W.Dur, BSUnits::Meters(W.Width), BSUnits::Meters(W.Jump * 0.9f));` |
| `BSBossBase.cpp` | `BP_OnShockwaveEnd(W.Id);` (deux fois) | `ABSVfxWorld::ShockwaveEnd(this, W.Id);` |
| `BSContremaitre.cpp` | `BP_OnFurnace(Lanes, …);` | `ABSVfxWorld::Furnace(this, Lanes, CtmM(N(TEXT("start"), 1.7f)), CtmM(N(TEXT("length"), 12.f)), CtmM(N(TEXT("width"), 1.8f)), N(TEXT("flow_time"), 0.18f));` |
| `BSContremaitre.cpp` | `BP_OnFurnaceEnd();` (deux fois) | `ABSVfxWorld::FurnaceEnd(this);` |
| `BSContremaitre.cpp` | `BP_OnRamStart(RamDir);` | `ABSVfxWorld::RamStart(this, RamDir);` |
| `BSContremaitre.cpp` | `BP_OnRamCrash(…);` | `ABSVfxWorld::RamCrash(this, GetActorLocation() + RamDir * Width * 0.5f, -RamDir);` |
| `BSRecycleur.cpp` | `BP_OnPressSlam(From, Dir, Length, Width);` | `ABSVfxWorld::PressSlam(this, From, Dir, Length, Width);` |
| `BSEnemyTypes.cpp` | `BP_OnSlam();` | `ABSVfxWorld::TankSlam(this, SlamReachCm(), GetSlamHalfAngleDeg());` |
| `BSEnemyTypes.cpp` | `BP_OnExplode(At, Brain.T.Radius);` | `ABSVfxWorld::PetardExplode(this, At, Brain.T.Radius);` |

Reprendre dans chaque ligne les mêmes valeurs que l'appel `BP_*` voisin. Un impact direct (`BP_OnImpact` appelé hors de
`GroundImpact`, par exemple « furnace », « pilon_stomp » ou « ram_crash ») demande sa propre ligne `BossImpact`, sauf
« ram_crash » : `RamCrash` le montre déjà.

Zones des Élites : rien à poser, l'acteur s'abonne seul à `ABSEliteZone::OnAnyZone`.

Options : `ABSVfxWorld::SetPhotosensitive(this, bOn)` quand le réglage change et au début de la partie
(aucun menu Unreal ne l'enregistre encore : le mode reste éteint d'ici là). `FBSVfxHaptics` (vibrations) n'est encore
branché nulle part : il attend l'entrée manette du joueur.

## Couche AAA (`BSAaa*`)

`ABSAaaWorld` se crée avec la partie et s'abonne aux événements existants ; un appel par temps fort, jamais une seconde boucle.

| Fichier | Rôle |
|---|---|
| `BSAaaWorld*.cpp` | Acteur : héros et arrivées, coups et morts (`Hits`), boss (`Boss`) |
| `BSBrokenGround.*` | Zones de danger et onde de boss : dalles soulevées, taillées à la vraie limite (disque, cône, ligne, anneau, rectangle, couloir au bout rond `Lane` pour un corps qui balaie). `UseStone` : pierre du lieu ; `UseCalm` : effets réduits, posé à chaque image ; `FBSGroundCrowd` : budget de sommets, les zones proches du héros d'abord ; `SideCm` : taille des dalles, figée au début de l'annonce `FBSGroundShape::Seed` : contour propre à la zone, en longues arêtes inégales qui la contiennent toujours (débord ≤ 40 cm). Dents et débris au bord, plus hauts de loin. `FBSGroundCrowd::TurnOf` : zones qui se croisent, la première à tomber garde le terrain commun |
| `BSVfxRecipes::TrapCatch` | Un piège achève un ennemi poussé : trait d'or debout, éclats en étoile, pierre os. Plus haut à partir de trois. Un par 0,3 s au plus (`FBSTrapCatch`) |
| `BSAaaZone.*`, `BSAaaZoneDecal.*` | Vie d'une zone : montée, battement, dalles qui retombent, suie. `bDormant` : piège au repos, le bord seul, pas un danger ; `bBoil` : la flaque bout (veines, creux sombres, bulles, bord rongé, toujours dans la zone) ; `RimColor` : pierre du bord d'une autre couleur que la flaque |
| `BSAaaFlip.*`, `BSAaaAir.*` | Planches animées ; déformation de l'air et coup de lentille |
| `BSAaaLaser.*`, `BSAaaExtra.*` | Laser et bile ; recettes (matières, coups et morts, crochet, cœur ouvert, choc au mur) |
| `BSAaaHero*.cpp`, `BSAaaHit.*` | Silhouette, contour, auras ; flash et écrasement des corps |

Réglages : `Data/vfx_aaa.json` (`flip.effects` ajoute ou remplace un effet de `feedback.json`). Matériaux : `tools/setup_aaa_materials.py`.
Images hors moteur : `bash unreal/tools/aaa-preview/preview.sh <dossier> [filtre]` ; les planches `lieu_*` se jouent dans un vrai lieu (`BS_FOND`, `BS_LIEU`).
Nouvel ennemi : ajouter ses morceaux à `Data/vfx.json > remains` ; sans eux, il jette les débris communs de sa matière.

## À ne pas doubler

- `ABSCombatFx` dessine déjà l'arc de lame, l'éclat de coup, les chiffres et les morts : ce module ne les refait pas.
- Secousses : `UBSBossStage` (Presentation/) relie `ABSBossBase::OnShake` et `ABSVfxWorld::OnFeltShake` à la caméra du
  héros et garde la plus forte de chaque image : ne les relier nulle part ailleurs.
- Les sons passent par `UBSAudioSubsystem::Cue`.

## Vérifier

- Règles et durée de vie de chaque effet : `bash unreal/tools/cloud-tests/run.sh vfx sol aaa`
- Vue dégagée (`Data/vfx.json > clear_view`) : `FBSVfxSim::EyeFade` efface TOUT effet près de la caméra (330 cm pour le héros,
  150 cm pour un coup ennemi) et `Add` plafonne la durée des lames et lances (0,55 s ; `bStays` pour la forme d'un ultime : 1,1 s).
  Une recette n'a rien à faire pour en profiter ; `NearCm` ne sert qu'à demander plus loin.
- Le violet est réservé à la Faille : Brèche est ivoire, Demain-9 citron pâle, Astrarique vert-de-gris.
  La forme d'un ultime se dessine en lames, lances ou pierres, jamais en particules : elle reste entière en qualité basse.
- Images depuis la caméra de jeu, sans Unreal : `bash unreal/tools/vfx-preview/preview.sh <dossier> [filtre]`
- Règles de l'art bible tenues ici : la zone qui touche est montrée à sa taille exacte ; ni cercle plat ni fissure en racine au sol.
