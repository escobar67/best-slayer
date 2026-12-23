# Core : sauvegarde, réglages, touches

Portage de `src/core` (profil, maîtrise, partie suspendue, réglages, remappage). Les règles sont du C++ sans moteur, testé au
cloud contre des sorties du vrai Godot 4.7.2 ; le moteur n'est touché que par sept fichiers.

| Pièce | Rôle |
|---|---|
| `FBSProfileStore` | profil, secours, verrou d'instance, abandon, maîtrise, partie suspendue, progression en réseau |
| `FBSSettingsStore`, `BSSettingsModel` | réglages bornés, touches, échange, clavier AZERTY |
| `FBSRebindSession` | capture d'une touche dans l'écran des options |
| `BSRunSave` | contenu d'une partie suspendue |
| `UBSProfileSubsystem`, `UBSSettingsSubsystem` | les deux ci-dessus dans le jeu ouvert |
| `UBSCoreWorldLink` | pose les volumes dans chaque monde (hub compris), compte les parties complètes |
| `UBSInputBinder` | touches du joueur dans un contexte d'entrées |
| `BSCoreMenuBridge` | passage vers `FBSMenuSettings` et `FBSMenuProfile` |

Fichiers du joueur : `Saved/Profil/` (`profile.json` et ses secours, `settings.json`, `suspend.json`, `match_in_progress.json`,
`profile.lock`). `-BSProfil=essai` ouvre un autre dossier.

## Brancher : un seul patch

Les volumes et le comptage des parties marchent sans rien brancher. Le reste touche des fichiers d'autres dossiers :

```bash
git apply unreal/BestSlayer/Source/BestSlayer/Private/Core/branchement.patch
```

| Fichier | Ce qui change |
|---|---|
| `UI/Menus/BSMenuDataLoader.cpp` | les quatre lectures et écritures passent par `BSCoreMenuBridge` ; l'ancien `GameUserSettings.ini` est repris une fois |
| `UI/Menus/BSMenuSubsystem` | n'applique plus le son ni l'image : `UBSSettingsSubsystem` s'en charge |
| `Match/BSMatchPlayerController` | touches du joueur (`UBSInputBinder`), P cède sa place si le joueur la prend |
| `Match/BSMatchHeroRig.cpp` | champ de vision, force des secousses et des vibrations, aide à la visée |

Tant qu'il n'est pas appliqué, l'écran des options écrit encore dans l'ancien fichier et les volumes du hub suivent `settings.json`.

## Pour l'écran des options et la page des commandes

```cpp
UBSSettingsSubsystem* S = UBSSettingsSubsystem::Get();
for (const FBSControlLine& L : S->GetControls()) { … }        // action, groupe, touche du clavier, bouton de manette
S->KeyLabel(TEXT("interact"), bGamepad);                      // invite « Interagir [F] » ou « [X] »

FBSRebindSession Session(S->GetStore());                      // garder tant que l'écran est ouvert
Session.Begin("dash", EBSBindSlot::Keyboard);
Session.Press(UBSInputBinder::NameOf(Key), S->GetLayout());   // Échap annule ; touche prise → AskSwap, puis Answer(true)
Session.Tick(DeltaTime);                                      // 8 s sans touche : la capture s'arrête
Session.GetMessage();
```

Les menus eux-mêmes gardent des touches fixes : un joueur ne peut pas s'enfermer dehors. Échap, F11 et Start ne se remappent pas.

## Réglages gardés, à lire par leur propriétaire

`UBSSettingsSubsystem::Current()` et `OnChanged(Part)`. Pas encore lus : `bHitstop` (aucun kit n'a d'interrupteur),
`NumberSize`, `UiScale`, `bAimCursor`, `bOfferReserve` (décision D-06), `bDamageCap`, `Language`.

## Partie suspendue

`BSRunSave::Encode` et `Decode` couvrent hasard, vagues, objets, forge, bourse, pactes et Faille. Il manque dans `Match/` de quoi
relever et reposer cet état (`ABSMatchDirector`) : tant qu'il manque, aucune partie n'est suspendue et « Reprendre » reste caché.

## Vérifier

```bash
bash unreal/tools/cloud-tests/run.sh core          # 44 tests
bash unreal/tools/cloud-tests/check-engine.sh
```

Références Godot : `modules/core.golden.gd`, à relancer si `meta.json` ou `progression.json` change.

**Attend le PC** : compilation MSVC ; touches sur un clavier AZERTY (`bs.Core.KeyLayout` 0 QWERTY, 1 Windows, 2 AZERTY) ; coupure du jeu
en pleine partie puis relance (une défaite de plus) ; deux jeux ouverts à la fois ; premier lancement en 4K ; Alt+Entrée puis options.
