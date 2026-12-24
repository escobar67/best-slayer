# Relecture AAA — PR 546, coop en ligne (commits 9a97f20f7 et 718a84474)

Limites : rien n'a été compilé ni vu dans Unreal. Tests hors moteur : net 62/62, vfx 31/31, hud 18/18, net_garde 1/1. E90 et V89 sont en plus mesurés par un essai ajouté dans une copie (serveur et invité simulés, allers de 15, 40 et 75 ms). Chemins relatifs à `unreal/BestSlayer/Source/BestSlayer/`.

## État des cinq défauts

| Défaut | Hôte | Invité | Preuve |
|---|---|---|---|
| E69 effets et sons des alliés | tenu | **partiel** | Hôte : `Private/Net/BSNetHostWorld.cpp:349`, part appliquée `BSVfxWorld.cpp:1531-1535, 1600`. Invité : `BSNetGuestWorld.cpp:267` ; coups, compétences et impacts suivis, mais ultimes refusés (E90), impact en avance (V89), effets d'objets absents (V90) |
| U75 allié à terre | tenu | tenu | `BSNetTomb.cpp` (stèle et faisceau à la couleur du joueur), `BSNetOverlayWidget.cpp:200-290, 342-383` (nom, distance, flèche de bord) |
| U76 allié debout hors champ | tenu | tenu | Même fichier : chevron discret, sans texte ; non affiché quand on est soi-même à terre |
| E71 esquive en retard dans les zones fixes | sans objet (pas de retard) | tenu | `BSNetFixedZone`, `BSNetFairPlay.h` (`Step`). Les coups qui se déplacent gardent la règle N-42 |
| E72 garde parfaite de la Brèche | inchangé (avance nulle) | tenu | `BSBrecheKit.cpp:1162`, `BSNetFairPlay.cpp:13-27`, `BSNetHostWorld.cpp:554-575` |

« Tenu » vaut pour la lecture du code et les tests hors moteur. La lisibilité de U75, U76 et E69 reste à voir sur PC.

## Sensations de l'invité (E71, E72) : 7/10 (lu dans le code)
Une zone fixe quittée à temps sur l'écran de l'invité ne blesse plus, et la garde parfaite garde sa fenêtre de 0,15 s jusqu'à environ 185 à 220 ms d'aller-retour. Le solo et l'hôte ne changent pas.
Note plafonnée : jamais joué à deux dans le moteur.

## Ce que l'on voit et entend des alliés (E69) : 6,5/10 (lu dans le code)
Chez l'hôte, la chaîne est complète et bien dosée. Chez l'invité, le moment le plus spectaculaire, l'ultime d'un allié, ne se joue pas.

- [P1][certain] **E90 — L'ultime d'un allié ne se joue jamais sur l'écran d'un invité** — L'hôte consomme la jauge au lancement. L'instantané qui l'annonce vide est appliqué dès son arrivée (`Private/Net/BSNetReplica.cpp:136-142`, puis `BSNetHeroDriver.cpp:510-517`), alors que la trame qui appuie sur l'ultime attend l'heure d'affichage (`BSNetReplica.cpp:441-445`). Le kit de la marionnette trouve donc une jauge vide et refuse : `BSSevereKit.cpp:1212`, `BSDemain9Kit.cpp:1944`, `BSBrecheKit.cpp:1612`, `Private/Combat/BSFantassinKit.cpp:734`. La protection `GaugeHold` (`BSNetHeroDriver.cpp:257-264`) ne s'arme que si la jauge est encore pleine à cet instant. Preuve : à l'essai, la jauge vide arrive 67 à 117 ms avant la trame, et vaut 0 à l'appui dans les 9 cas ; le refus des kits est lu dans le code. Restent visibles les étoiles d'impact. Le défaut existait avant la PR, mais N-49 annonce les ultimes « chez l'hôte comme chez l'invité ». Godot : `hero_life.gd:125-140` applique aussi la jauge tout de suite ; non essayé. Correction attendue : retarder la jauge d'une marionnette jusqu'à l'heure d'affichage, ou remplir la jauge quand sa trame porte Ultimate. Critère de réussite : un test à 30, 80 et 150 ms d'aller-retour où chacun des quatre kits marionnettes lance son ultime une seule fois ; une capture chez l'invité des quatre ultimes alliés.
- [P2][certain] **V89 — L'impact d'un allié s'affiche avant son geste chez l'invité** — `BSNetReplica.cpp:235-238` montre le coup à la réception du lot, alors que positions et trames sont retardées d'environ 100 ms. Étoile, son et recul de l'ennemi partent donc avant la lame. La PR rend ce décalage visible (`BSNetGuestWorld.cpp:1532-1541`). Preuve : pour un coup porté 100 ms après l'attaque chez l'hôte, l'invité le voit 0 à 33 ms après. Godot : non comparé sur ce point. Correction attendue : mettre en attente les coups des autres joueurs jusqu'à l'heure d'affichage de leur lot ; ses propres coups restent immédiats. Critère de réussite : écart attaque-impact identique à celui de l'hôte, à 50 ms près, à 30, 80 et 150 ms.
- [P3][certain] **V90 — Les effets d'objets d'un allié manquent chez l'invité** — `TakeItem` n'est appelé que pour son propre héros (`BSNetGuestWorld.cpp:945-960`), alors que l'hôte les montre (`BSNetHostWorld.cpp:1440`). Il ne reste qu'une étoile et un son. Preuve : lecture du code. Godot : non comparé sur ce point. Correction attendue : transmettre les objets des alliés à leur marionnette pour l'affichage seul, ou noter l'écart dans N-49. Critère de réussite : les lames d'orage d'un allié se voient chez l'invité, sans dégât en double.

## Repères et HUD (U75, U76) : 7/10 (lu dans le code)
La hiérarchie est bonne : allié à terre en priorité, allié debout discret, menaces évitées par les noms.
À regarder sur PC, sans défaut établi : chevron d'allié à environ 43 px des flèches de menace ; signaux d'équipe non évités au bord ; faisceau sur sol clair ; pas de lueur au sol pour le rayon de relève, contrairement à Godot `revive_marker.gd` (assumé dans N-50).

## Règles, triche et solidité : 7/10 (lu dans le code)
Aucune régression trouvée : solo intact, pas de dégât ni d'effet en double, héros absent ou revenant géré, quatre joueurs couverts, environ 660 o/s de plus par invité pour les trames de l'hôte (estimation).
Réserve : un tricheur peut gonfler son retard mesuré (`BSNetHostSession.cpp:1073-1087`), mais le gain est borné à 250 ms (355 ms pour la garde). Il gagne du temps pour sortir d'une zone, pas l'invulnérabilité.

## Ce qui est déjà bon
- Les marionnettes ne peuvent blesser personne, et les coups prédits ne sont pas rejoués à la confirmation.
- Les effets alliés passent sous les dangers : priorité, lumières et flashs réduits, aucune secousse.
- La faveur au défenseur est bornée, testée et nulle en solo.

## Avis de fusion
Fusion possible : la PR n'introduit pas de régression trouvée et améliore les cinq points. Ne pas fermer E69 : E90 est à corriger avant la fusion si possible, sinon juste après, avec V89. Compilation Unreal et partie à deux à faire sur PC.
