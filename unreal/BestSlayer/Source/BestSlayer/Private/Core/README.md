# Core : sauvegarde, réglages, touches

Portage de `src/core` (profil, maîtrise, partie suspendue, réglages, remappage). Les règles sont du C++ sans moteur, testé au
cloud contre des sorties du vrai Godot 4.7.2 ; le moteur n'est touché que par neuf fichiers.

| Pièce | Rôle |
|---|---|
| `FBSProfileStore` | profil, secours, verrou d'instance, abandon, maîtrise, partie suspendue, progression en réseau |
| `FBSSettingsStore`, `BSSettingsModel` | réglages bornés, touches, échange, clavier AZERTY |
| `FBSRebindSession` | capture d'une touche dans l'écran des options |
| `BSRunSave` | contenu d'une partie suspendue |
| `UBSProfileSubsystem`, `UBSSettingsSubsystem` | les deux ci-dessus dans le jeu ouvert |
| `UBSCoreWorldLink` | pose les volumes dans chaque monde (hub compris), compte les parties complètes, affiche l'indicateur |
| `FBSSaveNotice`, `UBSSaveNoticeWidget` | icône « Sauvegarde » et messages au joueur, en bas à droite |
| `UBSInputBinder` | touches du joueur dans un contexte d'entrées |
| `BSCoreMenuBridge` | passage vers `FBSMenuSettings` et `FBSMenuProfile` |

Fichiers du joueur : `Saved/Profil/` (`profile.json` et ses secours, `settings.json`, `suspend.json`, `match_in_progress.json`,
`profile.lock`). `-BSProfil=essai` ouvre un autre dossier.

## Brancher : un seul patch

Les volumes, les messages de sauvegarde et le comptage des parties marchent sans rien brancher. Le reste touche des fichiers d'autres dossiers :

```bash
git apply unreal/BestSlayer/Source/BestSlayer/Private/Core/branchement.patch
```

| Fichier | Ce qui change |
|---|---|
| `UI/Menus/BSMenuDataLoader.cpp` | les quatre lectures et écritures passent par `BSCoreMenuBridge` ; l'ancien `GameUserSettings.ini` est repris une fois |
| `UI/Menus/BSMenuSubsystem` | n'applique plus le son ni l'image ; relit les options à chaque ouverture ; stations du hub sur la touche « Interagir » du joueur |
| `UI/Menus/BSMenuOptions`, `Tests/BSMenusTest.cpp` | cinq onglets ; dix lignes de plus : champ de vision, résolution native, lissage, occlusion, halo, ombres, effets, secousses, vibrations, aide à la visée ; vraies touches du joueur dans « Commandes » ; mêmes valeurs de départ que le jeu |
| `UI/Menus/BSMenuHub` | invites du hub : touche du joueur |
| `Game/BSPlayerController`, `BSPlayableHero.cpp` | hub et partie courte : touches, sensibilité, axe inversé, champ de vision, secousses et aide à la visée du joueur. À la manette, l'attaque passe de X à RT, comme dans la partie complète |
| `Match/BSMatchPlayerController` | touches du joueur (`UBSInputBinder`) ; P et les touches 1, 2, 3 de l'étal cèdent la leur si le joueur la prend (les flèches restent) |
| `Match/BSMatchHud`, `UI/BSCombatHudWidget` | touches affichées sous les compétences, dans les invites et à l'étal |
| `Match/BSMatchHeroRig.cpp` | champ de vision, force des secousses et des vibrations, aide à la visée |

Libellés sans clé de traduction (« Confort », « Selon la qualité », « Échelle de rendu 3D… ») : à ajouter à `assets/i18n` avec les autres textes en
dur des menus.

Le patch chevauche la PR 500 (`BSMatchHud.cpp`, `BSMatchHeroRig.cpp`, `BSMenuSubsystem.cpp`) : `git apply --3way` si elle passe avant.

Tant qu'il n'est pas appliqué, l'écran des options écrit encore dans l'ancien fichier et les volumes du hub suivent `settings.json`.

Écran de fin : `UBSProfileSubsystem::OnMatchRecorded` donne le bilan de maîtrise (points, rang, objectifs) juste après l'annonce de la
fin ; `GetStore().GetLastReport()` le garde jusqu'à la partie suivante.
`GetStore().HasUnkeptMatches()` : la partie finie attend encore d'être écrite (l'indicateur le dit déjà au joueur).

