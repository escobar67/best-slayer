# Tour 11 : écrans de coop repris (PR 532, tête f06c3b22)

Relus par le fil de contrôle : différence avec la branche cloud, tests, 12 aperçus hors moteur (1080p, 4:3, 21:9). Rien vu dans Unreal : plafond 7.
Tests : menus 20/20, interface 12/12, match 33/33.

| Écran | Note | Reste |
|---|---|---|
| Porte et connexion | 7 | note de 18 px sous « Ouvrir un salon » (U40) ; vide au centre en 21:9 |
| Salon | 7 | rien de bloquant |
| Reconnexion et sorties | 6,5 | protection du héros pendant la coupure (U42), « Rejouer ensemble » (E42) : fil Réseau, PR 520 |
| Signaux dans le HUD | 7 | mouvement des marques à juger en jeu |
| Case de touche à vider | 7 | rien |

- Tenus : U34 à U39, U41, U43, U44, E43, E44, C48, C49.
- Partiels : U40, U42, E42.
- Vérifié dans le code : seules les sorties en ligne passent par la confirmation, le départ prévient le réseau, une fin de session voulue n'affiche pas « Connexion perdue », les marques évitent la barre de boss, l'annonce et le viseur.
- Condition côté réseau : chaque signal doit porter un `Id` non nul et stable, sinon la marque ne glisse pas et peut changer de côté.
