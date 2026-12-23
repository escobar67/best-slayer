# T7 — Effets AAA (commit 32a9c4a0, lot fusionné par 7843d200)

| N° | Verdict | Preuve |
|---|---|---|
| B03 | partiel | Bord rongé, matière par pattern, rideau de lumière (`BSAaaZone::Curtain`, `ZONE_SHAPE`). Mais sur la planche `t7-effets-zones.jpg` le disque rouge et la couronne violette se lisent encore comme un disque et un anneau propres. |
| B04 | tenu | Le bord de `ZONE_SHAPE` ne déborde plus que vers l'extérieur : le trait dessiné n'est jamais plus petit que la zone qui frappe. |
| B07 | tenu | `StepForeman` suit `GetHookPoint` et `GetWhirlPoint` : chaîne, crochet et masse visibles en vol, mais gris et maigres (V33). |
| B10 | tenu | Couloir du laser calé sur `GetJetWidthCm()*0.5` (4,5 m), front compris ; cœur blanc dans du vert, lisible. |
| B11 | tenu | Moments `Toad` appelés par `BSCrapaud.cpp:253, 319, 453, 586, 597, 668, 743` ; éclaboussures nettes, atterrissage plus modeste. |
| B12 | tenu | Réticule tracé par `FBSAaaLaser`, refermé au verrouillage, et son `bos_mere_crachat_lock`. |
| B13 | tenu | Filets d'aspiration et gueule ouverte (`DrawGlow`) visibles sur l'aperçu. |
| B14 | tenu | `BSMatchBosses.cpp:121` charge le modèle d'œuf (sphères de repli s'il manque) ; crachats et rayon ont leur matière. |
| B15 | tenu | `StepRecycler` dessine les bandes exactes, les tambours, les étincelles et le son ; très lisible sur l'aperçu. |
| B16 | tenu | `BSRecycleurProps.cpp:162, 223` : `ScrapBreak` casse la pièce et cache le maillage aussitôt. |
| B17 | tenu | `StepRecyclerHeart` : aimant, surchauffe, vapeur, cœur ouvert et son `recycleur_vapeur`. Lignes d'aimant très fines (V33). |
| C05 | ouvert | `bReadDodge` lu seulement par le son et la manette (`BSMatchHeroRig.cpp:626`, `BSAudioSubsystem.cpp:370`). `HandleHeroHurt` sort si le coup n'a pas porté. Aucune image. |
| C06 | partiel | Seules les planches animées se figent (`BSAaaWorld.cpp:444`). `Air.Step` (446), `ABSVfxWorld::Tick`, `ABSCombatFx::Tick` et `ABSMatchFx::Tick` avancent. |
| C07 | ouvert | Aucun écrasement ni étirement d'un héros à la ruée, au saut ou à l'atterrissage ; seuls ennemis et boss en ont. |
| E02 | tenu | `BSEnemyBase.cpp:659` appelle `EnemyHit` : éclat du corps et écrasement, quel que soit le héros. |
| E07 | tenu | Le Tank joue `ShieldBlock` et un son. Il reste des étincelles de blessure : V28. |
| E11 | tenu | Liseré argent permanent (`UBSEliteComponent::IsPromoted`, `StepBodies`). |
| E19 | ouvert | `BSMatchMarker.cpp:116-268` : coffre, autel, Marchand, convoi et Faille toujours en cylindres, sphères et cubes ; aucun modèle chargé. |
| H06 | partiel | Les croissants ont maintenant une gerbe de feu, plus forte au finisher, par la réponse commune. `SevereHit`, orienté, reste réservé au projectile renvoyé (`BSVfxWorld.cpp:1066`). |
| V01 | partiel | Réponse par matière et par poids bien faite, mais jamais reçue par le Fantassin en partie : V26. |
| V02 | tenu | `BSAaaRecipes::SwordArc` appelé par `BSCombatFx::HandleCombatEvent` ; arc net, un peu lisse. |
| V03 | partiel | Portée ramenée à 210 cm (`HitLightRangeCm`) ; force inchangée à 12 candelas (`presentation.json:396`). Les 10 % de sol teinté ne sont pas prouvés hors moteur. |
| V04 | partiel | `breche_disc` et `breche_wave` : dalles, poussière et front coupé. `breche_guard`, `breche_swing`, `breche_ram` restent des croissants blancs lisses. |
| V05 | tenu | `Flash` sort en mode photosensible dans les deux acteurs ; option reliée en partie (`BSMatchHud.cpp:265`) et à l'entraînement. |
| V06 | tenu | `BSVfxFeedback.cpp` compte la priorité 1 ; test `VitalCompte` vert. |
| V07 | partiel | Couleur du héros pour les coups physiques des trois autres héros. Un coup élémentaire garde la couleur du type (FX-08). Le Fantassin n'a pas la réponse neuve. |
| V08 | tenu | `flare_alpha` lu (`BSCombatFxConfig.cpp:95`). |
| V11 | tenu | Battement final, éclat au coup, extinction ; une zone annulée part sans éclat. |
| V12 | tenu | `elite_feu` : foyers de tailles et places inégales ; `elite_foudre` : arcs brisés en l'air, sans racines. Vu sans le décalque de zone. |
| V13 | tenu | `furnace` : nappe continue, plaques sombres, distincte des flammes de Sévère. La dernière image est très jaune, avec peu de croûte. |
| V14 | partiel | Blocs, pierres, éclats et colonne présents ; `boss_disc` et `tank_slam` lisibles. `ram_start` reste une petite étincelle puis une bouffée. |
| V15 | partiel | `StepOrbs` donne cœur, enveloppe et traîne à chaque tir. Sur l'aperçu l'orbe est petite et sa traîne courte ; la tache au sol de moins d'un mètre n'est pas prouvée. |
| V17 | tenu | `FBSVfxSim::AddParticle` remplace d'abord l'ambiance. |
| V19 | partiel | Silhouettes maintenant distinctes (éventail, plaques, ailes, chaîne). Danse, lame de tempête, frappe armée, éventail et chaîne gardent un cœur blanc saturé ; les 8 testeurs sur 10 ne sont pas prouvés. |
| V20 | tenu | Turquoise, acier et ivoire : plus d'orange ni de bleu de danger sur les objets. |
| V21 | tenu | Limite de foule : 2 effets complets, 6 visibles ; toutes les formes comptées. |
| V22 | partiel | Morts fondues (0,15 s, 2,5 m) et plus d'orange. Sur `objet_foule`, cinq croissants presque blancs restent séparés et voisins. |
| V23 | tenu | Second souffle ivoire en forme d'ailes, très reconnaissable. |
| V24 | tenu | Relance toutes les 0,2 s pour 0,62 s de vie : trois couches se recouvrent. Calcul seulement ; aucune vidéo. |

