# Reprise de partie, sauvegarde, réglages (PR 525, 7b118dec)

**Bloquant pour la fusion : non.** Un seul conflit de code, sans danger. Rien n'a tourné dans Unreal : tout est lu dans le code ou vérifié par les tests hors moteur, donc 7/10 au maximum.

## Verdict par numéro

Chemins sous `unreal/BestSlayer/Source/BestSlayer/Private/`.

| N° | Verdict | Preuve |
|---|---|---|
| C43 touches de l'étal | **Tenu** | `Match/BSMatchPlayerController.cpp:226-229` passe par `Core/BSInputBinder.cpp:56-68` (`BestKey`, puis nom selon le clavier) ; mêmes touches posées en jeu (`:112-119`) |
| C44 changement d'appareil | **Tenu** | `BSMatchPlayerController.cpp:231` lit le dernier appareil ; toute touche compte (`Public/Core/BSLastDevice.h`, `NoteKey`) |
| C45 stick en partie remappé | **Tenu** | `Core/BSInputBinder.cpp:170` pose le filtre par sens sur les touches réelles du jeu ; progressivité à sentir à la manette |
| U12 Start ouvre la pause | **Tenu** | `UI/Menus/BSMenuSubsystem.cpp:563` reprend l'appareil du jeu à l'ouverture |
| U28 anciens choix | **Tenu** | `Core/BSCoreMenuBridgeEngine.cpp:69-70` ; l'aide à la visée atteint les héros (`Match/BSMatchHeroRig.cpp:495`), la réserve atteint le HUD (`UI/Hud/BSRunHudWidget.cpp:187`) |
| U29 vocabulaire | **Tenu** | « Vue » et « Start » : `Core/BSSettingsModel.cpp:56` |
| U30 options de Godot | **Tenu** | Viseur : `Match/BSMatchHud.cpp:299`. Arrêt sur image : `Combat/BSFeedbackModels.cpp:7`, demandé par les quatre héros, et `Match/BSMatchDirector.cpp:400`. Taille des chiffres : `Presentation/BSCombatFx.cpp:63`. Les trois autres sont abandonnées par écrit (DECISIONS S-27) |
| U31 page Commandes | **Tenu** | Étal et pause ajoutés : `Core/BSCoreMenuBridge.cpp:97-110` et `:166-187` |
| E31 anciennes statistiques | **Clos par décision, pas importées** | S-28 dit pourquoi. Le critère acceptait ce choix |
| E32 maîtrise en fin de partie | **Tenu** | `BSMenuSubsystem.cpp:503-504` donne le bilan à l'écran de fin (partie complète seulement) |
| E33 reprise | **Tenu dans le code** | Détail ci-dessous |
| E34 partie non gardée | **Tenu** | `Core/BSProfileStore.cpp:1068` : dit à chaque partie |
| E35 réglages, deux pannes | **Tenu** | Copie `.prev` : `Core/BSSettingsStore.cpp:10, 22, 162` |

## E33 : ce que j'ai essayé de casser

La chaîne va jusqu'à la vraie partie : pause (`BSMenuSubsystem.cpp:764`, `:888`), directeur (`BSMatchDirectorSuspend.cpp`), fichier, accueil, `?BSResume=1` (`BSMatchGameMode.cpp:71`, `:135`), puis `ResumeMatch`.

| Attaque | Résultat |
|---|---|
| Champ oublié | Vague, horloge, éliminations, hasard, objets, or, vie, ultime, pactes et boss reviennent. L'aller-retour de tous les champs du fichier est testé (`PartieEntiere`). Temps et éliminations de l'écran de fin aussi (`ResumeRun`). **Seule la Forge n'est ni remplie ni rendue : E38** |
| Or, objets ou prime en double | Non trouvé. La reprise se fait dans la pause entre deux vagues : ni prime ni événement ne se rejouent |
| Nouveau tirage gratuit de cartes | Non : le hasard est rendu en dernier, et une carte affichée bloque la suspension |
| Même suite après reprise | Oui : le test `SuspendreEtReprendre` compare une partie continue et une reprise |
| Après mort ou victoire | Refusé (`BSMatchRun.cpp:83-102`) |
| Fichier modifié ou autre version | Refusé, compté comme abandon, avec un message |
| Fichier bloqué | Rien n'est perdu, message « Réessaie » |
| Plantage pendant l'écriture ou le chargement | La partie reste disponible jusqu'à son vrai départ |
| Reprendre deux fois | Impossible : le fichier part au premier pas de jeu |
| Nouvelle partie par-dessus | Confirmation, puis abandon compté (`BSMenuHome.cpp:405-407`) |
| Tutoriel ou entraînement entre-temps | La partie suspendue n'est pas touchée |
| À-coup en combat | Non : la partie n'est écrite que pendant la pause |

Je n'ai pas fait de test aléatoire supplémentaire sur le fichier ; les cas ci-dessus viennent du code et des tests existants.

## Reprise de partie : 6,5/10 (lu dans le code)
Solide et fidèle à Godot, mieux protégée que lui au chargement. Il manque la protection contre un plantage et une explication au joueur.

