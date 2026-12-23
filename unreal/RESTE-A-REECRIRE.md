# Ce qui reste à réécrire depuis Godot

État du 2026-12-23, sur `claude/project-thread-4xk2a2-cloud` et les branches des fils. Relevé par correspondance de
fichiers et recherche de noms, pas par relecture ligne à ligne : l'écart fin est tenu par la liste du contrôle qualité.
« Réécrit » veut dire codé et testé au cloud. **Rien n'est compilé par MSVC depuis 657336bf, ni vu en jeu.**

| Dossier Godot | Réécrit et intégré | Écrit sur une branche, à intégrer | Pas commencé |
|---|---|---|---|
| `src/gameplay` hors PvP | Quatre héros, sept ennemis et leurs Élites, quatre boss, vagues, événements, objets, cartes, or, mutateurs, déroulé de partie, relances | Forge en partie et enchantement (PR 492) | Choix de la cible du signal de coop (`team_signal_rules.gd`) ; pris par la PR 520, avec le message réseau |
| `src/gameplay/pvp` | Règles, envois, économie ; partie, Fanal, bots, cadeaux, arène, duel (PR 497) | — | Entrée PvP dans l'accueil, réseau du Débordement, forge dans les moitiés |
| `src/net` | — | Poignée de main, instantanés, prédiction, réplique, reprise (PR 520) ; ouverture de port et compte de l'équipe en cours dans la même PR | — |
| `src/levels` | La Fonderie, Radôme, porte de forge, tas du Recycleur, tutoriel, entraînement | Hub (492), arène PvP (497), nouveau décor de la Fonderie (`eupq3n`) | Astres morts et portails de vague : fil lancé, rien de poussé |
| `src/ui` hors PvP | HUD, cartes, fiche, pause, fin de partie, options, crédits, chargement, accueil, sauvegarde | Forge (492) ; salon en ligne, reconnexion et dessin du signal de coop (écrans prêts, à relier par la PR 520) | — |
| `src/ui/pvp` | HUD, salon, cartes en bande, fin (PR 497) | — | — |
| `src/core` | Sauvegarde, suspension et reprise de partie, réglages, touches, sons, musique, retours de coup | — | — |
| `src/vfx` | Effets des héros, des ennemis, des boss et effets AAA (PR 493, 523, 526) | — | — (`src/vfx` revu fichier par fichier : le reste est porté sous d'autres noms, ou vient avec 497 et les portails de vague) |

## La réécriture est complète quand

1. 492, 497, le réseau, le décor de la Fonderie et Astres morts sont intégrés.
2. Le réseau est relié au salon en ligne, à la reconnexion et au signal de coop.
3. Tout compile sur le PC et une partie complète se joue avec chaque héros, sur chaque arène.

Restent hors du compte : Manches de la Faille (PR 455, pas dans `main`) et l'éditeur de tests Godot.
