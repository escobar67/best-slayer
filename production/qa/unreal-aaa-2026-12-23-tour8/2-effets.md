# T8 — Reprise des effets de combat (PR 523, tête 5a08bca6)

**Bloquant pour la fusion : non.** Aucun P0 ni P1. Le défaut majeur du tour précédent (V26) est réglé. Rien n'a été vu dans Unreal : « tenu » veut dire « code suivi jusqu'à l'appel en partie, et aperçu quand il existe ».

Chemins : `…/Private` = `unreal/BestSlayer/Source/BestSlayer/Private`.

## Verdict par numéro

| N° | Verdict | Preuve |
|---|---|---|
| V26 | tenu | `Vfx/BSAaaWorldHits.cpp:426` écoute toujours `OnHitLanded`, volant ou non. `Match/BSMatchHeroRig.cpp:544-550` ne rediffuse pas ce coup : un seul chiffre (`BSCombatFx::HandleHitLanded`), pas de seconde gerbe. Les coups d'objets passent par l'autre chemin (`:552-564`) et ne reviennent pas par `OnHitLanded`. Entraînement et tutoriel : `ABSTrainingFantassin` hérite de `ABSMatchFantassin`. |
| V27 | tenu | Un seul état : `ABSAaaWorld::IsHitstop` (`BSAaaWorldHits.cpp:370`), lu par `BSCombatFx::Tick`, `BSMatchFx::Tick`, `BSVfxWorld.cpp:1447`, `Air.Step` et les planches. Pas de blocage possible : la fin du gel est une heure réelle avec budget, qui passe aussi en pause ; un héros détruit ou changé n'est plus consulté. Zones, ondes et alertes continuent exprès. |
| V28 | **partiel** | Fantassin : tenu. Il reste deux fuites : voir V37. |
| V29 | partiel | Anciennes étincelles et gerbe de mort coupées quand la matière neuve existe (`BSCombatFx.cpp:308, 335` ; `BSMatchFx.cpp:155`). La planche combinée demandée (dix ennemis, combo) n'existe pas. Sévère cumule encore entaille, langue de feu, planche élémentaire et lumière. |
| V30 | partiel | Sol sombre jusqu'à la limite : aucune surface vide pendant l'annonce et le coup (mesure ci-dessous). Mais rouge, flaque et couronne se lisent toujours comme disque et anneau complets. Une flaque qui sèche ment : V36. |
| V31 | tenu | Corps gardé 0,22 s (`BSAaaWorldHits.cpp:213, 251`). |
| V32 | tenu | Un seul essai, un seul message (`BSAaaWorld.cpp:671-677`). |
| V33 | partiel | Chaîne nette, arête rouge et poussière au passage. Le crochet et la masse, qui blessent, restent gris sur gris. Aimant épais, mais blanc : V39. |
| V34 | tenu | `AstralBeam` lancé toutes les 0,07 s pendant le tir (`BSAstrariqueVisuals.cpp:725-734`), violet, sur la largeur exacte. Ses autres moments n'ont pas changé. |
| V35 | partiel | Palette os et argent très distincte (`vfx.json`). Mais chaque ennemi touché par un objet reçoit encore l'entaille **turquoise** du Fantassin : `HandleItemHit` diffuse `OnHit` (`BSMatchHeroRig.cpp:564`), `OnRigHit` appelle `HeroStruck` avec `HeroColor` (`BSAaaWorldHits.cpp:544, 521, 537`). |
| C05 | tenu | Seulement si `bReadDodge` : coup réellement évité, pendant la ruée, hors dégâts continus, une fois par ruée (`BSHeroCombat.cpp:1217`, `BSHeroBody.cpp:301`). Quatre héros, héros local seulement. Même volant au tutoriel et à l'entraînement. |
| C06 | tenu | Voir V27. |
| C07 | partiel | Ruée et atterrissage faits. Capsule, portée et coups intacts : seule l'échelle du modèle bouge. L'échelle revient dans tous les cas lus : geste coupé par un autre, changement de héros (`:462-465`), agrandissement par une transformation (multiplication, `BSMatchAura.cpp:52`). Lames volantes intactes. Il manque l'étirement du **saut** (`player.gd:754` : 0,85 / 1,2), du piqué et de l'ultime. Effet de bord : V38. |
| H06 | tenu | Langue de feu orientée, plus haute au final (`BSAaaWorldHits.cpp:545-550`), mais aussi sur un coup paré (V37). |
| B03 | partiel | Comme V30 : matière bien plus riche, contour encore circulaire. |
| V04 | partiel | Onde et disque réussis (pierre taillée). `breche_swing`, `breche_guard`, `breche_ram` sont découpés, mais les morceaux restent des feuilles blanches lisses ; la garde ressemble à six petites lampes. |
| V07 | tenu | La clé lue n'existait pas ; c'est maintenant `impact.hero_colors` (`assets/data/feedback.json:346`), avec message si absente. Un coup élémentaire garde sa couleur (FX-08). |
| V14 | tenu | `ram_start` : mur de poussière derrière lui, blocs, appui rouge. Se lit à distance. |
| V15 | partiel | Traîne plus longue et plus large, orbe à 1,35. L'orbe reste petite à 10 m ; tache au sol toujours non prouvée. |
| V19 | partiel | Énergie baissée, silhouettes distinctes. Danse, lame de tempête, chaîne, pas de foudre et frappe armée gardent un cœur blanc. |
| V22 | partiel | Plus d'orange, mais `objet_foule` montre encore trois croissants et une quinzaine de flammèches presque blanches. |
| V03 | ouvert | Non repris, confirmé (`presentation.json` inchangé). |
| E19 | ouvert | Non repris, confirmé (`BSMatchMarker.cpp` inchangé). |

