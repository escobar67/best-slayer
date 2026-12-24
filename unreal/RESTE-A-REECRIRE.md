# Ce qui reste à réécrire depuis Godot

État du 2026-12-24, sur `claude/project-thread-4xk2a2-cloud` et les branches des fils. Relevé par correspondance de
fichiers et recherche de noms, pas par relecture ligne à ligne : l'écart fin est tenu par la liste du contrôle qualité.
« Réécrit » veut dire codé et testé au cloud. **Rien n'est compilé par MSVC depuis 657336bf, ni vu en jeu.**

| Dossier Godot | Réécrit et intégré | Écrit sur une branche, à intégrer | Pas commencé |
|---|---|---|---|
| `src/gameplay` hors PvP | Quatre héros, sept ennemis et leurs Élites, quatre boss, vagues, événements, objets, cartes, or, mutateurs, déroulé de partie, relances, forge en partie et enchantement (PR 492), signal de coop et forge de l'invité (PR 520) | — | — |
| `src/gameplay/pvp` | Règles, envois, économie ; partie, Fanal, bots, cadeaux, arène, duel (PR 497), entrée à l'accueil (PR 535), contour d'équipe et fin en scène (PR 543), forge dans les moitiés et sol (PR 555), écarts réglés (PR 562, 564), partie en ligne (PR 563) | — | — |
| `src/net` | Poignée de main, instantanés, prédiction, réplique, reprise, ouverture de port, compte de l'équipe (PR 520), partie vue par l'invité (PR 541), alliés, tombes, objets et carrière des parties en ligne (PR 546) ; Débordement en ligne, hôte et invité (PR 563) | — | — |
| `src/levels` | La Fonderie et son nouveau décor (PR 529), Radôme, porte de forge, tas du Recycleur, tutoriel, entraînement, hub (492), arène PvP (497), Cour des Astres Morts, observatoire et portails de vague (PR 522) | — | — |
| `src/ui` hors PvP | HUD, cartes, fiche, pause, fin de partie, options, crédits, chargement, accueil, sauvegarde, forge (492) ; salon en ligne, reconnexion et dessin du signal de coop (PR 532, reliés au réseau par la PR 520) ; étal en écran, crédits Unreal, aide des touches (U84 à U96) ; écran de l'invité en ligne au niveau du solo (PR 559) | — | — |
| `src/ui/pvp` | HUD, salon, cartes en bande, fin (PR 497) | — | — |
| `src/core` | Sauvegarde, suspension et reprise de partie, réglages, touches, sons, musique, retours de coup | — | — |
| `src/vfx` | Effets des héros, des ennemis, des boss et effets AAA (PR 493, 523, 526) | — | — (`src/vfx` revu fichier par fichier : le reste est porté sous d'autres noms, ou vient avec les portails de vague) |

## La réécriture est complète quand

1. ~~Le Débordement en ligne est intégré.~~ Fait (PR 563).
2. ~~La comparaison finale avec Godot, système par système, ne laisse plus d'écart non décidé.~~ Fait (contrôle AAA, 24/12, tête 3a4e0538). Ouverts, hors portage : R80 pour Brèche seule (Rempart à refaire, R83 à R85 ; l'éclat de Sévère est intégré, PR 566), T05 et U23 (images peintes).
3. Tout compile sur le PC et une partie complète se joue avec chaque héros, sur chaque arène.

Restent hors du compte : Manches de la Faille (PR 455, pas dans `main`) et l'éditeur de tests Godot.
