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

## Qui lit quoi

| Fichier | Ce qu'il prend ici |
|---|---|
| `UI/Menus/BSMenuDataLoader.cpp`, `BSMenuSubsystem` | réglages, profil, dernière partie choisie, reprise, bilan de maîtrise, par `BSCoreMenuBridge` |
| `UI/Menus/BSMenuKeys` | capture, échange et cases vidées, par `FBSRebindSession` et `FBSSettingsStore::Clear` |
| `Game/BSPlayerController`, `Match/BSMatchPlayerController` | touches du joueur (`UBSInputBinder`), sensibilité, axe inversé |
| `Match/BSMatchHud`, `UI/BSCombatHudWidget`, `UI/Hud/BSRunHudWidget` | touches affichées, viseur, taille et opacité du HUD |
| `Match/BSMatchHeroRig.cpp` | champ de vision, secousses, vibrations, aide à la visée |
| `Presentation/BSCombatFx.cpp` | taille des chiffres de dégâts |
| `Combat/BSFeedbackModels` | arrêt sur image : `FBSHitstopModel::bAllowed`, pour tous les héros, le directeur et l'Entraînement |

Un seul sens de stick mis sur un bouton : les autres passent par `UBSStickSideModifier`, posé après la zone morte ; ils restent progressifs.

Libellés sans clé de traduction (« Confort », « Échelle de rendu 3D… ») : à ajouter à `assets/i18n` avec les autres textes en
dur des menus.

Écran de fin : `GetStore().GetLastReport()` garde le bilan de maîtrise jusqu'à la partie suivante ; `BSCoreMenuBridge::ToMenu` le met en forme.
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

Une action pas encore portée (choix d'une carte sans quitter le combat) a `bWired` à `false` dans
`BSSettingsModel::Actions` : invisible pour le joueur, sa place reste gardée. À passer à `true` avec son écran.

Les menus eux-mêmes gardent des touches fixes : un joueur ne peut pas s'enfermer dehors. Échap, F11 et Start ne se remappent pas.

## Réglages gardés, sans ligne ni effet

`UiScale` et `bDamageCap` : abandonnés sous Unreal, raisons dans `unreal/DECISIONS.md` (S-27). `Language` agit : `BSLangueLoader` applique la langue au lancement et à chaque changement.

## Image : jeu et éditeur

`OwnsImage()` : l'image suit le joueur, Play de l'éditeur compris. `OwnsWindow()` : en plus la fenêtre et `GameUserSettings.ini`, jamais dans l'éditeur.
Dans le Play, les paliers passent par `Scalability::SetQualityLevels` et tout ce qui est touché est rendu à la fermeture du dernier Play (`BorrowEditorImage`, `ReturnEditorImage`).
Une variable de console posée ailleurs que par `SetVariable` ne serait pas rendue.
Souris et stick : `BSSettingsModel::LookOf` donne les quatre facteurs signés (vitesse, hauteur, axes inversés), à ne pas recalculer.

## Écritures et à-coups

Le profil et les réglages sont poussés sur le disque (quelques ms) : début ou fin de partie, écrans de menu, jamais en plein combat.
Le verrou (toutes les 60 s) et le repère de partie en cours sont écrits sans attendre le disque. Une sauvegarde
échouée est réessayée chaque minute, sans attente, puis à la fermeture.
La lecture seule (autre jeu ouvert, fichier tenu) prend fin d'elle-même hors combat : le profil est relu et les parties finies s'y ajoutent. Ne pas appeler
`Unlock`, `MarkGuideSeen` ou `Save` pendant une vague.

Dans l'éditeur, deux joueurs PIE partagent `Get()` (le dernier ouvert) et le même dossier : lancer deux jeux avec `-BSProfil=a` et
`-BSProfil=b` pour essayer à deux. L'image (fenêtre, qualité) reste commune : Unreal la garde aussi dans `GameUserSettings.ini`.

## Partie suspendue

1. Pause, « Suspendre et quitter » (solo, entre deux vagues) : `ABSMatchDirector::Suspend` relève l'état (`FBSRunSave`), `UBSProfileSubsystem::SuspendRun`
   l'écrit, `UBSCoreWorldLink::LetGo` évite de compter un abandon.
2. Accueil, « Reprendre la partie » : `PrepareResume` lit le fichier sans l'effacer, la carte s'ouvre avec `?BSResume=1`, le directeur (`BSMatchDirectorSuspend.cpp`)
   repose tout avant le premier pas. Le fichier part à ce premier pas (`StartPrepared`) : monde fermé, plantage ou échec avant, rien n'est perdu.
3. Test de fond : une partie coupée à chaque pause et reprise finit exactement comme la même partie d'un trait (`run.sh match_deroule`).

`FBSRunSave::Forge` est rempli et relu par `UBSForgeSubsystem` (`Hub/`), sur `OnRunSuspending` et `OnRunResuming`.

## Vérifier

```bash
bash unreal/tools/cloud-tests/run.sh core match_deroule menus
bash unreal/tools/cloud-tests/check-engine.sh
```

Références Godot : `modules/core.golden.gd`, à relancer si `meta.json` ou `progression.json` change.

**Attend le PC** : compilation MSVC ; suspendre puis reprendre avec chaque héros (vie, ultime, recharges, objets, vague) ; un sens de stick sur la croix, marche lente dans les trois autres ; effet de « Occlusion ambiante » avec Lumen ; Alt+Entrée gardé au lancement suivant ; touches sur un clavier AZERTY, chiffres 1 à 3 de l'étal et des cartes compris (`bs.Core.KeyLayout` 0 QWERTY, 1 Windows, 2 AZERTY) ; coupure du jeu
en pleine partie puis relance (une défaite de plus) ; deux jeux ouverts à la fois ; premier lancement en 4K ; Alt+Entrée puis options ; place et lisibilité de l'indicateur de sauvegarde ; Maj+Alt (changement de clavier) en jeu.