Sur les 21 annoncés : 10 tenus, 11 partiels, 0 ouvert.

## Nouveaux défauts

- [P2][certain] **V36 — La flaque acide qui sèche blesse là où le sol paraît propre** — pendant ses 1,7 dernières secondes (sur 6), la flaque de la Mère-Crachat se troue, mais tout son disque continue de blesser. Le joueur se croit sauf et perd de la vie. Défaut antérieur à cette PR, non traité. Preuve : `BSMatchBody.cpp`, boucle `GetPuddles` (`Release` monte jusqu'à 0,6 dès 72 % de la vie) ; dégâts jusqu'au bout sur tout le rayon (`BSCrapaudLogic.cpp:246-261`, `BSCrapaud.cpp:334-338`). Mesuré avec la formule du matériau : sol totalement nu sur 12 %, puis 29 %, 47 % et enfin 65 % de la surface. Correction attendue : ne retirer la matière qu'après le dernier dégât, ou arrêter les dégâts au début du séchage. Critère de réussite : tant qu'elle blesse, moins de 2 % de sol nu.
- [P2][certain] **V37 — Coup paré : deux fuites** — (a) le croissant de Sévère arrêté par le bouclier allume quand même une langue de feu et une étoile : `OnRigHit` joue `SevereHit` (`BSAaaWorldHits.cpp:545`) sans regarder `WasBlocked`. (b) si deux Tanks parent dans la même image, seul le dernier est retenu (`BlockedBy`, une seule place, `:264`) alors que Brèche et Sévère annoncent leurs coups en fin de calcul (`BSBrecheComponent.cpp:521`, `BSRosterKitComponent.cpp:382`). Le premier Tank montre donc une blessure. Correction attendue : tester `WasBlocked` avant `SevereHit` ; garder la liste des pareurs de l'image. Critère de réussite : balayage de Brèche sur deux Tanks de face, deux parades et aucune entaille ; croissant sur bouclier, aucune flamme.
- [P3][certain] **V38 — Les boucliers de Brèche gonflent de 25 % à chaque ruée** — `BSRosterPresenter.cpp:463` prend la largeur du modèle comme taille des remparts ; cette largeur est maintenant écrasée pendant 0,25 s. Remparts à 1,25 à la ruée et 1,2 à l'atterrissage, dans les trois sens, alors que le corps se tasse. Affichage seul. Régression de cette PR. Correction attendue : lire la taille de repos, pas la taille du moment. Critère de réussite : taille des remparts constante pendant la ruée.
- [P3][certain sur l'aperçu] **V39 — L'aimant du Recycleur est devenu blanc** — les filets élargis (5 à 9 cm, énergie 2,2) se rejoignent en faisceaux blancs saturés ; ils se confondent avec les effets d'objets. Preuve : `t8-effets-boss-objets.jpg`, `BSAaaExtra.cpp`, `MagnetLines`. Correction attendue : garder l'épaisseur, baisser l'énergie, teinter l'acier. Critère de réussite : aucun blanc pur hors des têtes.

## Combat et héros : 6/10 (aperçu hors moteur)
Léger, critique et final se distinguent enfin, l'esquive dorée est belle et lisible. Brèche reste en dessous (feuilles blanches), et la mort est surtout un nuage de confettis turquoise. Loin de la netteté d'Hades II.

## Zones de danger : 6/10 (aperçu hors moteur)
Matières riches, couleurs respectées, limite honnête à l'annonce. Le contour reste un disque ou un anneau, contre la règle « sol sans cercles », et la flaque qui sèche trompe.

## Effets des boss : 6,5/10 (aperçu hors moteur)
Chaîne du Contremaître, départ du Bélier et rayon de l'Astrarique progressent nettement. Tête du crochet grise, aimant blanc ; le laser de la Mère-Crachat a toujours deux gros points blancs à ses bouts.

## Ambiance et objets : 6/10 (aperçu hors moteur)
Objets et Fantassin ne se confondent plus par leurs propres effets. Mais beaucoup de blanc, une foule brouillonne, et les objets d'événement restent des formes brutes (E19).

## Régressions et coût
- Une seule régression certaine : V38.
- Rideau de zone, mesuré hors moteur : 23 microsecondes pour une zone de 6 m (22 avant), 806 sommets (737 avant). Sans conséquence.
- Les étincelles simples ne sont plus calculées en double. Le gel ne parcourt les effets qu'à son début.
- Garder les corps 0,22 s ajoute peu ; coût réel avec 60 ennemis, non mesuré.
- Flaque d'Élite : sa limite reste visible tant qu'elle blesse, bonne correction.

## Mesure de V30
Part de la surface dangereuse presque sans matière (couverture sous 4 %), 20 zones tirées par forme : disque, couronne et Élite 0 %, couloir 1 %, flaque installée 1 %. Seule la flaque qui sèche échoue (V36).

## Essais
- `run.sh aaa` : 12 sur 12. `run.sh vfx` : 22 sur 22. `check-engine.sh` : 350 fichiers, 0 erreur, 0 alerte.
- `check_materials.py` : 0 erreur, mais 41 nœuds de shader **non compilés** (outil absent).
- Le nouveau test `BSAaaWorldTest.cpp` ne tourne que dans Unreal : non lancé. Il compte aussi les coups parés, donc il n'attrape pas V37.

## Non prouvé
Vrais modèles, lumière et flou d'Unreal, effets superposés en foule, gel vu en mouvement, fluidité.

Planches : `t8-effets-zones.jpg`, `t8-effets-combat.jpg`, `t8-effets-boss-objets.jpg`.
