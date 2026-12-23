# Écarts AAA de la version Unreal

Liste tenue par le fil « Contrôler la qualité AAA de la version Unreal ». Seuil : rien n'est fini sous 8/10.
Tour 1, 2026-12-22, sur `claude/project-thread-4xk2a2-cloud` à `c84fbae5`. Huit relecteurs neufs, sans contexte du projet, un par domaine ;
les rapports complets (preuves fichier:ligne, référence Godot, critère de réussite) sont dans `unreal-aaa-2026-12-22/`.

**Limites.** Rien n'a été compilé ni lancé pour ce tour. Les seules images en jeu datent de `657336bf` (matin du 22/12) et ne montrent que le
Fantassin et le Contremaître dans la Fonderie, plus une image de Sévère en silhouette de secours. Aucun son n'a été entendu.
Un bloc jamais vu dans le moteur ne peut pas dépasser 7/10 : **aucun bloc ne peut être déclaré fini avant le retour du PC.**

## Notes

**Tour 2, 2026-12-23** (`unreal-aaa-2026-12-23/`), relectures neuves sur la branche de chaque fil, avant fusion :

| Lot | Note | Résultat |
|---|---|---|
| Sévère, `656150b4` (PR 495) | **6** | H02 et H04 tenus, H03 rouvert |
| Matières des personnages, `76c2380d` (PR 499) | **5** | R17, R18, R19, R21 rouverts |
| Sons de combat, `c41ffce8` (PR 496) | **5** | S03, S04 tenus ; S01, S02, S05 rouverts |
| Musique et ambiances, `c41ffce8` | **6** | S06, S09, S10 tenus |
| Interface sonore et mixage, `c41ffce8` | **6** | S12 tenu ; S13, S15, S17 rouverts |

Tour 1 :

| Bloc | Note | Base |
|---|---|---|
| Image d'ensemble et lumière en jeu | **5** | vu en jeu |
| Décor et surfaces de la Fonderie | **4,5** | vu en jeu |
| Arène du Radôme | **5,5** | aperçu hors moteur |
| Modèles et matières des personnages en scène | **6** | vu en jeu |
| Combat du Fantassin | **5,5** | images fixes vues en jeu ; sensations lues dans le code |
| Caméra et contrôles | **6** | cadrage vu en images fixes ; mouvement et manette lus dans le code |
| Animation | **5** | poses vues en images fixes ; transitions lues dans le code |
| Sévère | **5,5** | vu en jeu une seule fois, en silhouette de secours ; le reste lu dans le code |
| Demain-9 | **5,5** | lu dans le code |
| Brèche | **6** | lu dans le code |
| Contremaître | **5,5** | vu en jeu |
| Mère-Crachat | **3** | lu dans le code |
| Grand Recycleur | **4,5** | lu dans le code |
| Astrarique | **6,5** | lu dans le code |
| Arrivées, chute des boss et fin de partie | **6,5** | lu dans le code |
| Ennemis de base | **5,5** | vu en jeu, partie courte |
| Élites et affixes | **5,5** | lu dans le code |
| Vagues et apparitions | **5,5** | lu dans le code ; rythme vu en partie courte seulement |
| Partie complète, cartes, progression, butin, objets | **5,5** | lu dans le code |
| Impacts et attaques des héros | **5,5** | Fantassin vu en jeu ; Sévère, Brèche, Demain-9 : aperçu hors moteur |
| Ennemis, boss et zones de danger | **4,5** | Contremaître et orbes vus en jeu ; le reste aperçu hors moteur ou lu dans le code |
| Effets d'objets | **6** | aperçu hors moteur, jamais vus dans le moteur : plafond 7 |
| Sons de combat (héros, ennemis, boss, objets) | **5** | lu dans le code |
| Musique adaptative et ambiances | **5** | lu dans le code |
| Interface et mixage (priorités, voix, atténuation, ducking) | **6** | lu dans le code |
| HUD de combat et de partie | **6** | HUD de combat vu en jeu ; HUD de partie lu dans le code |
| Écran des cartes et offres | **6** | aperçu hors moteur et code |
| Accueil, choix du héros, pause, options, fin de partie | **6,5** | aperçu hors moteur et code |
| Hub | **5** | aperçu hors moteur et code |