- [P2][certain] **E39. Un plantage après une reprise fait tout perdre** — partie reprise vague 12, coupure vague 13 : plus rien, un abandon au compteur. C'est voulu (S-21) et identique à Godot, mais sous le niveau AAA. Preuve : `BSProfileStore.cpp:1234-1245` efface le fichier au départ ; le test `RepriseUneFois` confirme l'abandon. Correction attendue : garder une copie automatique à chaque fin de vague, valable après un plantage. Critère de réussite : tuer le jeu vague 13, retrouver la fin de la vague 12, sans or en double.
- [P2][certain] **E40. Suspendre fait perdre l'étal et la Faille sans prévenir** — le joueur ouvre un portail ou voit le marchand, suspend, et ne les retrouve pas. Preuve : `BSMatchRun.cpp:83-125` ne bloque pas dans ce cas et ne garde que les compteurs ; admis par S-22, mais aucun texte en jeu. Godot : identique. Correction attendue : prévenir avant de quitter, ou garder ces éléments. Critère de réussite : portail ouvert, « Suspendre » annonce la perte ou la reprise le rend.
- [P3 aujourd'hui, P1 dès que la Forge arrive en partie][certain] **E38. La Forge n'est pas gardée** — sans effet aujourd'hui, car elle n'est pas jouable dans la partie Unreal. Après la PR 492, les améliorations payées disparaîtraient à la reprise. Preuve : champ `Forge` dans `Public/Core/BSRunSave.h:82`, écrit par `BSRunSave.cpp:197-208`, jamais rempli ni relu par la partie. Correction attendue : le brancher dans la PR 492. Critère de réussite : arme forgée, suspendre, reprendre, mêmes améliorations et même or.

## Sauvegarde : 7/10 (lu dans le code, tests hors moteur)
Écriture sûre, copies de secours, fichier bloqué distingué d'un fichier abîmé, messages clairs. À confirmer sur un vrai Windows.

- [P3][certain] **E41. Partie périmée annoncée trop tard** — après une mise à jour des données, l'accueil propose encore « Reprendre » ; le clic la compte comme abandon. Preuve : `BSProfileStore.cpp:1197-1232`, contrôle fait seulement à la lecture. Correction attendue : vérifier la version dès l'accueil et ne pas compter d'abandon pour une mise à jour du jeu. Critère de réussite : données changées, l'accueil l'explique sans clic et le compteur d'abandons ne bouge pas.

## Réglages et commandes : 6,5/10 (lu dans le code, aperçus hors moteur)
Chaque réglage affiché que j'ai suivi agit en jeu. En jeu, un stick qui dérive sous 30 % ou une souris bousculée de moins de 8 pixels ne change pas l'affichage.

- [P3][probable] **C47. La souris fait clignoter les touches dans les menus** — à la manette, le moindre mouvement de souris remet les touches clavier. Preuve : `UI/Menus/BSMenuWidget.cpp`, `NativeOnMouseMove`, passe au clavier dès un déplacement non nul, alors que le jeu attend 8 pixels. Correction attendue : utiliser la même règle qu'en jeu. Critère de réussite : table bousculée, menu ouvert à la manette, A/B restent affichés.

## Images d'aperçu
Accueil avec reprise : claire et bien mise en avant. Raison du refus en pause : lisible. Bloc de maîtrise : net, mais le centre de l'écran de victoire reste vide.

- [P2][certain] **U32. « Suspendre et quitter » n'explique rien quand il est disponible** — à côté de trois sorties qui font perdre la partie, la seule sûre ne se distingue pas. Preuve : aperçu de la pause ; `UI/Menus/BSMenuPause.cpp:415` ne montre un texte qu'en cas de refus. Correction attendue : une ligne « Ta partie sera gardée, à reprendre depuis l'accueil » et une séparation avec les sorties qui perdent la partie. Critère de réussite : un nouveau joueur choisit la bonne sortie sans aide.
- [P3][certain] **U33. L'accueil en dit peu sur la partie à reprendre** — héros et vague seulement ; ni arène, ni difficulté, ni niveau. Preuve : aperçu de l'accueil ; `UI/Menus/BSMenuHome.cpp:124`. Correction attendue : ajouter ces informations. Critère de réussite : le joueur reconnaît sa partie avant de cliquer.

## Fusion

- `BSMatchDirector.cpp`, lignes 10 à 14 : deux inclusions ajoutées au même endroit. **Garder les deux** : `#include "Core/BSProfileSubsystem.h"` puis `#include "Data/BSAssetPaths.h"`.
- `production/HANDOFF.md` : garder les deux entrées du journal.
- J'ai fait cette fusion dans une copie temporaire, supprimée depuis. Résultat : contrôle moteur sans erreur, core 72/72, match 32/32, match_deroule 8/8, menus 15/15. Progression n’a pas été relancé sur la copie fusionnée.

## Contrôles sur la branche

core 72/72, match 31/31, match_deroule 8/8, menus 15/15, progression 31/31. `check-engine.sh` : 353 fichiers, 0 erreur, 0 alerte ; il vérifie contre une imitation du moteur, ce n'est pas une compilation Unreal. Aucune régression trouvée dans les kits de héros ou le combat.

## À voir en jeu en premier

1. Suspendre vague 5, fermer le jeu, reprendre : vie, or, objets, vague, cartes en attente.
2. Même essai avec chacun des quatre héros.
3. Alterner manette et clavier pendant un combat, puis devant l'étal en AZERTY.