Bilan : 25 tenus, 11 partiels, 3 ouverts, sur 39.

Limite commune : rien n'a été vu dans Unreal. « Tenu » veut dire « code relu jusqu'à l'appel en partie, et aperçu quand il existe ».

## Effets de combat et des héros : 5/10 (aperçu hors moteur)

La réponse aux coups (métal, chair, pierre, quatre poids) est le bon saut de qualité, avec des arcs d'épée élégants. Mais le héros vedette ne la reçoit pas en partie, et le gel d'image reste sale : loin de la netteté d'Hades II.

- [P1][certain] **V26 — Les coups du Fantassin n'ont pas les nouveaux impacts en partie** — le joueur ne voit que les anciennes étincelles, la lumière et le chiffre, plus l'éclat du corps des ennemis ; ni planche animée, ni matière, ni éclat de critique, ni éclat du boss. C'est même moins qu'avant : l'ancienne étoile est éteinte. Preuve : `ABSMatchFantassin` porte un `UBSMatchHeroRig` (`BSMatchHeroes.cpp:33`). Donc `BSAaaWorldHits.cpp:405-408` n'écoute pas `OnHitLanded` et attend `Rig->OnHit` (413). Or `HandleFantassinHit` (`BSMatchHeroRig.cpp:543-549`) ne diffuse jamais `OnHit` ; les seules diffusions sont lignes 522, 531, 540 et 563 (Sévère, Demain-9, Brèche, objets). L'étoile est coupée par `BSCombatFx.cpp:306`. Même chose à l'entraînement et au tutoriel. Godot : `src/vfx/hit_impact.gd`. Correction attendue : brancher `OnFantassinHit` aussi quand il y a un volant. Ne pas diffuser `Rig->OnHit` sans précaution : `ABSMatchFx` l'écoute aussi (`BSMatchFx.cpp:110`) et pourrait doubler étincelles et chiffres. Critère de réussite : en partie, un coup léger, un critique et un finisher du Fantassin donnent trois images différentes, avec un seul chiffre ; test automatique sur `ABSMatchFantassin`.
- [P2][certain] **V27 — Une partie des effets avance pendant le gel** — la planche se fige, les étincelles et l'arc glissent : le coup se désassemble. Preuve : C06. Godot : `vfx/aaa/fx_freeze.gd`. Correction attendue : un même gel pour `Sim`, `Air` et les deux anciens acteurs. Critère de réussite : deux images d'un gel montrent les mêmes étincelles.
- [P2][certain] **V28 — Un coup paré montre aussi une blessure** — étincelles d'impact et lumière s'ajoutent à la parade du Tank, contre la décision FX-09. Preuve : `HeroStruck` s'arrête bien sur `BlockedBy`, mais `BSCombatFx.cpp:307-309` et `ABSMatchFx::ShowHit` ne regardent pas la parade. Correction attendue : même test dans les deux acteurs. Critère de réussite : coup de face sur le bouclier, aucune étincelle de blessure.
- [P3][probable] **V29 — Doublons sur un coup et sur une mort** — pour les trois autres héros, anciennes étincelles, nouvelle matière et planche partent ensemble ; à la mort s'ajoutent gerbe, recette, planche et cendres. Preuve : `ABSMatchFx::ShowHit` et `HeroStruck` sur le même `OnHit` ; `BSCombatFx::DeathBurst`, `BSAaaRecipes::Death`, `BSDissolveSkin`. Aucun aperçu ne les montre ensemble. Correction attendue : une planche d'aperçu combinée, puis retirer les couches en trop. Critère de réussite : silhouette de l'ennemi lisible pendant un combo à dix ennemis.
- C05, C07, H06, V03, V04 et V07 : voir le tableau.

