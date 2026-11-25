# Reprise du développement de BRÈCHE — 24 novembre 2026

## Référence vérifiée

Le PC et `origin/main` pointaient sur `56d58ee` après `git fetch origin`. L’index et les fichiers suivis étaient propres. Les modèles Blender de travail, rendus, sons et journaux présents dans `.scratch/` ont été conservés.

Le dernier travail intégré de Claude est la troisième passe des sons de Sévère (PR #96, commit `5777301`). Le remontage des 29 sons repose sur des prises réelles et le GDD en fait la règle pour les héros. Le rapport de Claude décrit une vérification au spectre. Les 29 références d’`audio.json` correspondent aux 29 WAV lisibles, chacun avec un signal non nul et une crête sous le maximum numérique. L’écoute en jeu reste à faire.

La suite de la priorité du 24 novembre est le kit d’attaques de Brèche, puis celui de Demain-9. La PR brouillon #94 contient la réservation de Brèche (`48519b4`). Son unique vérification GitHub est rouge et la branche n’a pas été fusionnée. L’intervention Codex se limite au Piqué de Demain-9, sur la PR #97.

## Architecture vérifiée dans le dépôt

| Domaine | Points d’entrée et responsabilités |
| --- | --- |
| Lancement | Godot 4.7.2 et GDScript. `project.godot` charge le menu `src/ui/main_menu.tscn`, avec services de profil, réglages, audio, musique et feedback en autoload. |
| Combat | `src/gameplay/player/player.gd` orchestre le héros. `hero_moves.gd`, `hero_animator.gd` et `roster_kit.gd` portent les commandes particulières, l’animation et les compétences. Ennemis, boss, vagues et récompenses sont dans `src/gameplay/`. |
| Données et progression | `src/core/game_data.gd` charge les domaines JSON de `assets/data/`. Les attaques, les tables de butin, la forge, le rythme des vagues et les réglages audio sont pilotés par ces données. Le profil persistant relève de `src/core/profile_service.gd`. |
| Arènes | `src/levels/arena/arena.tscn` est l’arène de référence du banc de combat. Le Radôme 12 a une scène d’essai distincte. Le passage aux vagues de production reste lié à la gestion de sa limite circulaire et au test de la phase 1. |
| Présentation | `src/ui/` contient les menus et le HUD. `src/vfx/` porte les effets par héros, avec des briques communes dans `src/vfx/aaa/`. `assets/` fournit les modèles, animations, textures, shaders, sons, éléments d’interface et traductions. |
| Réseau | `src/net/` contient déjà ENet, les transports de test et la réplication hôte/invité. Les tests de coop existent. La priorité de production du 24 novembre est centrée sur le combat, et l’état du code réseau dépasse les anciens documents de conception. |
| Vérification | GdUnit4 couvre règles isolées, scènes d’intégration, équilibrage et réseau. `tools/qa/capture_fx_lab.gd` joue des commandes réelles dans l’arène et produit des rafales d’images. Les captures de référence sont dans `production/qa/evidence/`. |

## Écarts entre les documents et le code

- `production/session-state/active.md`, `PROTOTYPE.md` et les premiers sprints décrivent des étapes antérieures. Pour la priorité et la validation courantes, le journal, les PR et les commits du 24 novembre prévalent.
- Le Fantassin a déjà reçu un modèle et des retouches supplémentaires après les anciennes consignes de son chantier 3D (PR #83 et historique du 23 novembre). Les fichiers de travail locaux sont à conserver avant de rouvrir cette chaîne.
- Le GDD nomme l’attaque aérienne de Demain-9 « Piqué ». `player.gd` la délègue à `hero_moves.gd`, où la touche déclenche un rebond. L’ancien appel à l’effet `dive_impact` dans le chemin générique de plongée ne couvrait pas ce parcours normal.
- La refonte d’interface « Céleste + Faille » attend la validation du guide dans `design/ux/style-interface.md`. Le Radôme 12 attend l’essai du blocage avant sa phase 2. Ces deux chantiers ont des conditions différentes du chantier des attaques.
- La commande Windows documentée tente de joindre un débogueur au port `0`, que Godot rejette. L’exécution locale de GdUnit4 fonctionne sans cette option.
- Le test d’or du solo dispose seulement d’une référence Linux. Sous Windows il simule la partie et fait ses vérifications de base, puis saute la comparaison avec un instantané de référence.
- Sur `main`, GdUnit4 a signalé quatre assertions en échec dans le test du verrou de profil (1 977 cas exécutés). Le test supposait le PID 1 vivant, ce qui est faux sur cette machine Windows. La PR #97 remplace cette hypothèse par un processus enfant que la suite termine après le test. Les 52 tests de profil passent sous Windows après correction.
- Le contrôle GitHub Actions de la PR #97 s’est terminé sans exécuter d’étape. Son annotation de job indique une facturation en échec ou un plafond de dépenses à augmenter. Ce blocage se règle dans les paramètres de facturation du compte GitHub.
- L’extraction automatique Graphify de `src/` a produit sept nœuds. La cartographie ci-dessus s’appuie sur les scènes, les scripts GDScript, les références de ressources et l’historique Git consultés directement.

## Suite du développement

La suite locale de la PR #97 a exécuté 1 986 cas sur 280 suites sous Godot 4.7.2 Windows, avec zéro erreur GdUnit4 et zéro échec. À la fermeture, le moteur a signalé les mêmes 201 instances et cinq ressources non libérées que sur `main`.

Suivre la PR #94 pour les attaques de Brèche. Poursuivre ensuite le reste du kit de Demain-9 à partir de ses éclats d’argent, des images rémanentes et des échos temporels déjà en place. Le retour joueur sur les sons de Sévère, l’essai du Radôme et la validation de la maquette d’interface restent des étapes distinctes.