## Suivi

États : `ouvert` → `corrigé (commit)`, posé par le fil propriétaire → `revérifié` ou `rouvert`, posé par ce fil après une relecture neuve.
« À revoir en jeu » = déjà traité dans le code, image nouvelle nécessaire. Les doublons entre relecteurs sont regroupés sur un seul numéro.
Colonne « Vérifié » : `oui` = chemin du code relu une seconde fois par ce fil ; vide = constat du seul relecteur.

### P0 : bloque une partie

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [E13](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Un ennemi passé sous le sol peut bloquer la dernière vague | Élites et vagues | probable | oui | ouvert |

### P1 : nettement sous AAA

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [B10](unreal-aaa-2026-12-22/4-boss.md) | Couloir du laser trois fois trop étroit | Effets | certain | oui | ouvert |
| [B15](unreal-aaa-2026-12-22/4-boss.md) | Broyeurs du bord invisibles | Effets | certain | oui | ouvert |
| [C02](unreal-aaa-2026-12-22/2-combat.md) | Ultime « Tempête dévorante » absent | Intégration | certain | oui | ouvert |
| [C01](unreal-aaa-2026-12-22/2-combat.md) | Estoc chargé absent | Intégration | certain | oui | ouvert |
| [C03](unreal-aaa-2026-12-22/2-combat.md) | Le héros vise à gauche du viseur | Héros (caméra, entrées) | certain | oui | ouvert |
| [C16](unreal-aaa-2026-12-22/2-combat.md) | Animateurs portés coupés dans le jeu normal | Intégration | certain | oui | ouvert |
| [E15](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Mutateurs tirés mais jamais annoncés, et appliqués à moitié | Déroulé de partie | certain | oui | ouvert |
| [E17](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Transformations et Éveils jamais déclenchés | Déroulé de partie | certain | oui | ouvert |
| [E14](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Trois types d'ennemis sur sept n'apparaissent jamais | Élites et vagues | certain | oui | ouvert |
| [B03](unreal-aaa-2026-12-22/4-boss.md) (= V09) | Les zones au sol restent des cercles plats | Effets | certain | oui | ouvert |
| [V11](unreal-aaa-2026-12-22/6-effets.md) | L'annonce ne dit ni « maintenant » ni « c'est fini » | Effets | certain | oui | ouvert |
| [E01](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Aucune barre de vie au-dessus des ennemis | Interface | certain | oui | ouvert |
| [E02](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Aucun éclat ni écrasement sur l'ennemi touché | Effets | certain |  | ouvert |
| [E03](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Le Tank frappe sans zone au sol | Élites et vagues | certain | oui | ouvert |
| [U01](unreal-aaa-2026-12-22/8-interface.md) | Chiffre de vie ivoire sur barre ivoire | Interface | certain | oui | ouvert |
| [U15](unreal-aaa-2026-12-22/8-interface.md) | La manette change de sens entre le hub et la partie | Hub et forge | certain | oui | ouvert |
| [U08](unreal-aaa-2026-12-22/8-interface.md) | Page Commandes fausse en partie complète | Sauvegarde et réglages | certain | oui | ouvert |
| [B01](unreal-aaa-2026-12-22/4-boss.md) (= S01) | Les sons propres à chaque attaque ne sont jamais joués (Contremaître, Crapaud, Recycleur) | Son | certain | oui | **rouvert** (c41ffce8) |
| [B02](unreal-aaa-2026-12-22/4-boss.md) (= S02) | Les coups au sol sont muets (Contremaître, Crapaud, Recycleur) | Son | certain | oui | **rouvert** (c41ffce8) |
| [R17](unreal-aaa-2026-12-22/1-rendu.md) | Ennemis gris plâtre | Modèles | certain |  | **rouvert** (76c2380d) |
| [R01](unreal-aaa-2026-12-22/1-rendu.md) | Ciel bleu saturé et vide | Fonderie | certain |  | ouvert |
| [R02](unreal-aaa-2026-12-22/1-rendu.md) | Air immobile | Fonderie | certain |  | ouvert |
| [R08](unreal-aaa-2026-12-22/1-rendu.md) | Vasques sans flamme | Fonderie | certain |  | ouvert |
| [R07](unreal-aaa-2026-12-22/1-rendu.md) | Modèles existants non utilisés | Fonderie | certain |  | ouvert |
| [R03](unreal-aaa-2026-12-22/1-rendu.md) | Aucun étalonnage en Fonderie | Fonderie | certain |  | ouvert |
| [B11](unreal-aaa-2026-12-22/4-boss.md) (= V10) | Aucun effet propre à ses attaques | Effets | certain |  | ouvert |
| [B13](unreal-aaa-2026-12-22/4-boss.md) | L'aspiration (16 m) est invisible | Effets | certain |  | ouvert |
| [B12](unreal-aaa-2026-12-22/4-boss.md) | Le joueur visé par le laser n'est pas prévenu | Effets | certain |  | ouvert |
| [B07](unreal-aaa-2026-12-22/4-boss.md) (= V16) | Le crochet et sa chaîne ne se voient pas en vol | Effets | certain |  | ouvert |
| [V01](unreal-aaa-2026-12-22/6-effets.md) | Impact de base pauvre et toujours identique | Effets | certain |  | ouvert |
| [V03](unreal-aaa-2026-12-22/6-effets.md) | La lumière turquoise du coup noie le sol et les corps | Effets | certain |  | ouvert |
| [C09](unreal-aaa-2026-12-22/2-combat.md) | Aucune aide à la visée à la manette | Héros (caméra, entrées) | certain |  | ouvert |
| [C17](unreal-aaa-2026-12-22/2-combat.md) | Cape rigide | Héros (caméra, entrées) | certain |  | ouvert |
| [E04](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Projection contre le décor absente | Vagues (règle), Effets (rendu) | certain |  | ouvert |
| [E10](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Une Élite n'a pas de barre de vie | Interface | certain |  | ouvert |
| [E11](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Pas de liseré d'Élite | Effets | certain |  | ouvert |
| [E16](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Pas de forge d'arme en partie | Hub et forge | certain | oui | ouvert |
| [H03](unreal-aaa-2026-12-22/3-heros.md) | Charge de l'Éventail sans signal visuel | Sévère | certain |  | **rouvert** (656150b4) |
| [H08](unreal-aaa-2026-12-22/3-heros.md) | Dash sans aucun effet propre | Demain-9 | certain |  | ouvert |
| [H09](unreal-aaa-2026-12-22/3-heros.md) | « Retour » non signalé | Interface | certain |  | ouvert |
| [H10](unreal-aaa-2026-12-22/3-heros.md) | Ancre affichée en sablier de deux cônes | Demain-9 | certain |  | ouvert |
| [H14](unreal-aaa-2026-12-22/3-heros.md) | « Lancer les remparts » non signalé | Interface | certain |  | ouvert |
| [H18](unreal-aaa-2026-12-23/1-severe.md) | Les croissants en feu au repos noient le signal « prête » de la charge de Sévère | Sévère | certain | oui | ouvert |
| [R04](unreal-aaa-2026-12-22/1-rendu.md) | Pas de lumière rebondie par le décor | Fonderie | probable |  | ouvert |
| [R05](unreal-aaa-2026-12-22/1-rendu.md) | Matériau par défaut à la première attaque du boss | Fonderie | certain |  | ouvert |
| [R13](unreal-aaa-2026-12-22/1-rendu.md) | Aucune capture prévue | Intégration | certain |  | ouvert |
| [R14](unreal-aaa-2026-12-22/1-rendu.md) | Piste trop sombre | Radôme | probable |  | ouvert |
| [R18](unreal-aaa-2026-12-22/1-rendu.md) | Lueurs de rôle absentes | Modèles | certain |  | **rouvert** (76c2380d) |
| [R22](unreal-aaa-2026-12-23/2-matieres.md) | Le liseré repeint Tireur, Tank et Pétard en bleu-gris | Modèles | certain | oui | ouvert |
| [R23](unreal-aaa-2026-12-23/2-matieres.md) | Ennemis affichés en maillage réduit à distance de combat | Modèles | probable | oui | ouvert |
| [R25](unreal-aaa-2026-12-23/2-matieres.md) | Le passage court du PC laisse les lueurs et soudures non faites, sans alerte | Modèles | certain | oui | ouvert |
| [S08](unreal-aaa-2026-12-22/7-sons.md) | La musique ne monte jamais en intensité | Son | certain |  | ouvert |
| [U04](unreal-aaa-2026-12-22/8-interface.md) | Losanges à la place des illustrations | Interface | certain |  | ouvert |
| [U05](unreal-aaa-2026-12-22/8-interface.md) | Pas de « avant → après » | Interface | certain |  | ouvert |
| [U09](unreal-aaa-2026-12-22/8-interface.md) | Tous les objets ont la même icône en pause et en fin de partie | Interface | certain | oui | ouvert |
| [U10](unreal-aaa-2026-12-22/8-interface.md) | Changements de lieu sans transition | Déroulé de partie | certain |  | ouvert |
| [U16](unreal-aaa-2026-12-22/8-interface.md) | Les volumes choisis ne sont pas appliqués au hub | Sauvegarde et réglages | certain | oui | ouvert |
| [V02](unreal-aaa-2026-12-22/6-effets.md) | Traînée d'épée illisible | Effets | probable |  | ouvert |
| [V19](unreal-aaa-2026-12-22/6-effets.md) | Objets indiscernables | Effets | certain |  | ouvert |
| [V20](unreal-aaa-2026-12-22/6-effets.md) | Couleurs de danger portées par le joueur | Effets | certain |  | ouvert |
| [B09](unreal-aaa-2026-12-22/4-boss.md) (= V18) | Boss recouvert d'un aplat orange pendant ses préparations | Intégration | certain |  | à revoir en jeu |
| [B20](unreal-aaa-2026-12-22/4-boss.md) | Fin de victoire mal cadrée | Intégration | certain |  | à revoir en jeu |
| [C10](unreal-aaa-2026-12-22/2-combat.md) (= B08) | Tête du boss hors cadre ou cachée par sa barre de vie au corps à corps | Intégration | certain |  | à revoir en jeu |
| [H01](unreal-aaa-2026-12-22/3-heros.md) | Modèle absent sur la seule capture | Sévère | certain |  | à revoir en jeu |
| [H02](unreal-aaa-2026-12-22/3-heros.md) | Le Sceau est entouré de 9 cônes orange qui tournent | Sévère | certain |  | revérifié dans le code, à voir en jeu (656150b4) |
| [S09](unreal-aaa-2026-12-22/7-sons.md) | Le thème de vague repart quand le boss final tombe | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S12](unreal-aaa-2026-12-22/7-sons.md) | Aucun compresseur ni limiteur du projet sur la sortie | Son | certain | oui | revérifié dans le code, à voir en jeu (c41ffce8) |

### P2 : finition visible

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [B04](unreal-aaa-2026-12-22/4-boss.md) | La zone dessinée est plus petite que la zone qui frappe | Effets | certain |  | ouvert |
| [B06](unreal-aaa-2026-12-22/4-boss.md) | Les boss ne s'adaptent pas au joueur | Intégration | certain |  | ouvert |
| [B14](unreal-aaa-2026-12-22/4-boss.md) | Œufs, crachats et rayon en formes simples | Effets | certain |  | ouvert |
| [B16](unreal-aaa-2026-12-22/4-boss.md) | Ferraille fantôme | Effets | certain |  | ouvert |
| [B17](unreal-aaa-2026-12-22/4-boss.md) | Fonte, aimant et ouverture sans effet propre | Effets | certain |  | ouvert |
| [B18](unreal-aaa-2026-12-22/4-boss.md) | Fissure lumineuse en zigzag au sol | Intégration | probable |  | ouvert |
| [B19](unreal-aaa-2026-12-22/4-boss.md) | Mort simplifiée | Intégration | certain |  | ouvert |
| [B21](unreal-aaa-2026-12-22/4-boss.md) | Dépouilles sans fin propre | Intégration | certain |  | ouvert |
| [B22](unreal-aaa-2026-12-22/4-boss.md) | Arrivée du Contremaître sans mise en scène hors de l'usine | Intégration | probable |  | ouvert |
| [C04](unreal-aaa-2026-12-22/2-combat.md) | Lame montante absente | Intégration | certain |  | ouvert |
| [C05](unreal-aaa-2026-12-22/2-combat.md) | Esquive au dernier moment sans image | Effets | certain |  | ouvert |
| [C06](unreal-aaa-2026-12-22/2-combat.md) | Les effets continuent pendant le gel d'image | Effets | certain |  | ouvert |
| [C07](unreal-aaa-2026-12-22/2-combat.md) | Corps rigide à la ruée, au saut et à l'atterrissage | Effets | certain |  | ouvert |
| [C11](unreal-aaa-2026-12-22/2-combat.md) | Pas de recul quand le héros est encerclé | Héros (caméra, entrées) | certain |  | ouvert |
| [C12](unreal-aaa-2026-12-22/2-combat.md) | Réglages de confort absents | Héros (caméra, entrées) | certain |  | ouvert |
| [C13](unreal-aaa-2026-12-22/2-combat.md) | Touches non modifiables | Héros (caméra, entrées) | certain |  | ouvert |
| [C18](unreal-aaa-2026-12-22/2-combat.md) | Aucune inclinaison du corps | Héros (caméra, entrées) | certain |  | ouvert |
| [C19](unreal-aaa-2026-12-22/2-combat.md) | Saut de pose quand un fondu est interrompu | Intégration | probable |  | ouvert |
| [C20](unreal-aaa-2026-12-22/2-combat.md) | Vitesse d'attaque non suivie dans la version simple | Intégration | certain |  | ouvert |
| [E05](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Résistances et faiblesses par type ignorées | Élites et vagues | certain |  | ouvert |
| [E06](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Ennemis arrêtés par les obstacles bas | Élites et vagues | probable |  | ouvert |
| [E07](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Parade du Tank doublée | Effets | certain |  | ouvert |
| [E12](unreal-aaa-2026-12-22/5-ennemis-partie.md) | L'étiquette d'affixe passe derrière le décor et les autres ennemis | Interface | certain |  | ouvert |
| [E18](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Aucun objet Unique dans les offres | Déroulé de partie | certain |  | ouvert |
| [E19](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Autel, Marchand, convoi, Faille Instable et coffres faits de cubes, cônes et sphères | Effets | certain |  | ouvert |
| [H05](unreal-aaa-2026-12-22/3-heros.md) | État des croissants absent du HUD | Interface | certain |  | ouvert |
| [H06](unreal-aaa-2026-12-22/3-heros.md) | Impact de croissant générique | Effets | certain |  | ouvert |
| [H07](unreal-aaa-2026-12-22/3-heros.md) | Arrivée, mort et relève non mises en scène | Héros (caméra, entrées) | certain |  | ouvert |
| [H11](unreal-aaa-2026-12-22/3-heros.md) | Lance de la percée et de l'Élan affichée à l'arrivée | Demain-9 | certain |  | ouvert |
| [H12](unreal-aaa-2026-12-22/3-heros.md) | Arrivée, mort et relève non mises en scène | Héros (caméra, entrées) | certain |  | ouvert |
| [H15](unreal-aaa-2026-12-22/3-heros.md) | Bond du bélier sans effet | Brèche | certain |  | ouvert |
| [H16](unreal-aaa-2026-12-22/3-heros.md) | Arrivée, mort et relève non mises en scène | Héros (caméra, entrées) | certain |  | ouvert |
| [H19](unreal-aaa-2026-12-23/1-severe.md) | À pleine charge, l'éclat de droite couvre la tête de la cible à 6 m | Sévère | probable |  | ouvert |
| [H20](unreal-aaa-2026-12-23/1-severe.md) | La planche de preuve de la charge n'est pas prise depuis la caméra de jeu | Sévère | certain |  | ouvert |
| [R06](unreal-aaa-2026-12-22/1-rendu.md) | Grain en blocs | Fonderie | certain |  | ouvert |
| [R09](unreal-aaa-2026-12-22/1-rendu.md) | Cylindres creux et à facettes | Fonderie | certain |  | ouvert |
| [R10](unreal-aaa-2026-12-22/1-rendu.md) | Sol uniforme | Fonderie | certain |  | ouvert |
| [R11](unreal-aaa-2026-12-22/1-rendu.md) | Alcôves éclairées sans source visible | Fonderie | certain |  | ouvert |
| [R15](unreal-aaa-2026-12-22/1-rendu.md) | Poussière dorée absente | Radôme | certain |  | ouvert |
| [R16](unreal-aaa-2026-12-22/1-rendu.md) | Ciel et piste pauvres en détail | Radôme | probable |  | ouvert |
| [R19](unreal-aaa-2026-12-22/1-rendu.md) | Contremaître trop brillant | Modèles | certain |  | **rouvert** (76c2380d) |
| [R20](unreal-aaa-2026-12-22/1-rendu.md) | Jambes du héros perdues dans le sol | Fonderie | probable |  | ouvert |
| [R24](unreal-aaa-2026-12-23/2-matieres.md) | Reflet recopié de Godot sans conversion : matières trop brillantes | Modèles | probable |  | ouvert |
| [R26](unreal-aaa-2026-12-23/2-matieres.md) | Un échec de préparation d'un modèle n'arrête pas `-Retour` et garde les anciens fichiers | Intégration | certain |  | ouvert |
| [R27](unreal-aaa-2026-12-23/2-matieres.md) | Luminosité multipliée en linéaire : Fantassin plus sombre que dans Godot | Modèles | probable |  | ouvert |
| [S05](unreal-aaa-2026-12-22/7-sons.md) | La Sévère renvoie une orbe en silence | Son | certain |  | **rouvert** (c41ffce8) |
| [S07](unreal-aaa-2026-12-22/7-sons.md) | Compétence, ultime et Emprise du Fantassin sans son | Intégration | certain |  | ouvert |
| [S13](unreal-aaa-2026-12-22/7-sons.md) | Le moteur peut couper des sons que le jeu croit protégés | Son | probable |  | **rouvert** (c41ffce8) |
| [S14](unreal-aaa-2026-12-22/7-sons.md) | Survoler, choisir et ouvrir les cartes utilisent le même fichier | Son | certain |  | ouvert |
| [S15](unreal-aaa-2026-12-22/7-sons.md) | Refus et retour identiques et presque inaudibles dans les menus | Son | certain | oui | **rouvert** (c41ffce8) |
| [S16](unreal-aaa-2026-12-22/7-sons.md) | Aucune alerte sonore de vie basse | Son | certain |  | ouvert |
| [S17](unreal-aaa-2026-12-22/7-sons.md) | Un import sonore oublié passe inaperçu | Son | certain | oui | **rouvert** (c41ffce8) |
| [U02](unreal-aaa-2026-12-22/8-interface.md) | Bannières d'événement trop petites | Interface | certain |  | ouvert |
| [U06](unreal-aaa-2026-12-22/8-interface.md) | Détail redondant et écran déséquilibré | Interface | certain |  | ouvert |
| [U11](unreal-aaa-2026-12-22/8-interface.md) | Curseur « Voix » sans effet | Sauvegarde et réglages | certain |  | ouvert |
| [U12](unreal-aaa-2026-12-22/8-interface.md) | Aides clavier quand on ouvre un menu à la manette | Sauvegarde et réglages | certain |  | ouvert |
| [U13](unreal-aaa-2026-12-22/8-interface.md) | Choix du héros serré en 4:3 | Déroulé de partie | certain |  | ouvert |
| [U17](unreal-aaa-2026-12-22/8-interface.md) | Le héros choisi n'apparaît pas | Hub et forge | certain |  | ouvert |
| [U18](unreal-aaa-2026-12-22/8-interface.md) | Matières unies | Hub et forge | certain |  | ouvert |
| [V04](unreal-aaa-2026-12-22/6-effets.md) | Brèche : grands croissants blancs lisses en anneaux concentriques | Effets | certain |  | ouvert |
| [V05](unreal-aaa-2026-12-22/6-effets.md) | Le mode « atténuer les flashs » ne calme pas les coups | Effets | certain |  | ouvert |
| [V06](unreal-aaa-2026-12-22/6-effets.md) | Budget de surcharge aveugle aux héros, au boss et aux objets | Effets | certain |  | ouvert |
| [V07](unreal-aaa-2026-12-22/6-effets.md) | Les autres héros n'ont pas leur couleur à l'impact | Effets | certain |  | ouvert |
| [V12](unreal-aaa-2026-12-22/6-effets.md) | Annonces d'élite en ronde régulière | Effets | certain |  | ouvert |
| [V13](unreal-aaa-2026-12-22/6-effets.md) | Coulée du fourneau : flammes séparées, aux couleurs de Sévère | Effets | certain |  | ouvert |
| [V14](unreal-aaa-2026-12-22/6-effets.md) | Chocs de boss et de Tank trop faibles | Effets | probable |  | ouvert |
| [V15](unreal-aaa-2026-12-22/6-effets.md) (= E08) | Orbe : boule verte unie et lumière qui inonde le sol | Effets | certain |  | ouvert |
| [V17](unreal-aaa-2026-12-22/6-effets.md) | Plafond de particules sans priorité | Effets | certain |  | ouvert |
| [V21](unreal-aaa-2026-12-22/6-effets.md) | Plafond incomplet | Effets | certain |  | ouvert |
| [V22](unreal-aaa-2026-12-22/6-effets.md) | Mort de groupe : écran orange | Effets | certain |  | ouvert |
| [V23](unreal-aaa-2026-12-22/6-effets.md) | Second souffle démesuré et doré | Effets | certain |  | ouvert |
| [E09](unreal-aaa-2026-12-22/5-ennemis-partie.md) | Corps en aplat uni et ennemis noyés dans l'ombre | Effets | certain |  | à revoir en jeu |
| [B05](unreal-aaa-2026-12-22/4-boss.md) (= S03) | Pas de présence sonore continue | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [H04](unreal-aaa-2026-12-22/3-heros.md) | Projectiles doublés par une sphère étirée | Sévère | certain |  | revérifié dans le code, à voir en jeu (656150b4) |
| [S04](unreal-aaa-2026-12-22/7-sons.md) | Pas de couche élémentaire | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S06](unreal-aaa-2026-12-22/7-sons.md) | Scie du Recycleur importée sans boucle | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |
| [S10](unreal-aaa-2026-12-22/7-sons.md) | Pas de réverbération d'arène | Son | certain |  | revérifié dans le code, à voir en jeu (c41ffce8) |

### P3 : détail

| N° | Défaut | Fil propriétaire | Certitude | Vérifié | État |
|---|---|---|---|---|---|
| [C08](unreal-aaa-2026-12-22/2-combat.md) | Renvoi d'orbe plus exigeant | Héros (caméra, entrées) | certain |  | ouvert |
| [C14](unreal-aaa-2026-12-22/2-combat.md) | L'image peut entrer dans un mur pendant une secousse | Héros (caméra, entrées) | probable |  | ouvert |
| [C15](unreal-aaa-2026-12-22/2-combat.md) | Saut de caméra à la relève | Héros (caméra, entrées) | probable |  | ouvert |
| [H13](unreal-aaa-2026-12-22/3-heros.md) | Charge peu entretenue | Demain-9 | certain |  | ouvert |
| [H17](unreal-aaa-2026-12-22/3-heros.md) | Charge du Mur d'acier sans pulsation régulière | Brèche | certain |  | ouvert |
| [H21](unreal-aaa-2026-12-23/1-severe.md) | Partie finie clic tenu : l'Éventail part tout seul | Sévère | certain |  | ouvert |
| [H22](unreal-aaa-2026-12-23/1-severe.md) | Sans matériau lumineux, Sceau et éclats deviennent invisibles | Sévère | probable |  | ouvert |
| [R12](unreal-aaa-2026-12-22/1-rendu.md) | Lointain et piliers simplifiés | Fonderie | certain |  | ouvert |
| [R21](unreal-aaa-2026-12-22/1-rendu.md) | Facettes visibles de près sur Tireur et Tank | Modèles | certain |  | **rouvert** (76c2380d) |
| [S11](unreal-aaa-2026-12-22/7-sons.md) | Portail de Faille sans bourdonnement | Son | certain |  | ouvert |
| [S18](unreal-aaa-2026-12-23/3-sons.md) | La présence des boss monte trop peu quand ils marchent | Son | certain |  | ouvert |
| [S19](unreal-aaa-2026-12-23/3-sons.md) | Le boss gronde et crie encore sur l'écran de défaite | Son | probable |  | ouvert |
| [S20](unreal-aaa-2026-12-23/3-sons.md) | Pas d'écho si la Fonderie est posée dans une carte sans arène | Son | certain |  | ouvert |
| [S21](unreal-aaa-2026-12-23/3-sons.md) | Genou du limiteur de sortie laissé à sa valeur par défaut | Son | probable |  | ouvert |
| [U03](unreal-aaa-2026-12-22/8-interface.md) | Derniers crans de réglage du HUD sans effet | Interface | certain |  | ouvert |
| [U07](unreal-aaa-2026-12-22/8-interface.md) | Aide clavier au premier affichage à la manette | Interface | probable |  | ouvert |
| [U14](unreal-aaa-2026-12-22/8-interface.md) | Options peu engageantes | Interface | certain |  | ouvert |
| [V08](unreal-aaa-2026-12-22/6-effets.md) | Critique non adouci | Effets | certain |  | ouvert |
| [V24](unreal-aaa-2026-12-22/6-effets.md) | États tenus qui battent | Effets | probable |  | ouvert |

## Notes de vérification

- **E13** : la recherche confirme que le filet de la partie complète ne teste que la position au sol et qu'aucune hauteur mortelle n'est réglée dans le
  dépôt. Qu'un ennemi traverse vraiment le sol n'est pas établi. La correction est petite, donc à faire sans attendre.
- **S08** : la musique sans couches d'intensité n'est pas un écart de portage, Godot a la même limite. Elle reste sous la référence AAA.
- **C16** : les captures du matin montrent les animateurs allumés, le jeu normal les a éteints. Les images flattent donc le jeu réel.

## Au retour du PC

1. `matin.ps1 -Retour`, en y ajoutant un passage Radôme (R13).
2. Une partie complète par héros jusqu'au boss, animateurs allumés, avec images aux mêmes instants que le 22/12.
3. Écoute d'une vague pleine et des quatre boss.
4. Nouveau tour de relecteurs neufs sur ces images, puis comparaison avec Godot au même cadrage.