Ce qui est déjà bon : arc ouvert de l'épée, éclats de matière bien séparés, tempête du Fantassin spectaculaire, silhouette du héros à travers les obstacles.

## Zones de danger : 6/10 (aperçu hors moteur)

Le langage est clair : rouge, vert acide, orange, bleu et violet se distinguent, avec début, urgence et fin. Le contour reste trop géométrique face à la règle « sol sans cercles ».

- [P2][certain] **V30 — Contours encore circulaires** — disque rouge, plaque orange à 10 m, flaque acide ronde et couronne violette se lisent comme des formes parfaites. Preuve : `t7-effets-zones.jpg` ; `ZONE_SHAPE` n'ondule que vers l'extérieur. Correction attendue : grandes échancrures de lumière, base du rideau coupée, zone qui blesse inchangée. Critère de réussite : sur une image floutée, aucun cercle complet.
- [P3][certain] **V31 — Dégâts continus : clignotement plus rapide que prévu** — un ennemi dans une flaque refait un éclat toutes les 0,15 à 0,17 s au lieu de 0,22 s (FX-16). Preuve : `SoftAt` vit dans `FBody` (`BSAaaWorld.h:205`), retiré dès la fin de l'éclat et de l'écrasement (0,143 et 0,15 s), avant le test de `BSAaaWorldHits.cpp:248`. Correction attendue : garder le corps jusqu'à 0,22 s. Critère de réussite : test de deux touches à 0,18 s, un seul éclat.
- [P3][certain] **V32 — Matériau de zone absent : rechargement à chaque image** — pas de damier, mais plus de zone au sol et un essai de chargement répété. Preuve : `ShowDecal` relance `LoadObject`. Correction attendue : un seul essai et un message. Critère de réussite : une seule ligne au journal.

