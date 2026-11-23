# Héros refaits d'après les splash arts (Brèche, Sévère, Demain-9)

Chaîne qui a produit les modèles du 2026-11-20 (`assets/models/characters/chr_<héros>_rig.glb`).
Tout part de zéro : aucun ancien maillage n'est réutilisé, seuls les squelettes et les animations du jeu le sont.

## Étapes
1. **Pièces** (Python 3 + numpy, scipy, Pillow, opencv) : `python3 run9_<héros>.py <dossier de sortie>`
   (`<héros>` = `breche`, `severe`, `demain`). Écrit un `.npz` par pièce (corps, tête, yeux, cheveux, plaques, col, chaussures…),
   les textures et `pieces.json`.
2. **Assemblage et pose de liaison** (module `bpy`, sans ouvrir Blender) :
   `python3 assembler.py <dossier de l'étape 1> <GLB du jeu> <sortie.glb>`. Le GLB du jeu donne le squelette et les
   animations ; le squelette garde son nom (Brèche : `Breche_Rig.001`, sinon ses animations ne le trouvent plus). Enchaîne
   `assemble_fb.py` (pièces sur le squelette, tissus, plaques allégées si elles dépassent le budget, épines de Sévère
   attachées à l'os `Spine2`, un seul maillage, export) et `relier_pose.py` (corps lié bras baissés, voir ci-dessous).
3. **Installation** : copier la sortie vers `assets/models/characters/chr_<héros>_rig.glb`, laisser Godot réimporter.
4. **Contrôle dans les poses du jeu** : voir « Contrôle » ci-dessous. Obligatoire avant de livrer.
5. **Croissants de Sévère** : `python3 croissants_severe.py <sortie.glb> [aperçu.png]` (bpy). Même structure de nœuds que
   l'ancien `wpn_croissant_severe.glb` (`Croissant` > `Fragment`, `Fragment2`), lue par `src/gameplay/player/severe_crescents.gd`.

## Le corps : un corps humain habillé, pas des tubes (2026-11-22)
Jusqu'au 2026-11-22, le corps était fait de tubes (`loft_x`, `loft_y`) collés les uns aux autres : pas d'épaule, pas
d'aisselle, pas de hanche. Aucun réglage de poids ne donne alors une articulation correcte, et Juan David l'a vu en jeu.
`corps_mh.py` (`h.build_body_mh(...)`) le remplace par le corps MakeHuman (CC0), qui a la bonne topologie et des poids
peints à la main :
- **Mesures** : le corps prend les longueurs du squelette du jeu, seul lien avec les animations. Le tronc reste d'un bloc
  pour garder les courbures de la colonne (ventre plat, creux des reins).
- **Habillage** : les tubes ne servent plus que de gabarit. Le corps est ramené à la largeur du dessin, par rangée (tronc,
  jambes) ou par colonne (bras). L'épaisseur vient du corps, pas du dessin, qui n'a pas de vue de profil exploitable.
- **Le dessin n'a ni la symétrie ni les proportions du squelette** (jambes plus longues, entrejambe plus haut, axe
  décalé). Le corps reste centré sur les os ; la texture est lue aux bons endroits grâce à des repères de hauteur
  (`reperes=dict(cheville=…, genou=…, entrejambe=…)`, en pixels de la planche). Les pièces placées d'après le dessin
  (plaques, chaussures, mains) sont ramenées sur le corps automatiquement.
- **Pose de liaison** : le corps est construit bras en croix (pour la texture) et bras baissés, coudes fléchis (pose
  naturelle de MakeHuman, épaules non déformées). `relier_pose.py` écrit la seconde dans le GLB : en jeu les bras
  tournent de 20 à 40° autour d'elle, au lieu de 80° autour des bras en croix. Le repos du squelette ne change pas.
- **Texture** : autour des bras et des jambes, le dessin est déroulé au lieu d'être projeté droit, pour ne pas étirer le
  dessus des bras (ce que la caméra du jeu regarde le plus).