## Pour l'écran des options et la page des commandes

```cpp
UBSSettingsSubsystem* S = UBSSettingsSubsystem::Get();
for (const FBSControlLine& L : S->GetControls()) { … }        // actions que le jeu lit : groupe, touche, bouton
S->KeyLabel(TEXT("interact"), bGamepad);                      // invite « Interagir [F] » ou « [X] »

FBSRebindSession Session(S->GetStore());                      // garder tant que l'écran est ouvert
Session.Begin("dash", EBSBindSlot::Keyboard);
Session.Press(UBSInputBinder::NameOf(Key), S->GetLayout());   // Échap ou Start annule ; touche prise → AskSwap, puis Answer(true)
Session.Tick(DeltaTime);                                      // 8 s sans touche : la capture s'arrête
Session.GetMessage();
```

Une action pas encore portée (tableau de bord, offres en réserve, signal, envois PvP) a `bWired` à `false` dans
`BSSettingsModel::Actions` : invisible pour le joueur, sa place reste gardée. À passer à `true` avec son écran.

Les menus eux-mêmes gardent des touches fixes : un joueur ne peut pas s'enfermer dehors. Échap, F11 et Start ne se remappent pas.

## Réglages gardés, sans effet pour l'instant (et donc sans ligne à l'écran)

`UBSSettingsSubsystem::Current()` et `OnChanged(Part)`. À lire par leur propriétaire : `bHitstop` (aucun kit n'a d'interrupteur),
`NumberSize`, `UiScale`, `bAimCursor`, `bOfferReserve` (décision D-06), `bDamageCap`, `Language`.

## Écritures et à-coups

Le profil et les réglages sont poussés sur le disque (quelques ms) : début ou fin de partie, écrans de menu, jamais en plein combat.
Le verrou (toutes les 60 s) et le repère de partie en cours sont écrits sans attendre le disque. Une sauvegarde
échouée est réessayée chaque minute, sans attente, puis à la fermeture.
La lecture seule (autre jeu ouvert, fichier tenu) prend fin d'elle-même hors combat : le profil est relu et les parties finies s'y ajoutent. Ne pas appeler
`Unlock`, `MarkGuideSeen` ou `Save` pendant une vague.

Dans l'éditeur, deux joueurs PIE partagent `Get()` (le dernier ouvert) et le même dossier : lancer deux jeux avec `-BSProfil=a` et
`-BSProfil=b` pour essayer à deux. L'image (fenêtre, qualité) reste commune : Unreal la garde aussi dans `GameUserSettings.ini`.

## Partie suspendue

`BSRunSave::Encode` et `Decode` couvrent hasard, vagues, objets, forge, bourse, pactes et Faille. Il manque dans `Match/` de quoi
relever et reposer cet état (`ABSMatchDirector`) : tant qu'il manque, aucune partie n'est suspendue et « Reprendre » reste caché.

## Vérifier

```bash
bash unreal/tools/cloud-tests/run.sh core          # 66 tests
bash unreal/tools/cloud-tests/check-engine.sh
```

Références Godot : `modules/core.golden.gd`, à relancer si `meta.json` ou `progression.json` change.

**À brancher avec la caméra du héros (PR 506)**, au départ puis à chaque `UBSSettingsSubsystem::OnChanged`, avec `S = UBSSettingsSubsystem::Current()` :
`UBSHeroViewComponent::bAimAssist = S.bAimAssist` ; `UBSHeroLensComponent::Shots = static_cast<EBSHeroShotChoice>(S.Cinematic)` (même ordre).

**Attend le PC** : compilation MSVC ; effet de « Occlusion ambiante » avec Lumen ; Alt+Entrée gardé au lancement suivant ; touches sur un clavier AZERTY, chiffres 1 à 3 de l'étal et des cartes compris (`bs.Core.KeyLayout` 0 QWERTY, 1 Windows, 2 AZERTY) ; coupure du jeu
en pleine partie puis relance (une défaite de plus) ; deux jeux ouverts à la fois ; premier lancement en 4K ; Alt+Entrée puis options ; place et lisibilité de l'indicateur de sauvegarde ; Maj+Alt (changement de clavier) en jeu.