Ce qui est déjà bon : limite exacte, éclat réservé au coup parti, foudre d'élite sans racines.

## Effets des boss : 6/10 (aperçu hors moteur)

Les trois boss traités ont enfin leurs moments propres et calés sur les vraies distances. Les matières restent modestes à côté d'un colosse de Returnal ou Diablo IV.

- [P2][probable] **V33 — Chaîne, crochet et aimant trop maigres** — gris sur sol gris, traits fins : le danger se perd dans la mêlée. Preuve : planches `aaa/planche_02` et `planche_06`. Correction attendue : arête chaude et poussière au passage, traits d'aimant plus épais. Critère de réussite : lisibles à 15 m avec 20 ennemis.
- [P3][probable] **V34 — L'Astrarique reste en retrait** — aucune étape ni recette à lui dans `BSAaaWorldBoss.cpp` ; il garde ses anciens effets (`astral_laser` : une rangée d'aiguilles violettes régulières). Correction attendue : au moins une matière de Faille pour son laser. Critère de réussite : ses moments ont le niveau des trois autres.
- V14 (départ du Bélier trop faible) : voir le tableau.

Ce qui est déjà bon : laser de la Mère-Crachat, aspiration, coulée du fourneau.

## Effets d'ambiance et d'objets : 6/10 (aperçu hors moteur)

Les objets ont quitté les couleurs de danger, avec des silhouettes propres. Le blanc domine encore la famille lame, et les objets d'événement restent des formes brutes.

- [P2][certain] **V35 — Objets et Fantassin partagent le même turquoise** — carnage, éclats, résonance et pas de foudre ont la teinte de ses propres coups ; on ne sait plus si l'objet a agi. Preuve : `vfx.json:70-72` (`#5fb3a8`, `#58e6cc`, `#7fe8d6`) et planches `objet_carnage`, `fantassin_tempete`. Correction attendue : une matière ou une seconde teinte propre aux objets. Critère de réussite : objet et coup reconnus côte à côte sur image fixe.
- E19, V19 et V22 : voir le tableau.

Ce qui est déjà bon : second souffle en ailes ivoire, plaques de fer mat, limite de foule.

## Décisions FX

FX-09 (V28) et FX-16 (V31) ne sont pas tenues par le code. FX-05 est vraie pour la limite, trop optimiste pour « jamais un trait parfait ». Rien trouvé contre les autres ; je n'ai pas prouvé chacune en jeu.

## Régressions cherchées

- Matériau ou planche absent : message et pas d'effet, jamais de damier. Le script du matin crée tous les matériaux du lot (`matin.ps1:160`).
- Quatre héros : défaut V26 pour le Fantassin. Tutoriel et entraînement : le monde AAA y est créé, avec le même défaut.
- Pause : les acteurs ne tournent pas en pause, d'après le code seulement.
- 30, 60, 144 images par seconde : non mesuré. Coût à 60 ennemis : non mesuré ; les maillages sont renvoyés à chaque image et leurs tampons ne rétrécissent pas.

## Essais lancés

- `run.sh aaa` : 11 sur 11. `run.sh vfx` : 22 sur 22. `check-engine.sh` : 348 fichiers, 0 erreur.
- Aucun de ces essais n'attrape V26.
- `check_materials.py` : 0 erreur, mais 41 nœuds de shader **non compilés** (outil absent). La compilation des matériaux dans Unreal n'est donc pas prouvée.

## Ce que les planches ne montrent pas

Vrais modèles, lumière et flou d'Unreal, foule réelle, plusieurs systèmes sur le même coup, son, pause, fluidité et coût graphique.

Planches jointes : `t7-effets-zones.jpg`, `t7-effets-impacts.jpg`, `t7-effets-annonces-chocs-objets.jpg`.