- **Plaques d'armure** : posées sur le corps, chacune suit un seul os (`os="Spine2"`). Une épaulière est fixée au buste et
  penchée vers le bras (`incline=("LeftArm", 22)`), comme sur les vues bras baissés du dessin. `plaques_res=1` évite de
  les alléger après coup (elles ressortaient froissées).

- **Membres lus sur le dessin** (2026-11-23) : un gabarit tracé à la main est faux de 10 à 40 %. Trop large, il donnait
  à Sévère des bras de 10 cm (le dessin en montre 6,5) qui lisaient le fond gris du dessin ; trop étroit, des jambes grêles
  à Demain-9. Avec `bras_dessin=True` et `jambes_dessin=True`, l'épaisseur est relevée sur l'image qui donne la texture ;
  le gabarit ne sert plus qu'à trouver le membre. `jambes_miroir="L"` : la jambe cachée (pan de tissu) reprend l'autre.
  `relief_bras` / `relief_jambes` (m) : le corps ne suit le dessin que dans ses grandes lignes, les muscles, le coude et le
  genou restent ceux du corps. Sans cela le membre prend le profil du gabarit : un tube, « du caoutchouc ».
- **Ligne d'épaule** (`ligne_epaule=True`) : entre le cou et l'épaule, le dessus du corps monte jusqu'au haut du gabarit du
  torse, à tracer sur le trapèze du dessin. Le corps de base a les épaules tombantes : le cou paraissait long.
- **Poignet** : la main est la suite du même maillage (mêmes sommets MakeHuman que le corps, mêmes poids au raccord). Plus
  de manchette ouverte ; `fondu_main="peau"` fond la texture de l'avant-bras vers la teinte de la main.
- **Squelette aux proportions du dessin** : `os={os: (X, Y)}` dans la configuration déplace des articulations (Demain-9 :
  bassin sous l'entrejambe du dessin, donc jambes courtes ; axe du personnage mal placé, donc épaules trop larges).
  Les rotations des animations restent valables, mais les clés de position du bassin sont à recuire :
  `tools/art/bake_demain_9_motion.gd`, `fix_demain_motion.gd`, puis `ancrer_pieds.gd -- demain_9`.
  `reperes["bras"]=dict(L=(épaule, coude, poignet), R=…)` (px) cale la texture le long du bras.

- **Retouches du 2026-11-23 (soir)**, après comparaison point par point à la planche :
  - `bras_rond=True` : l'épaisseur du bras prend la hauteur habillée. Bras en croix, un avant-bras montre son petit côté
    de face ; lui donner le même facteur dans l'épaisseur l'élargissait de moitié (bras « énorme » de Demain-9).
    `bras_plafond` (m) borne la hauteur : une manche qui pend bras en croix n'est pas l'épaisseur du bras.
    `bras_max` (m) écarte les colonnes où le bras touche le torse ou une sangle.
  - `relief_bras` / `relief_jambes` courts (2 à 4 cm) quand le dessin a un profil marqué à suivre : manche bouffante puis
    avant-bras fin, cuisse pleine, genou serré, mollet. Longs (10 cm et plus) pour un membre nu dont on veut les muscles.
  - `gants=dict(R=(px, teinte))` : gant long, l'avant-bras prend la teinte du gant à partir du px donné.
  - `teinte_jambes=dict(haut=…, bas=…, genou=Y)` : jambes cachées sur le dessin (robe, cape). La projection y peignait le
    tissu (« les couleurs de la cape sur les jambes ») ; elles reçoivent une teinte unie, peau au-dessus du genou.
  - Un gabarit de jambe se relève sur la planche agrandie avec une grille (voir `_JG` de `run9_demain.py`), y compris sous
    les pièces qui cachent le bord (lames, jambières).
- **Chaussures** (`shoe_fb.py`) : `cheville` ajoute un col chaussette entre l'ouverture et la cheville (sinon la jambe flotte
  dans une ouverture deux fois plus large qu'elle) ; `pitch` / `yaw` / `garde` font un pied qui pend, pointe vers le sol,
  avec garde de cheville (Sévère flotte). La basket suit `design/art/concepts/wpn_demain_9_sneakers_v1.png`.
- **Cape de Sévère** : la silhouette (demi-largeur par hauteur) est relevée sur la planche et tabulée dans `run9_severe.py`
  (`CY`, `CA`, `CBD`, `CBF`), devant et dos séparés ; bords avant plaqués au buste jusqu'à la hanche.

Options utiles de `build_body_mh` : `cibles` (formes MakeHuman du corps, voir `../makehuman/targets/macrodetails`),
`reperes`, `bornes_tronc` / `bornes_membres` / `bornes_jambes` (écart autorisé entre le corps et le dessin : un vêtement
ample monte à 3, une combinaison moulante reste près de 1), `k_tronc` (part de l'élargissement reportée en épaisseur),
`articulations` et `jambes_sur` (héros sans os de jambe, comme Sévère : jambes placées à la main, liées aux os de robe),
`torsion` (part de la rotation du poignet reprise par le bas de l'avant-bras : le squelette n'a pas d'os de torsion),
`deroule` (part de texture déroulée autour des membres). Une cible musculaire peut dépasser 1 (Sévère : 1,3) : à 0,9 le
corps reste lisse.
Option de la configuration du héros : `os_x` ramène des articulations du squelette sur le dessin (Sévère : épaules,
coudes et poignets étaient 5 à 11 cm trop à l'extérieur ; ses animations, des rotations, restent valables).

### Nouveau personnage : la marche à suivre
1. Tracer les gabarits sur la planche (`loft_y("torse")`, `loft_x("bras_d")`, …). Bras et jambes : il suffit qu'ils
   recouvrent le membre (`bras_dessin`, `jambes_dessin`). Torse : le haut du tracé suit le trapèze. Afficher la planche avec
   une grille de pixels pour lire les repères.
2. Vérifier sur la planche que les articulations du squelette tombent sur le dessin (bassin, genou, épaule, coude,
   poignet) et que l'axe est celui du visage et de l'entrejambe, pas le milieu des mains. Sinon `os_x` ou `os`.
3. `build_body_mh` avec les cibles du gabarit du personnage et ses repères de hauteur ; regarder le corps seul, sans
   texture, bras en croix et bras baissés, avant de poser quoi que ce soit dessus.
4. Tête, cheveux, mains, plaques (un os par plaque), chaussures : comme pour les trois héros.
5. `assembler.py`, installation, puis le contrôle dans les poses du jeu.
6. Comparer à la planche, côte à côte, dans la pose de la planche (`--clips=planche:0 --vues=face,arriere`) : épaisseur
   des membres, ligne d'épaule, longueur du cou, taille. C'est cette comparaison qui a manqué le 2026-11-22.
   `python3 comparer_planche.py <contrôle.png> 700 <planche de réf> <x0,x1 face> <x0,x1 dos> <sortie.png>`.

## Contrôle dans les poses du jeu (obligatoire)
1. **Poses** : `<godot> --headless --path . -s res://tools/qa/dump_poses_heros.gd -- <poses.json> [héros…]`
   (quelques secondes, sans rendu) : pose réelle de chaque os à 5 instants de chaque clip joué par le jeu. À refaire
   après chaque installation : le relevé dépend du squelette du GLB.
2. **Planche** : `python3 controle_articulations.py <héros.glb> <poses.json> <héros> <planche.png>` (bpy, Cycles).
   Options : `--clips=Idle_Loop:1,Sprint_Loop:1`, `--vues=q34,dos,face,arriere,buste,busteface,bustedos,mainG,mainD` (mainG / mainD : gros plan du poignet). Les pièces attachées à un os (cornes de Sévère) sont dessinées depuis le 2026-11-23 :
avant, elles manquaient sur les planches alors qu'elles étaient dans le jeu, `--geo` (argile, sans texture :
   les plis et les trous se voient mieux), `--mesures` (chiffres seuls, 2 s). Le clip `repos` montre le repos du
   squelette (bras en croix). La planche se regarde à côté des vues bras baissés de
   `design/art/concepts/chr_<héros>_poses_v1.png` : on n'intègre pas un héros qui montre un membre détaché, un tube ouvert
   ou une plaque tordue.
3. **Tests** : `tests/integration/heroes/heroes_skin_weights_test.gd` (épaules et coudes partagés, plaques sur un seul os,
   quatre os au plus, bras liés baissés) et `heroes_models_anim_test.gd`.

## Ancien outil : `articuler_heros.py`
Refait seulement les poids d'un GLB existant (le plus proche voisin sur le corps MakeHuman), sans toucher à sa forme.
Il a servi le 2026-11-22 sur les corps en tubes, sans suffire : la forme elle-même était fausse. À garder pour un GLB
venu d'ailleurs (modèle généré, sculpture) qu'on ne peut pas reconstruire ; pour un héros de cette chaîne, utiliser
`build_body_mh`. `corps_mh.py` lui emprunte la lecture de MakeHuman.
Le Fantassin (squelette Mixamo) passe sur cette chaîne depuis le 2026-11-23 : voir « Le Fantassin » ci-dessous.

## Le Fantassin (v9, installé le 2026-11-23)
```
python3 epee_fantassin.py <épée.glb>                                   # assets/models/weapons/wpn_epee_fantassin.glb
BS_EPEE=<épée.glb> python3 run9_fantassin.py <dossier>
python3 assembler.py <dossier> assets/models/characters/chr_fantassin_anim.glb <sortie.glb>
```
- **Squelette Mixamo** : `rigs.json` garde les os sans le préfixe `mixamorig:` (`prefixe_os` le remet dans `pieces.json`). Le
  squelette du GLB est tourné de 90° : `assemble_fb.py` garde le maillage en coordonnées du monde (`matrix_parent_inverse`).
- **Réassembler sur le GLB du jeu** : une fois le héros installé, le GLB du jeu porte des matrices de liaison bras baissés.
  Blender en faisait le repos du squelette et les bras se liaient de travers (bras gauche levé à travers l'épaulière,
  vu le 2026-11-23). `repos_du_squelette` dans `pieces.json` fait lire le repos dans les nœuds du GLB : réassembler sur
  un GLB déjà installé redonne le même fichier (écart 1e-5, animations comprises).
- **Planche nettoyée** (`nettoyer_planche_fantassin.py`) : lames du dos, épaulière et cape cachent le corps sur la planche.
  Elles sont effacées (fond recalculé comme dans `segment`) et le côté caché reprend le côté visible en miroir. Sans cela le
  bras gauche sortait en pierre et le dos portait une croix peinte. Axe de face 444 px, de dos 1231 px, bras à y = 187 px :
  **mesurer sur le masque** (`segment`), ne pas lire une grille à l'œil (erreur de 15 px le 2026-11-23).
- **Liseré clair du dessin** : la couleur hors silhouette est prise 9 px à l'intérieur du trait, sinon les flancs sortent gris.
- **Visage** : la tête de face de la planche, agrandie 6 fois (`reperes/prep_fantassin.py`, python3.12 + mediapipe 0.10.14).
  Le splash art (tête vue d'en dessous, 28°) donnait un visage allongé : il sert à juger, pas à mesurer.
- **Habits en relief** (`habits_fb.py`, `pieces_fantassin.py`) : une image projetée sur un corps lisse ne fait pas un
  vêtement (retour de Juan David). Gilet, plaques de plastron, deux baudriers croisés, ceintures, tassettes, pagne de
  toile, brassards, gantelet à blocs, bandages, sangles à boucle et col d'étoffe sont de vrais volumes posés sur
  l'enveloppe du corps (`Atelier.coque`), dessinés **bras baissés** puis ramenés bras en croix pour l'assemblage.
- **Corps affiné sous les pièces modelées** (`affiner_corps`) : le corps est calé sur la silhouette de la planche, bottes
  et bandages compris. Sans cette retouche, les vrais volumes doublaient l'épaisseur (bottes énormes, avant-bras en
  boudin, v9). La main est une pièce à part qui commence à 92 % de l'avant-bras : rien ne se pose au-delà.
- **Poignets et mains** : la base des mains est raccordée au corps ; si le corps garde au poignet la largeur d'un gantelet
  dessiné, la main sort en moufle (v10). `affiner_corps` ramène avant-bras et base des mains à une section de poignet.
- **Mains lisibles** : une main fermée d'une seule couleur sort comme une boule (v10-v11). Main libre ouverte et relâchée,
  `make_hands(mince=…)` pour des doigts fins, et `ombrer_mains` (teinte par sommet d'après le relief, matériau `mains`).
  Pour juger une main : la rendre seule, à échelle fixe, dans une pose du jeu, pas dans une vue d'ensemble.
- **Objet tenu en main** : `make_hands` garde les doigts repliés dans `h.mains` ; `pieces.json > prise` donne l'origine et
  l'axe de l'objet (bras en croix), `assemble_fb.py` l'y pose. Sans cela l'épée gardait l'attache de l'ancien modèle
  et le poing tenait la garde.
- **Épaulière** : toit de neuf dalles de pierre sur `LeftShoulder`, bord intérieur à 6 cm du cou, faîte sous le menton,
  joints lumineux. **Cape** : poncho drapé sur le bras gauche (2 cm et plus du corps), plis, ourlet en lambeaux ; elle
  suit le buste, et le bras là où elle le touche. **Bottes** : semelle crantée, bout renforcé, tige, revers, sangles.
- **Épée** (`epee_fantassin.py`) : celle du splash art, affinée de 20 % à la demande (`FIN`), longueur réelle (`weapon.scale` = [1, 1, 1]). `remplacer` dans
  `pieces.json` la met dans la main du modèle ; les lames du dos (`Lames`) restent celles du GLB du jeu (`garder`).
- **Teintes** : pierre, cape et laiton sont plus sombres que sur le dessin. Le rendu du jeu (contour, lumière de bord,
  lumière bleue de l'arène) les éclaircit : une pierre claire sortait blanche, une cape bleu-vert sortait bleu vif.
- **Pas fait** : `controle_articulations.py` ne lit pas ce squelette tourné (écart de repère de 2,5 m) ; le contrôle
  des poses s'est fait sur la planche d'animations de Godot (`tools/qa/capture_heros_anim.gd`).
- **Reste à faire** : voir `production/HANDOFF.md`.

## Fichiers
- `heroes_fb.py` : classe `Hero` (gabarits tracés sur la planche, tête, cheveux, cols, mains).
- `corps_mh.py` : corps MakeHuman habillé, pose de liaison, texture. `relier_pose.py` : pose de liaison dans le GLB.
  `assembler.py` : assemblage sans interface. `controle_articulations.py` : planche dans les poses du jeu.
- `habits_fb.py` : habits en relief posés sur le corps (sangles, plaques, boucles, pans de tissu). `pieces_fantassin.py`,
  `epee_fantassin.py` : pièces et épée du Fantassin.
- `face_fb.py`, `hair_fb.py`, `plates_fb.py`, `cloth_fb.py`, `shoe_fb.py`, `bodyref.py`, `build_hero.py` : visage, mèches,
  plaques d'armure, cape et tissus, chaussures, recalage planche → référence HD, utilitaires.
- `reperes/` : 478 repères MediaPipe du visage sur chaque référence (`<héros>.json`) et sur la tête MakeHuman (`mh_<héros>.npz`),
  scripts qui les produisent (`detect.py`, `mh_landmarks.py`), squelettes du jeu (`rigs.json`).
- Références : `design/art/trellis/<héros>_tpose_face.png` (face et corps), `design/art/concepts/chr_*_poses_v1.png` (dos, profil),
  `design/art/concepts/wpn_demain_9_sneakers_v1.png`, `wpn_severe_croissant_v1.png`. Tête de base : `tools/blender/makehuman/`.
- Variable `BS_ROOT` : racine du dépôt (par défaut, trois dossiers au-dessus de ce fichier).

## Méthode de la tête (ce qui a marché, voir `production/lecons.md`)
Visage calé dans la pose du dessin (menton levé : Brèche -15°, Sévère -12°), tête MakeHuman étirée d'un seul bloc
(`aniso`), puis remise droite. Ne pas retoucher le crâne ni les oreilles séparément. Contrôler la géométrie **sans texture**,
de profil et de dos. Cheveux : coque posée sur le crâne, épaisseur mesurée dans la tête droite et nulle à la lisière.
