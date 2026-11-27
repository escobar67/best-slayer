# Passation — refonte 3D du Fantassin Consumé (2026-11-25)

> À lire en entier avant de reprendre. Chantier demandé par Juan David, interrompu à sa limite d'usage.
> Il a levé « Ne pas toucher » pour `assets/models/characters/` sur ce sujet (lui seul peut le retirer).

## Ce que veut Juan David (exigences verbatim, à respecter)
- Modèle 3D du Fantassin **AAA, fidèle au splash art, sans aucun défaut** : « aucune erreur, aucun bug, aucun trou, rien de
  bizarre ». Il ne veut plus y revenir.
- **C'est Claude qui produit le modèle.** Il refuse : modèles tout faits (Sketchfab, achat, artiste), textures « ultra
  lissées », toute IA de génération 3D/image payante (Tripo, Hunyuan3D, Rodin, Meshy, Higgsfield) et de sculpter lui-même.
  « Tu fais le minimum alors que je te demande du high level. »
- Direction à garder : celle de l'ancien modèle (design maison, textures lues sur la planche, matière dessinée,
  contrastée) sur une anatomie correcte.
- Animations (phase 2) : libre choix de Claude, cohérentes avec la DA, ses attaques, ses sons, son histoire.
- **Valider le modèle sur rendus avec lui AVANT d'animer.** Rien n'entre dans le jeu avant son accord. Pas de commit de
  GLB dans le jeu avant validation.
- Réponses en français, concises, début de réponse « Modèle choisi : … » (skill routeur-modele). Fable pour la 3D.

## Références officielles (dans `design/art/concepts/fantassin_refs_2026-11-25/`)
Fournies par Juan David le 2026-11-25 (dossier PC `design/art/Personnages/Fantassin/`). Priorité visage : `tete_face_et_details`
et `tete_face_illustration`, puis profils `tete_profil_gauche_consume` / `tete_profil_droit_sain`, puis `splash_art_final`.
- `splash_art_final.png` : **le rendu final voulu** (priorité pour allure, ambiance, épaulière claire gris pierre fissurée).
- `corps_T_et_A_face.png`, `corps_4_vues_cape_lames.png`, `buste_4_vues_profils_dos.png`, `planche_objets.png`
  (épée, lames dorsales, épaulière, torse, cape, jupe, bracelets, pantalon, bottes).
- Têtes : `tete_face_et_details.png`, `tete_face_illustration.png`, `tete_profil_gauche_consume.png` (côté consumé),
  `tete_profil_droit_sain.png`. Planche historique face/dos : `design/art/concepts/chr_fantassin_turnaround_face_dos.png`.
- Points clés : jeune adulte 25 ans, regard dur et fatigué, sourcils épais froncés, joues creuses, mâchoire en V, nez droit
  et fin, lèvres fines, cicatrice côté sain ; moitié consumée (côté épaulière) en peau sombre bleu-gris à écailles, grandes
  fissures turquoise lumineuses, œil turquoise ; cheveux brun foncé en longues mèches courbes effilées, frange en travers de
  l'œil sain ; épaulière gris pierre à plaques ; cape turquoise en lambeaux avec dessous bordeaux ; lames dorsales croisées.

## État des versions (aucune n'est installée dans le jeu)
| Version | Résultat | Verdict |
|---|---|---|
| v3 | textures lues sur la planche, cheveux en cartes | IoU 0,81/0,83, tête et épaulière insuffisantes |
| v4 | dalles d'épaulière, cape en bandes, cuisson haut-poly, 24 916 tris | IoU 0,83, visage insuffisant |
| v5 | splash art intégré (épaulière claire, cape en lambeaux), 24 353 tris | IoU 0,837/0,836, visage et cheveux insuffisants |
| v6 / v6b | **tête sculptée** (`bpy.ops.sculpt.brush_stroke`), cheveux en courbes natives | mieux construite, **ne ressemble toujours pas** (bouche en rictus, nez rond, cheveux en rubans plats, peau consumée « sable ») |
| v7 | **commencée puis stoppée** : tête calée sur trois vues orthographiques (face, profils) | rien de livré |

Corps v5 acceptable comme base (épaulière, sangles, poses extrêmes) ; défauts connus : cape accroupie qui traverse la cuisse
(46 sommets, ~0 si les os de cape sont pilotés), sangles dans le tissu, IoU 0,84 (cible 0,88+), cou trop large, torse à plaques
rivetées et jupe de plaques du splash non repris, lames et épée trop étroites.

## Fichiers (sur le PC de Juan David ; le dépôt contient les `.blend` v5 et v6b en LFS, le GLB v5 et les scripts)
- PC : `C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v{3,4,5,6,6b}\` (`0N_modele.blend`, `livraison\` : GLB et
  textures, `bakes\`, `scripts\`). Dernier corps complet : `fantassin-v5\05_modele.blend`, GLB `livraison\chr_fantassin_v5.glb`.
  Dernière tête : `fantassin-v6b\06b_modele.blend` (objets `TETE6_FIN`, `Cheveux6b`, `HAIR6B`).
- Dépôt : scripts dans `tools/blender/fantassin_refonte/<version>/` (+ crédits des tables de matière CC0), planches de
  validation dans `production/qa/evidence/fantassin-3d-2026-11-25/`, références ci-dessus.
- Contrat de nœuds du GLB à conserver : `Fantassin_Rig` > `Fantassin` (corps), `Cheveux`, `Epee` sous
  `mixamorig:RightHand`, `Lames` sous `mixamorig:Spine2` ; 65 os Mixamo + 4 os de cape + `epauliere` ; 4 influences max ;
  textures 2048 (albedo, normal, orm, emission). Budget : corps < 25 k tris, cheveux ≤ 3,5 k.
- Base corporelle : Blender Studio Human Base Meshes v1.4.1 (`GEO-body_male_realistic`) ; CC0 à confirmer sur blender.org.
  Tables Poly Haven / ambientCG : micro-relief et rugosité seulement ; licences à noter dans les crédits.

## Outils et pièges techniques
- Blender du PC : 4.5.16, via le MCP `mcp__remote-devices__blender__execute_blender_code` (nécessite l'app Claude desktop
  ouverte sur le PC). Le Python de ce Blender a un accès internet complet. Le cloud n'a que GitHub, npm et PyPI.
- Un appel MCP expire à ~140 s : les chaînes longues passent par un minuteur Blender (`fv5.bg(nom, fn)`, résultat dans
  `bg_<nom>.json`). La session Blender a déjà planté une fois : sauvegarder souvent dans `.scratch/…`.
- `bpy.ops.sculpt.brush_stroke` marche par script (multires niveau 3). `bpy` 5.3 s'importe dans le Python du cloud : contrôles
  de GLB sans interface. Godot cloud : `xvfb-run -a godot --path . --rendering-driver opengl3 -s <script>` (fenêtre 1280×1024).
- Ne jamais réécrire sous le même nom un fichier de `/mnt/user-data/outputs/` (renvoyé au PC dans l'ancienne version).
- Les agents Fable déjà terminés ne peuvent pas être repris : relancer un nouvel agent avec le brief complet.
- Sous-agents Fable = cher ; une limite d'usage de 5 h a déjà interrompu un agent.

## REPRISE DANS LE CLOUD (le PC de Juan David sera éteint : pas de MCP Blender)
Demande de Juan David (2026-11-25) : la tâche quotidienne tourne dans le cloud. Tout ce qu'il faut est donc dans le dépôt :
- **ATTENTION : les `.blend` NE sont PAS dans le dépôt** (v5 = 76 Mo, v6b = 164 Mo ; l'envoi Git LFS depuis le cloud est refusé
  par le proxy, et 100 Mo est la limite GitHub). Ils sont uniquement sur le PC : `.scratch\fantassin-v5\05_modele.blend` et
  `.scratch\fantassin-v6b\06b_modele.blend`. Ils s'ouvrent bien avec le `bpy` 5.3 du cloud (testé). Sans le PC allumé, la tâche
  cloud peut seulement repartir du GLB v5 (`livraison_v5/`, importable par `bpy.ops.import_scene.gltf`) et des références, ou
  attendre que Juan David rallume le PC et dépose les `.blend` (les copier alors dans `.scratch/` du cloud via l'app desktop).
  Prochaine session avec le PC : stager les deux `.blend`, ou les compresser (`File > Save` avec compression) pour passer < 100 Mo.
- GLB et textures de la v5 : `tools/blender/fantassin_refonte/livraison_v5/`. Scripts : `tools/blender/fantassin_refonte/v3…v6b/`
  (`fv4base.py`, `peinture4base.py`, `v4_*`, `v5_60_tete.py`, `v6_*`, `v6b_*`). Test Godot : `godot_valid.gd` (voir ci-dessus).
- Cloud : utiliser `import bpy` en Python (pas le MCP Blender), en mode sans interface. **Réserves à vérifier en premier** :
  (a) `bpy.ops.sculpt.brush_stroke` a besoin d'un contexte de vue 3D : si ça échoue sans interface, passer par les shape keys
  par zones ou le déplacement par carte de hauteur (déjà utilisé en v4) ; (b) Cycles : tester la cuisson sur CPU
  (`scene.cycles.device='CPU'`, peu d'échantillons) ; (c) pas de réseau hors GitHub/npm/PyPI : tables Poly Haven / ambientCG
  déjà utilisées sont à re-télécharger depuis le PC plus tard si besoin (listes et licences dans `livraison_v5/` /
  `CREDITS-fantassin-v4.md` et `…v5.md`) ; (d) les `.blend` ont été faits avec Blender 4.5.16, ouverts ici en 5.3 : réenregistrer
  sous un nouveau nom, ne pas écraser ; (e) rendus : `bpy` rend en CPU, prévoir des résolutions modestes ; (f) enregistrer
  souvent et ne pas commiter de `.blend` (trop gros) ; commiter scripts, textures et planches sur une branche `claude/<date>-fantassin-3d`.
- Les images de référence sont dans le dépôt (`design/art/concepts/fantassin_refs_2026-11-25/`) : les ouvrir avec Read pour
  comparer. Livrer les planches de comparaison dans `production/qa/evidence/fantassin-3d-<date>/` et les envoyer à Juan David.
- Quand la tâche quotidienne n'a plus de limite d'usage à sa disposition : s'arrêter après la tête v7 (étape 1) et laisser un
  compte rendu dans `production/daily-reports/<date>.md` ; ne rien installer dans le jeu.

## Reprise cloud du 2026-11-26 (tâche planifiée, PC éteint) — constats, rien de modélisé
- **Bloqué, tête v7 non commencée.** Le point de départ prescrit (étape 1 : `fantassin-v6b\06b_modele.blend`, objets
  `TETE6`, `TETE6_N3`, `TETE6_LO`, `TETE6_HI`, `base_P0.npy`, `fissures.json`) n'existe que sur le PC. Les scripts
  `v6b/*.py` en dépendent entièrement (chemins Windows `W6`, données intermédiaires `.npy` / `.json` absentes du dépôt).
- Réserves vérifiées dans le cloud (bpy 5.3.0 depuis PyPI, `pip install --break-system-packages bpy`, Python 3.13) :
  (a) **`bpy.ops.sculpt.brush_stroke` échoue sans interface** (« poll() failed, context is incorrect ») : pas de
  sculpt par pinceau ici, seulement des champs de déformation sur les sommets (numpy), comme `forme_b` de la v6b ;
  (b) Cycles CPU rend (256 px, 16 échantillons : 3 s) ; (e) Workbench (1,6 s) et EEVEE (40 s, erreurs EGL sans effet)
  rendent aussi ; le GLB v5 s'importe (`Fantassin` 15 286 sommets / 21 073 faces, `Cheveux` 3 280 faces, `Epee`,
  `Lames`, `Fantassin_Rig`). La tête est dans le maillage `Fantassin` (pas d'objet séparé).
- Pourquoi ne pas repartir du GLB v5 : la v5 est la version jugée la plus loin du visage voulu (« visage et cheveux
  insuffisants ») et la seule technique possible ici (champs numpy) est celle qui a plafonné en v6b. Repartir de zéro
  sans le sculpt de la v6 referait le chemin v3 → v6b à l'aveugle, ce que la consigne n° 4 ci-dessous interdit.
- Le commit de Juan David « tache qui reprend » (2026-11-25) a ajouté `design/art/Personnages/Fantassin/` (7 images
  ChatGPT et « outils etc ») : mêmes formats, un pour un, que les 8 images de `fantassin_refs_2026-11-25/` hors
  splash (octets différents : vraisemblablement les originaux du PC). Aucune référence nouvelle.
- **Pour débloquer** (prochaine séance avec le PC allumé et l'app Claude desktop ouverte) : déposer dans le cloud
  `.scratch\fantassin-v6b\06b_modele.blend` (réenregistré avec compression pour passer sous 100 Mo) et le dossier
  `.scratch\fantassin-v6b\` (fichiers `.npy`, `.json`), ou travailler directement avec le MCP Blender du PC.

## Prochaine étape (dans l'ordre)
1. **Tête v7 seule**, puis arrêt et planche : références en haut (face, profil gauche consumé, profil droit sain), modèle dessous
   aux mêmes angles ; trois caméras orthographiques calées sur ces images, écarts de repères mesurés (cible < 3 % de la
   hauteur de tête sur les trois vues) ; bouche petite et fine, nez droit à arête nette, menton ferme, regard dur ;
   peau avec pores et cicatrice ; moitié consumée à écailles déchiquetées avec fissures aux positions des références ;
   cheveux en mèches lenticulaires courbes en S (courbes natives Blender, 4 couches, ≤ 3 500 tris). Partir de
   `fantassin-v6b\06b_modele.blend` et des scripts `tools/blender/fantassin_refonte/v6b/` (`chaine_forme()` puis
   `chaine_peinture()`, ~150 s par minuteur). Vérifier la planche soi-même avant de la montrer à Juan David.
2. Si la tête est validée par lui : reprendre le corps depuis la v5 avec la planche d'objets (torse à plaques rivetées,
   jupe de plaques, trous dans la cape, bandages de jambes, bracelets rivetés, lames et épée plus larges), IoU 0,88+,
   cape accroupie et sangles ; cuisson normale/occlusion/courbure ; contrôles chiffrés ; test Godot ; planche finale.
3. Validation par Juan David sur rendus, puis seulement : animations, intégration (`assets/models/characters/chr_fantassin_anim.glb`,
   nœud `Cheveux` et os `epauliere` nouveaux), captures depuis la caméra de jeu, suite GdUnit4, PR.
4. Si le sculpt par script plafonne encore sur la tête : le dire à Juan David avec les rendus (ne pas insister à l'aveugle) ;
   ne PAS lui demander de sculpter.

## Tête v7 — séance PC du 2026-11-26 (MCP Blender, Blender 4.5.16) : livrée pour avis, PAS validée
Planche : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v7-tete.jpg` (références en haut, modèle dessous, puis 3/4 sain,
3/4 consumé, contre-plongée type splash) ; superposition 50 % sans cheveux : `…/fantassin-v7-tete-superposition.jpg`.
- **Fichiers PC** : `.scratch\fantassin-v7\07_modele.blend` (171 Mo, non commité) : `T7` (cage 3 909 sommets + Multires 3),
  `T7_HI` (248 000 faces), `T7_LO` (5 382 tris, 1 îlot UV, couture à l'arrière du crâne), `OEIL7_L/R`, `HAIR7` (courbes natives),
  `Cheveux7` (184 mèches, 3 300 tris). Textures 2048 : `tex7\chr_fantassin_v7_tete_{albedo,normal,orm,emission}.png`,
  `chr_fantassin_v7_cheveux.png`. Scripts : `s7\` = `tools/blender/fantassin_refonte/v7/` (chemins Windows dans `v7lib.py` / `v7pc.py`).
  L'ancien essai `07_tete.blend` (2026-11-25 soir) et le brouillon cloud du matin ne servent plus.
- **Chaîne** (dans Blender, `sys.path` += `s7`) : `v7_calage` (repères, RBF, profil dense) sur la tête du Human Base Mesh (`CORPS`
  coupé à z > 1,435, PAS le sculpt v6b) → `v7_30_sculpt` (`passe1`, `crane_compact`, `passe2`, `oreilles_rentrees`) →
  `v7_40_lo` (`hi`, `lo`, `uv`, `cuire`) → `v7_50_peinture.peindre` → `v7_60_rendu` (`mat_tete`, `yeux`, `lumieres`, `livraison`,
  `comparaison`) → `v7_70_cheveux.tout`. Chaîne complète ≈ 30 à 40 s : lancer par `K.bg(nom, fn)` (résultat `bg_<nom>.json`).
- **Écarts de repères (% de la hauteur de tête, moyenne / max)** — base → après calage et sculpt :
  face 1,16 / 3,14 → 0,27 / 1,06 ; profil droit (sagittal) 3,97 / 8,81 → 1,47 / 3,06 ; profil gauche 4,76 / 9,46 → 1,88 / 3,68 ;
  silhouette dense des profils 0,81 / 4,87 et 0,90 / 4,07 → 0,58 / 4,33 et 0,75 / 2,69. Hors plan : gonion de profil 12,6 → 5,1.
  **Cible < 3 % atteinte de face, pas sur les profils** (reste : sous-nez 3,0-3,1, nasion gauche 3,7, zygion 3,1, gonion 5,1).
  Le calage des profils plafonne vers 3 % : les deux profils sont des vues en perspective qui ne se recoupent pas entre elles.
- **Méthode de peau (nouvelle)** : les trois références sont projetées sur le bas-poly par les similitudes du calage (test de
  profondeur, masque cheveux / fond, raccord par orientation), bouchage par diffusion, cuir chevelu peint ; émission = turquoise
  des références ; relief fin (pores, écailles, fissures) tiré de la peinture et fondu dans la normale cuite. La cicatrice,
  les rougeurs, les cernes et les fissures viennent donc des images de Juan David, aux positions des références.
  Couverture directe des références : 27 % de l'îlot (visage) ; 73 % bouché ou peint (crâne, nuque, cou).
- **Défauts connus (sans complaisance)** : cheveux encore loin (cartes visibles, pas la masse bouclée des références, dessous
  gris des cartes vu de côté) ; pointe du nez trop relevée de profil ; bouche plus large et plus épaisse que la référence ;
  raccords de bouchage visibles (taches claires joue saine, bas du cou en aplat) ; œil sain à iris trop clair, œil consumé sans
  pupille lisible ; mâchoire encore large de face ; oreilles peu détaillées ; reflets de peau trop brillants.
- **Pièges** : `bpy.ops.sculpt.brush_stroke` appelé DIRECTEMENT dans un appel MCP a fermé la connexion (Blender a survécu) :
  toujours passer par `K.bg`. `rm` est refusé dans le dossier connecté (`sculpt_log_v7.json` cumule plusieurs essais).
  `K.img` rend les valeurs du fichier (sRGB), `K.save` écrit tel quel. `bpy.ops.uv.unwrap` de 4.5 ignore parfois la couture
  s'il reste des faces détachées : `uv()` supprime les petites composantes avant.
- **Suite si Juan David veut continuer la tête** : cheveux (mèches plus larges en touffes, 2 passes d'ombrage, ou cartes
  cuites depuis des courbes rendues), nez (dos droit, pointe abaissée), bouche (resserrer les commissures), yeux, raccords.

## Tête v8 — séance PC du 2026-11-26 (suite) : style peint de l'illustration, livrée pour avis, PAS validée
Référence de style validée par Juan David : `design/art/concepts/fantassin_refs_2026-11-25/tete_face_illustration.png` (3D peinte
à la main type Arcane, PBR normal, ni contour noir ni cel-shading). Les profils réalistes ne servent plus que pour la forme de profil.
Planche : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v8-tete.jpg` (illustration en haut ; dessous face, 3/4 consumé,
profil sain) ; `…-autres-vues.jpg` (3/4 sain, profil consumé, dos) ; `…-superposition.jpg` (argile à 50 % sur l'illustration).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v8\08_modele.blend` (37 Mo) : `T8_BASE` (bas-poly v7 nettoyé, jamais déformé),
  `T8` (5 262 tris, 1 îlot UV hérité de la v7 + un îlot minuscule sous le cou), `OEIL8_L/R` (100 tris chacun), `Cheveux8`
  (102 mèches, 3 060 tris). Textures 2048 : `tex8\chr_fantassin_v8_tete_{albedo,normal,orm,emission}.png`, `chr_fantassin_v8_cheveux.png`.
- **Scripts** : `tools/blender/fantassin_refonte/v8/` = `.scratch\fantassin-v8\s8\`. Chaîne complète ≈ 25 s, à lancer par `K.bg` :
  `F.appliquer(); F.yeux(); PE.peindre(2048); RE.yeux(); RE.mat_tete(); RE.lumieres(); CH.construire(); RE.planche(sortie)`.
  - `v8_forme` : champ 2D (x, z) par plaque mince entre repères du bas-poly v7 (`SRC`, cm) et pixels de l'illustration (`ILLU`),
    appliqué à toute la profondeur ; puis retouches de profil (nez, lèvres, menton, joues, arcades, oreille), cou calé en largeur
    sur l'illustration, coupe plane à z = 148,3 cm, lissage léger. Échelle : ligne des yeux → menton = 391 px = 10,8 cm.
  - `v8_peinture` : aucune projection d'image. Par texel (position 3D, normale) : ombres franches cuites (lancer de rayons vers
    une lumière haute + lambert en 3 tons), traits du visage posés dans le repère de l'illustration (sourcils, cils, lèvres, narines,
    creux de joue), écailles = une feuille pointue par graine, posées en tuiles, frontière = contour des feuilles, fissures =
    polylignes relevées sur l'illustration + arêtes d'un Voronoï grossier sur les côtés, cuir chevelu sombre, rugosité 0,8.
  - `v8_cheveux` : rubans lenticulaires (3 sommets en travers, 30 tris par mèche), mèches automatiques depuis un épi avant +
    23 mèches posées à la main (`FRANGE` : frange, tempes, sommet), texture 4 colonnes peinte (rubans, liseré bleu des bords).
  - `v8_rendu` : matériaux Principled, yeux bas-poly procéduraux (œil consumé : émission turquoise sans pupille), lumières, planches.
- **Écarts de face (% de la hauteur de tête 19,5 cm), relus à l'œil sur une grille de 0,5 cm (±0,5 %)** : moyenne ≈ 0,7 % sur
  20 repères ; max ≈ 2,6 % (haut de l'oreille) ; coin interne de l'œil et bas de mâchoire ≈ 1,1 % ; le reste < 1 %.
  Ce n'est pas une mesure automatique : les repères `SRC` ont dû être corrigés deux fois (mâchoire lue 1,2 cm trop large au départ).
- **Ressemble** : proportions du visage de face, cou large, mâchoire marquée, petite bouche fermée, sourcils épais, peau chaude mate
  à ombres franches, moitié consumée (feuilles bleu sombre, frontière déchiquetée, fissures turquoise lumineuses, œil sans pupille).
- **Ne ressemble pas (sans complaisance)** : cheveux = amas de plumes larges, sans la raie ni les grandes mèches en S orientées du
  dessin, pointes peu recourbées (un essai de crochets plus forts a donné des aiguilles : annulé), dessus plat, trop de bleu de côté ;
  la frange masque une partie de l'œil sain ; regard sain trop ouvert et iris encore clair ; nez encore un peu tombant de profil ;
  oreilles décollées et sommaires ; fissures plus droites et plus fines que le dessin, étirées vues de 3/4 (posées en projection
  de face) ; pas de halo (bloom) ; facettes du bas-poly visibles dans les ombres cuites ; pas de cuisson haut-poly (normale tirée de
  la peinture seulement).
- **Pièges nouveaux** : `device_stage_files` (PC → cloud) est le moyen fiable de relire un rendu en pleine définition ; écrire les
  scripts côté PC par `open(...).write(...)` dans un appel MCP puis les rapatrier ; un lissage après le calage rétrécit le cou (compensé
  dans `COU`) ; le champ 2D déplace aussi ce qui est derrière le repère (oreille, nuque).
- **Suite si Juan David valide la direction** : cheveux à refaire par mèches dessinées à la main (30 à 40 guides relevés sur le
  dessin au lieu du champ automatique), paupière haute plus basse, halo d'émission, oreilles, puis rig et corps.

## Visage v9 — séance PC du 2026-11-26 (fin de matinée) : illustration projetée sur une vraie tête humaine, livrée pour avis, PAS validée
Motif : Juan David a rejeté la v8 (« visage amorphe et pas trop humain » : regard, nez, bouche, proportions, mâchoire, oreilles, moitié
consumée). Les cheveux sont hors sujet ici (crâne ras peint avec ligne d'implantation, objet `Cheveux8` masqué, non refait).
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v9-visage.jpg` (illustration en haut ; face, 3/4 sain, profil sain ;
3/4 consumé, profil consumé, contre-plongée), `…-gros-plan.jpg`, `…-cote-a-cote.jpg` (illustration et rendu de face au même cadre).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v9\09_modele.blend` : `H9_BASE` (tête du Human Base Mesh d'origine = `CORPS` de
  `07_modele.blend` coupé à z > 1,435 m, 3 909 sommets en quads, jamais déformée), `H9` (même topologie, déformée), `H9_LO` (5 049 tris,
  1 îlot UV, orbites et sac de bouche supprimés, cou coupé à z = 148,3 cm), `OEIL9_R` (sain) / `OEIL9_L` (consumé), 208 tris chacun :
  **5 465 triangles au total**. Textures 2048 : `tex9\chr_fantassin_v9_tete_{albedo,emission,orm,normal}.png` (normale plate),
  `chr_fantassin_v9_oeil_{R,L}.png` (256). `Cheveux8`, `T8`, `CORPS` restent dans le fichier, masqués.
- **Pourquoi repartir de `CORPS`** : les bas-poly v7 / v8 (décimation d'un sculpt par script) étaient mous, sans paupières ni plans ;
  la tête d'origine du Human Base Mesh a une vraie anatomie (paupières, lèvres, narines, oreilles en boucles propres).
- **Scripts** : `tools/blender/fantassin_refonte/v9/` = `.scratch\fantassin-v9\s9\` (+ `reperes9.json`, à poser dans `fantassin-v9\`).
  Chaîne complète ≈ 15 s, par `K.bg` : `F.former(); L.tout(); PE.peindre(2048); RE.mat_tete(); RE.mat_yeux(); RE.lumieres(); RE.planche_finale(sortie)`.
  - `v9_forme` : repères = **indices de sommets** (`trouver()` → `reperes9.json`) + demi-largeurs de silhouette ; plaque mince 2D de face
    (crâne, cou et nuque en simple similitude), oreilles glissées et couchées à part, ligne médiane recalée en profondeur sur le profil
    droit (`PROFIL`), dos du nez droit, plans (arcade, pommette, joue creuse, commissures), bord libre des paupières posé sur les courbes
    du dessin (`PAUP_H` / `PAUP_B`), paupières plaquées sur le globe. `mesurer()` donne les écarts de face automatiquement.
  - `v9_lo` : suppression de l'intérieur, coupe, réduction du crâne et du cou seulement, UV (loupe sur le visage, gamma 0,42), globes.
  - `v9_peinture` : illustration projetée de face (test de visibilité, masque = polygone du visage + mèches détectées par couleur et par
    contraste local, lumière de contour bleue et reflets retirés) ; côté sain hors projection = diffusion en pyramide + ombrage doux ;
    côté consumé hors projection = **profil gauche de référence projeté de côté** (teintes ramenées à la palette de l'illustration),
    reste par diffusion ; émission = turquoise des deux images ; cuir chevelu ras ; œil sain peint (iris brun, limbe, pupille, ombre de
    paupière), œil consumé = lueur du dessin. Couverture directe de l'illustration : 29 % de l'îlot.
  - `v9_rendu` : Principled mat (spéculaire 0,12), EEVEE, lumières neutres, planches.
- **Écarts de face (% de la hauteur de tête 19,5 cm, `F.mesurer`)** : yeux 0,1 à 0,15 ; paupière haute 1,1 ; nez, bouche 0,0 ; menton 0,6 ;
  mâchoire 0,0 à 0,9 ; tempe 0,2 ; pommette 2,1. Réserve : pour les repères par sommet l'écart est nul par construction (la plaque mince
  les pose) ; seule la silhouette (mâchoire, tempe, pommette) est une vraie mesure. Oreilles 7 à 10 % : repères du dessin cachés par les
  cheveux, oreilles volontairement moins décollées. Sourcils : dans la texture projetée. Profil : ligne médiane à 0,1 cm du profil droit.
- **Ressemble** : visage humain et dur de face et de 3/4 (sourcils froncés, œil mi-clos sous la paupière, nez droit, bouche fine fermée,
  mâchoire anguleuse, cou large), teinte et ombres peintes du dessin, moitié consumée du dessin avec sa frontière déchiquetée et ses
  fissures, œil consumé lumineux, peau mate sans contour ni cel-shading.
- **Ne ressemble pas (sans complaisance)** : peau un peu plus claire et plus lisse que le dessin (le front et la joue sous les mèches sont
  comblés par diffusion, sans coups de pinceau) ; œil sain peint par script, moins fin que le dessin, globe en ellipsoïde ; oreilles
  sommaires, texture floue ; côté consumé de profil = autre style (référence réaliste), plus sombre, sans les feuilles du dessin ; nuque
  et arrière du cou en aplat ; frontière sain / consumé arbitraire derrière la tête ; petit îlot sombre sous le menton ; facettes du
  bas-poly visibles sur la joue en lumière rasante ; pas de carte normale (pas de cuisson) ; sourcil qui s'étire un peu vers la tempe de profil.
- **Pièges nouveaux** : `device_bash` voit le dossier sous `$HOME/mnt/best-slayer/` : écrire et corriger les scripts par là (heredoc,
  `python3` de remplacement), puis `importlib.reload` dans Blender ; une diffusion en pyramide prend la couleur du moindre texel à poids
  faible : seuiller franchement les masques (sinon les bords de mèches reviennent en balafres) ; le masque d'émission « turquoise »
  rate le cœur blanc de l'œil consumé (seuil sur la luminance pour le globe) ; un pavage en miroir du dessin sur le côté donne des croix.
- **Suite si Juan David valide le visage** : cheveux (30 à 40 mèches dessinées à la main sur ce crâne), oreilles, carte normale cuite
  depuis un sculpt fin de `H9`, puis raccord au corps v5 et rig.

## Visage et cheveux v10 — séance PC du 2026-11-26 (midi) : corrections du visage v9 + cheveux en mèches dessinées, livrée pour avis, PAS validée
Motif : Juan David trouve la v9 « déjà beaucoup mieux » et garde la moitié consumée telle quelle (non modifiée ici : même projection, même
frontière, mêmes fissures). Demandes : mâchoire, dessous du menton, oreilles, yeux et arcades, visage plus humain, teinte de peau, puis cheveux.
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v10-tete.jpg` (illustration en haut ; face, 3/4 sain, profil sain, profil
consumé avec cheveux ; dernière rangée : les mêmes sans cheveux), `…-cote-a-cote.jpg` (illustration / rendu de face), `…-autres-vues.jpg`
(dos, 3/4 consumé, contre-plongée).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v10\10_modele.blend` (copie de `09_modele.blend`) : `H9` (cage déformée), `H9_LO`
  (4 579 tris), `OEIL9_R/L` (208 chacun), `OREILLE10_R/L` (242 chacune) : **tête 5 479 triangles** ; `Cheveux10` : **3 197 triangles**
  (45 mèches + calotte de 162). Textures `tex10\chr_fantassin_v10_*` (tête 2048, oreilles 512 × 256, cheveux 1024 × 512, yeux 256).
- **Scripts** : `tools/blender/fantassin_refonte/v10/` = `.scratch\fantassin-v10\s10\` (+ `reperes9.json` dans `fantassin-v10\`). Chaîne ≈ 20 s,
  par `K.bg` : `V.former(); L.tout(); PE.peindre(2048); RE.mat_tete(); RE.mat_yeux(); RE.mat_oreilles(); RE.lumieres(); CH.construire();
  CH.texture(); CH.materiau(); RE.planche_finale(sortie)`. `v10pc`, `v10_forme` = copies de la v9 (chemins v10).
  - `v10_visage` : `plans` (arcade 0,45 → 0,06 cm, glabelle 0,30 → 0,08, globe et paupières reculés de 0,22, cerne 0,05, joue creuse
    SUPPRIMÉE et remplacée par une joue pleine, philtrum avec crêtes, boule du menton) ; `machoire` : bord de mandibule posé sur une ligne
    droite gonion → menton (`BY/BX/BZ`, largeurs de la silhouette du dessin), joue = surface réglée entre la pommette et ce bord (ni creux
    ni gonflement), dessous qui rentre sous le bord, léger sillon derrière l'angle. L'ombre peinte de la joue n'est PAS sculptée.
  - `v10_oreilles` : pavillon du Human Base Mesh aplati en membrane dans `v10_lo` (pas de trou) ; oreille = relief dessiné en polaire
    autour de la conque (contour `BORD` à la main ; anneaux conque, anthélix / tragus, gouttière, crête de l'hélix, bord, jupe ; lobe,
    antitragus, échancrure) ; texture peinte avec la même fonction de hauteur (creux sombres, crêtes claires), nette par construction.
  - `v10_peinture` : même projection qu'en v9 ; ajouts côté sain seulement : tranche basse du menton sortie de la projection (c'était
    l'îlot sombre), dessous du menton et de la mâchoire en ombre douce continue, frontière simple sous le menton, gain 0,90 et teinte
    chaude (`REGL`), matière peinte légère (3 bruits doux, rougeur pommettes / nez, ombre de barbe, front un peu plus jaune ; pas de pores).
  - `v10_cheveux` : table `MECHES` écrite à la main (points de passage en cm, largeur, variante) ; chaque mèche est un volume à 5 arêtes
    (bande bombée + dessous), effilée, dernier point relevé en crochet ; calotte sombre dessous ; `balayer` couche les mèches des côtés
    vers l'arrière ; texture 4 variantes + dessous (rubans, racine sombre, liseré bleu des bords et des pointes, alpha doux aux deux bouts).
    `CH.controle()` : œil sain caché 0 %, oreilles cachées 0 %.
- **Mesures** : teinte de la peau saine rendue / dessin (sRGB) : joue 0,52 / 0,50, pommette 0,54 / 0,51, cou 0,48 / 0,48, menton 0,55 / 0,58.
  Silhouette de face (`F.mesurer`, % de 19,5 cm) : gonion 2,7, bas de mâchoire 2,5 (relevé au premier passage de `machoire`, non refait après les derniers réglages), zygion 1,8.
- **Ressemble** : mâchoire carrée à bord droit et angle net sous l'oreille, joue plane ; dessous du menton propre et continu ; arcades
  douces, regard dur mais posé ; oreilles lisibles et plaquées ; peau chaude mate proche du dessin ; cheveux brun foncé en mèches larges
  effilées à liseré bleu, raie, frange en travers du front qui laisse l'œil sain visible, oreilles dégagées, nuque courte.
- **Ne ressemble pas (sans complaisance)** : **cheveux de profil et de dos** = lames rigides posées en éventail (lecture « casque » ou
  tresses), pas les grandes vagues en S du dessin ; volume au sommet plus plat que le dessin, pas de grands crochets en périphérie (les
  pointes sont courtes) ; rubans de la texture peu visibles ; oreilles un peu pointues en haut, anthélix simplifié (pas de branche en Y) ;
  œil sain toujours peint par script (moins fin que le dessin) ; petite marche de teinte au bas du menton côté sain de face ; pointillés
  sombres à la frontière sain / consumé derrière le cou (hérités de la v9) ; toujours pas de carte normale.
- **Pièges nouveaux** : supprimer le pavillon et reboucher (`holes_fill`) laisse des coutures : l'aplatir en membrane (moyenne des voisins,
  bord fixe) ; des mèches fines posées point par point donnent des tentacules : il faut une calotte et des mèches larges couchées dessus ;
  une section en losange donne une arête centrale dure : section à deux épaules ; effiler trop tôt donne des aiguilles.
- **Suite proposée** : refaire les cheveux de côté et de dos en 3 ou 4 grandes nappes sculptées (pas des mèches isolées) avec quelques
  mèches libres par-dessus, crochets plus longs en périphérie ; carte normale cuite ; œil sain ; puis raccord au corps v5 et rig.

## Tête v11 — séance PC du 2026-11-26 (après-midi) : glabelle adoucie, cheveux qui naissent du crâne, livrée pour avis, PAS validée
Motif : retours de Juan David sur la v10. Il garde la moitié consumée bleue et la mâchoire carrée (non modifiées : même projection, même
`machoire`). À corriger : « un problème avec l'arcade, surtout l'espace juste au-dessus du nez, très prépondérant » ; cheveux « complètement
décollés, une touffe posée au-dessus, et une sorte de ballon en dessous ».
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v11-tete.jpg` (illustration en haut ; face, 3/4 sain, profil sain, profil
consumé, dos), `…-six-vues.jpg` (les mêmes + vue du dessus), `…-relief-rasant.jpg` (matière grise, une seule lumière rasante : dessus, puis côté).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v11\11_modele.blend` (copie de `10_modele.blend`) : `H9_LO` 4 579 tris, yeux 2 × 208,
  oreilles 2 × 242 : **tête 5 479 triangles** ; `Cheveux11` : **3 181 triangles** (45 mèches + nappe de 286). `Cheveux10` reste dans le fichier,
  masqué. Textures `tex11\chr_fantassin_v11_*`.
- **Scripts** : `tools/blender/fantassin_refonte/v11/` = `.scratch\fantassin-v11\s11\` (+ `reperes9.json` dans `fantassin-v11\`). Chaîne ≈ 18 s,
  par `K.bg` : `V.former(); L.tout(); PE.peindre(2048); RE.mat_tete(); RE.mat_yeux(); RE.mat_oreilles(); RE.lumieres(); CH.construire();
  CH.texture(); CH.materiau(); RE.planche11(sortie)`. Contrôles : `RE.controle11` (6 vues), `RE.rasante` (relief), `CH.controle()`, `CH.racines()`.
  - `v11_visage.glabelle` : **la cause de la « barre » était géométrique** (glabelle 0,67 cm en avant du nasion sur 1,3 cm de haut, nasion en
    creux). La ligne médiane front → dos du nez est ramenée sur une droite (angle nasofrontal à peine marqué), fondu latéral 1,6 cm, puis
    lissage arcades + glabelle + racine du nez. Arcade reculée de 0,10 cm (au lieu d'avancée), globe reculé de 0,05 (au lieu de 0,22).
    La texture projetée n'a pas été retouchée : les sourcils froncés du dessin restent, sans barre sombre entre eux.
  - `v11_visage.crane` : dôme comprimé de 16 % au-dessus de z = 173,2 cm.
  - `v11_cheveux` (réécrit) : tout est exprimé par rapport à la surface du crâne. Point de passage = (azimut, élévation, décollement) vu
    du centre `F.C0` ; racine à décollement 0 (enfoncée de 0,15 cm). La **calotte ellipsoïdale de la v10 (le « ballon », jusqu'à 4-5 cm du
    crâne) est supprimée** et remplacée par une nappe qui épouse le crâne (0,1 à 0,7 cm), bord en dents sur la ligne d'implantation
    `F.LIGNE`. Mèches en tuiles : nuque, tour bas, tempes / dessus des oreilles / pattes, tour haut, couronne, dessus (raie côté consumé),
    frange, épis. Un seul arc latéral par mèche (`courbures`, graine fixe), largeur tenue jusqu'à mi-longueur puis pointe en griffe,
    repère transporté depuis la racine (sinon les rubans vrillent).
  - `v11_peinture` : cuir chevelu brun foncé de racine, sur la même ligne `F.ligne` que la nappe (plus de peau nue sous les mèches).
  - `v11_oreilles` : contour du haut du pavillon élargi et arrondi.
- **Mesures** : racine de chaque mèche à 0,15 cm sous la surface (max = moyenne) ; nappe à 0,7 cm au plus ; œil sain caché 0,5 % ;
  oreilles cachées 0 %. Ligne médiane après correction (y, z cm) : front −12,6 / 171,2 → −12,96 / 169,3 → nasion −13,03 / 167,7 → dos du
  nez −13,5 / 166,4 (v10 : glabelle −13,30, nasion −12,63) : plus de bosse ni de marche. Sommet du crâne 177,0 cm (v10 : 177,7) ;
  chevelure de x = −13,0 à +12,6 cm, sommet 181,4 cm (v10 : jusqu'à 184,2 cm et 12 cm derrière le crâne).
- **Ressemble** : front → nez en pente douce de face, de 3/4 et de profil ; cheveux attachés à la tête, sans vide ni boule dessous, raie,
  frange en travers du front, œil sain et oreilles visibles, brun foncé à pointes bleutées, volume sur les côtés et au sommet.
- **Ne ressemble pas (sans complaisance)** : les mèches restent des **feuilles pointues presque droites**, pas les grandes vagues en S à
  crochets du dessin (un essai de S + crochets marqués a donné des aiguilles et des rubans froissés : annulé) ; masse plus étroite et plus
  basse que le dessin (≈ 375 px contre 440 de large, estimé à l'œil sur la planche) ; de dos, couronne de pointes régulière (« hérisson ») ; de profil, lecture de coupe
  courte dégradée : bande sombre de nappe entre l'oreille et les mèches, tempe nue ; pas de mèches descendant derrière les oreilles
  jusqu'à la mâchoire comme sur le dessin ; petite marche de teinte au bas du menton **non corrigée** ; œil sain et frontière arrière du
  côté consumé inchangés ; toujours pas de carte normale.
- **Pièges nouveaux** : `view_layer.material_override` n'a pas d'effet sur le rendu EEVEE lancé par script ici : remplacer les matériaux
  des objets puis les remettre (`RE.rasante`) ; cloud → PC : `device_commit_files` depuis `/mnt/user-data/outputs/` (un nom neuf à chaque
  fois), puis corrections par `python3` de remplacement dans `device_bash` ; un dernier point de passage qui saute en décollement donne une
  aiguille : monter le décollement progressivement ; 7 segments par mèche ne tiennent pas une courbe en S.
- **Suite proposée** : cheveux sculptés en 8 à 12 gros volumes fermés (touffes modelées, pas des rubans) pour obtenir les vagues et les
  crochets du dessin, ou cartes cuites depuis un groom haut-poly ; marche du menton ; carte normale ; puis raccord au corps v5 et rig.

## Tête v12 — séance PC du 2026-11-26 (fin d'après-midi) : mâchoire recarrée, vraie coupe en groupes de mèches, plus de bleu, livrée pour avis, PAS validée
Motif : retours de Juan David sur la v11. Il garde la moitié consumée bleue, l'arcade / glabelle adoucie et les cheveux collés au crâne.
À corriger : « il n'a plus trop un visage de mâchoire carrée » ; cheveux « juste un palmier alors qu'il y a une vraie coupe » ; retirer
tous les reflets / liserés bleus des cheveux (c'était la lumière de contour du dessin, pas la couleur) : brun foncé chaud.
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v12-tete.jpg` (illustration en haut ; face, 3/4, profil sain, profil
consumé, dos), `…-six-vues.jpg` (les mêmes + vue du dessus).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v12\12_modele.blend` (copie de `11_modele.blend`) : `H9_LO` 4 580 tris, yeux 2 × 208,
  oreilles 2 × 242 : **tête 5 480 triangles** ; `Cheveux12` : **3 462 triangles** (24 groupes, 77 pointes, nappe de 180). `Cheveux11` reste
  dans le fichier, masqué. Textures `tex12\chr_fantassin_v12_*`.
- **Scripts** : `tools/blender/fantassin_refonte/v12/` = `.scratch\fantassin-v12\s12\` (+ `reperes9.json` dans `fantassin-v12\`). Chaîne ≈ 22 s,
  par `K.bg` : `V.former(); L.tout(); PE.peindre(2048); RE.mat_tete(); RE.mat_yeux(); RE.mat_oreilles(); RE.lumieres(); CH.construire();
  CH.texture(); CH.materiau(); RE.planche11(sortie)`. Contrôles : `RE.controle11` (6 vues), `CH.controle()`, `CH.bleu_texture()`,
  `V.enveloppe` (demi-largeur de face par hauteur). L'espace de noms Python ne survit PAS d'un appel MCP à l'autre : réimporter à chaque appel.
  - `v12_visage.carrer` : **la mâchoire v10 / v11 était ovale de face** (5,0 cm de demi-largeur au gonion pour 5,8 sur le dessin : le bord
    de mandibule de `machoire` n'atteignait pas sa cible). Champ lisse `dx = D(z) × poids(|x| / enveloppe)` qui pousse le bas du visage sur
    la silhouette `CARRE` (2,55 à z 157,05 ; 3,95 à 158,0 ; 5,90 à 159,7 ; 6,10 à 161,5 ; 6,20 à 163,6), bouche / nez / menton médian
    intacts, puis lissage des joues (plans, bord gardé net). `BX` / `BZ` élargis (menton plus large, gonion plus bas). Lissage local du bas
    du menton (deux crans de maillage hérités). Glabelle et crâne v11 inchangés.
  - `v12_cheveux` (réécrit) : un **groupe** = nappe épaisse à plis (K crêtes, vallées, bombée en travers, fermée dessous) posée sur une
    ligne de coupe écrite à la main en (azimut, élévation, décollement), qui se divise en K pointes effilées en griffe. Paramètres par
    groupe : largeur, K, onde latérale (`sweep`), crochet latéral (`curl`), crochet vers l'extérieur et le haut (`hook`, `hz`), longueur des
    pointes. Coupe : raie côté consumé (x ≈ +3 cm, les nappes du côté sain recouvrent les racines de l'autre côté) ; `A0`-`A4` et `B1`-`B3`
    dessus (volume, pointes dressées) ; `F1` grande frange diagonale raie → tempe saine, `F2` mèche entre les yeux, `F3` frange côté
    consumé ; `S1`-`S4` par côté (patte devant l'oreille jusqu'à la mâchoire, dessus de l'oreille, derrière l'oreille, arrière) ; `D1`, `D2`
    dos ; `N1`, `N2±` nuque jusqu'au haut du cou. `crane()` tire maintenant le rayon du centre vers l'extérieur.
  - **Couleur** : texture opaque brun chaud (racine 0,064 / 0,036 / 0,028 → pointe 0,205 / 0,123 / 0,085, valeurs du fichier), plus de
    liseré, plus d'alpha, émission nulle. `CH.bleu_texture()` : 0 texel où le bleu dépasse le rouge (B / R max 0,5). Les lumières de contour
    de `RE.lumieres` sont passées du bleuté au blanc chaud (sinon le rendu remettait du bleu sur les cheveux).
  - `v12_peinture` : masque `bas_menton` élargi et fondu plus long (menton plus large).
- **Mesures** : demi-largeur de face (cm) 3,36 à z 157,5 ; 4,66 à 158,5 ; 5,81 à 159,7 ; 5,78 à 161,5 ; 6,48 à 163,6 (v11 : 5,0 à 5,1 entre
  159,5 et 161). `F.mesurer` : gonion 0,02 %, zygion 0,31 %, mâchoire haute 2,2 %, mâchoire basse 5,3 % (menton volontairement plus large
  que le dessin). Chevelure : x de −13,5 à +13,6 cm, sommet 183,0 cm, nuque jusqu'à 155,8 cm ; œil sain caché 0 % ; oreilles cachées 3 à 4 %.
- **Ressemble** : mâchoire carrée de face et de 3/4 (côtés presque verticaux, angle net à hauteur de bouche, droite jusqu'à un menton
  large) ; de face la coupe se lit : volume au sommet, raie, grande frange en diagonale qui laisse l'œil sain visible, mèche entre les
  yeux, pattes le long du visage, nuque étagée de dos ; brun chaud, aucun bleu ; cheveux attachés au crâne.
- **Ne ressemble pas (sans complaisance)** : les groupes restent **raides** (planches bombées à griffes courtes, pas les grandes vagues en
  S ni les longs crochets du dessin) ; pointes du dessus en « cornes » horizontales de face et de dos ; couronne confuse de profil ; masse
  moins large et moins ronde que le dessin ; bande sombre de cuir chevelu au-dessus de l'oreille de profil ; fibres peintes un peu
  « bois » ; marche de teinte du menton **atténuée, pas supprimée** (arête verticale sous le menton, coupure `px < MID + 10`) ; œil sain,
  frontière arrière du côté consumé et absence de carte normale inchangés.
- **Pièges nouveaux** : corriger chaque sommet le long de la normale du point le plus proche froisse les nappes dès 5 cm de décollement
  (mélanger avec le repère lissé du groupe) ; une pointe dont la fin `tau` passe avant le début `ts` se replie en épine ; un rayon tiré de
  l'extérieur vers le centre touche les épaules aux élévations basses ; inclure les oreilles dans l'arbre de collision fait des ailes.
- **Suite proposée** : sculpter à la main (ou au pinceau, multires) les 8 groupes du dessus pour obtenir les vagues et les longs crochets,
  ou partir d'un groom haut-poly cuit ; couvrir le dessus de l'oreille ; marche du menton ; carte normale ; puis raccord au corps v5 et rig.

## Tête v13 — séance PC du 2026-11-26 (soir) : nouvelles références (tête chauve 3 vues, cheveux 4 vues), livrée pour avis, PAS validée
Motif : Juan David a fourni deux planches faites exprès, qui **remplacent les anciennes pour la tête et les cheveux** :
`design/art/concepts/fantassin_refs_2026-11-26/tete_chauve_3vues.png` (face, profil droit sain, profil gauche consumé ; visage et tache bleue
validés) et `cheveux_4vues.png` (face, 3/4, dos, dessus ; brun foncé chaud sans bleu, à « plaquer simplement sur la forme du crâne »).
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v13-tete.jpg` (références en haut ; dessous face, 3/4, profil sain,
profil consumé, dos, dessus), `…-six-vues.jpg` (les mêmes en grand), `…-chauve.jpg` (références / mêmes cadres rendus sans cheveux / 3/4 et
dos), `…-superposition.jpg` (référence, mélange 50 %, argile, pour les 3 vues).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v13\13_modele.blend` (copie de `12_modele.blend`) : `T13` 4 580 tris, `OEIL13_L/R`
  2 × 208, `OREILLE13_L/R` 2 × 242 : **tête 5 480 triangles** ; `Cheveux13` : **3 450 triangles** (91 rubans). Les objets v12 (`H9_LO`,
  `OEIL9_*`, `OREILLE10_*`, `Cheveux12`) restent dans le fichier, masqués, et servent de source (jamais modifiés). Textures `tex13\chr_fantassin_v13_*`
  (tête 2048 : albedo, emission, orm, normale plate ; oreilles 512 ; yeux 256 ; cheveux 512). Références : `.scratch\fantassin-v13\refs\`.
- **Scripts** : `tools/blender/fantassin_refonte/v13/` = `.scratch\fantassin-v13\s13\` (+ `reperes9.json` dans `fantassin-v13\`). Chaîne ≈ 20 s,
  par `K.bg` : `F.recaler(); CH.texture(); CH.construire(); PE.peindre(2048, cuir=CH.cuir); RE.materiaux(); RE.lumieres(); RE.planche13(sortie)`.
  Contrôles : `F.mesurer()`, `F.superposition`, `RE.controle_tete`, `RE.six`, `CH.controle()`.
  - `v13_refs` : lecture des 3 vues (px → cm), chaque vue normalisée sur sommet du crâne → menton (20,13 cm), masque de silhouette, repères
    lus à la main sur des agrandissements quadrillés (`REP_F`, `REP_P`), cadres de rendu identiques aux vues.
  - `v13_forme.recaler` : hauteurs sur les repères médians ; crâne par échelle radiale (de face, puis de profil) ; largeur par hauteur sur la
    silhouette de face ; mâchoire sur son propre bord (`MACH`, car le cou est aussi large qu'elle) ; yeux / ailes du nez / commissures par
    fonctions radiales ; profondeur par hauteur sur la moyenne des deux profils, détail du nez et des lèvres limité à la ligne médiane ;
    lissage des joues (marche héritée de la v12) ; oreilles posées sur leur boîte de référence ; globes déplacés avec les paupières.
  - `v13_peinture` : les 3 vues projetées en orthographique avec test de visibilité ; priorité à la vue de face partout où elle voit, profils
    pour les côtés, reste (dessus, arrière, dessous du menton : 16 % de l'îlot) par diffusion ; émission = turquoise des références ; cuir
    chevelu brun foncé sous la ligne d'implantation de `v13_cheveux.cuir`. Globes : vue de face lue directement.
  - `v13_cheveux` : chaque mèche est un ruban lenticulaire (3 sommets en travers, 10 segments resserrés vers la pointe) dont la racine est
    sur le cuir chevelu ; le chemin est tracé pas à pas avec collision sur la tête (décollement lent puis franc, ondulation en S dans le plan
    tangent, gravité, crochet final vers l'extérieur et le haut). Étages `N1`-`N2` (nuque), `B1`-`B5` (tour), couronne `C1`-`C3` autour d'un
    épi côté consumé, frange `F1`-`F7` dessinée à la main (points de passage azimut / élévation / décollement).
- **Mesures (% de la hauteur de tête 20,13 cm, lecture orthographique pure, moyenne / max)** — v12 → v13 : silhouette de face 4,6 / 42,7 →
  **0,33 / 2,67** ; contour avant des profils 3,3 → **0,31 et 0,37** (95e centile 0,9 à 1,0 ; max 2,5) ; contour arrière 8,4 à 9,8 → **0,9 à 1,1**
  (max 1,9 à 2,4) ; crâne radial de face 0,18 / 0,54, de profil 0,5 / 2,0 ; bord de mâchoire de face 0,53 / 2,19 ; yeux, ailes du nez,
  commissures posés à 0,0 (par construction). Réserve : **les vues de face et de profil ne s'accordent pas en hauteur au milieu du visage**
  (nez, sous-nez : jusqu'à 2,5 % d'écart entre elles) ; la géométrie est à la moyenne (≤ 1,45 % de chaque vue) et chaque vue est projetée à
  travers ses propres repères. Les maxima > 2 % sont au pli menton / cou, à la nuque basse et à la base du cou.
  Cheveux : œil sain caché 0 %, œil consumé caché 0 % ; texture B / R max 0,50 (aucun bleu), émission nulle.
- **Ressemble** : visage de face et des deux profils (mâchoire carrée, arcades, nez, bouche, menton, crâne), sourcils, moitié consumée et
  fissures turquoise de la référence, œil turquoise sans pupille, oreilles plaquées, peau mate ; cheveux attachés au crâne sans ballon ni
  vide, volume au sommet, frange en rideau qui laisse les deux yeux visibles, nuque étagée, pointes crochetées, brun chaud à racine sombre.
- **Ne ressemble pas (sans complaisance)** : les cheveux sont des **rubans plats** (lecture « papier découpé »), sans l'épaisseur ni les longues
  mèches fluides en S de la référence ; crochets plus courts et moins nombreux ; trou sombre visible près de la couronne de profil sain ;
  une lame large sur la joue saine de profil ; oreilles qui percent un peu la chevelure ; vue de dessus sans le tourbillon net de la référence ;
  œil sain sombre et mi-clos (globe enfoncé sous la paupière) ; frontière sain / consumé un peu molle près du nez ; oreilles héritées de la
  v10 (relief simple) ; base du cou et épaules = ancien maillage non recalé ; arrière du crâne par diffusion (raccord vertical, caché par les
  cheveux) ; toujours pas de carte normale.
- **Pièges nouveaux** : un masque de silhouette troué (zones de la référence proches du gris du fond) fausse une mesure radiale « premier
  pixel hors tête » : prendre le dernier pixel dans la tête ; un recalage « largeur par hauteur » seul ne peut pas tenir le dôme (pente infinie
  au sommet) : échelle radiale ; mesurer les contours par intersection des arêtes avec le plan, pas par les sommets (maillage clairsemé = faux
  écarts de 9 %) ; un globe dont l'UV confond avant et arrière ne doit pas passer par le test de visibilité ; un spéculaire même faible sous
  six grandes lumières blanchit le globe ; un crochet tourné seulement dans le plan du ruban donne des faucilles plates.
- **Suite proposée** : cheveux en volumes (rubans épais à 5 sommets en travers ou touffes fermées, ≈ 5 000 à 6 000 tris : dépassement du
  budget à valider par Juan David) ou cartes alpha cuites depuis un groom ; ouvrir la paupière saine ; oreilles ; carte normale ; raccord
  au corps v5 et rig.

## Tête v14 — séance PC du 2026-11-26 (nuit) : cheveux en grosses mèches épaisses, cou soudé au buste v5, livrée pour avis, PAS validée
Motif : Juan David **valide le visage v13** (forme, texture, moitié consumée : ne plus y toucher) ; les cheveux sont « encore à travailler »
(rubans plats) ; puis « il y a un problème avec le cou », précisé : « le cou n'est pas bien relié au reste du buste ». Budget cheveux porté
à 6 000 triangles (tête + cheveux < 12 000).
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v14-cheveux.jpg` (référence cheveux en haut ; six vues ; en bas tête
chauve de référence et assemblage sur le buste), `…-cheveux-six-vues.jpg` (six vues en grand), `…-cou-buste.jpg` (assemblage tête + corps v5
en argile puis rendu : face, 3/4, profil sain, profil consumé, dos).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v14\14_modele.blend` (copie de `13_modele.blend`, qui reste intact). Objets neufs :
  `T14` (copie de `T13` coupée à z = 152 cm, 4 495 tris), `Cheveux14` (**5 886 triangles**, 99 mèches), `CORPS5` (objet `Fantassin` de
  `fantassin-v5\05_modele.blend`, lié, jamais modifié), `CORPS14` (copie de `CORPS5` sans son ancienne tête, coupée au même plan, 13 664 tris),
  `ASSEMBLAGE14` (test : `T14` + `CORPS14` soudés). Yeux et oreilles : objets v13 inchangés (seul le matériau de `OEIL13_R` change).
  **Tête + cheveux = 4 495 + 416 + 484 + 5 886 = 11 281 triangles.** Textures `tex14\chr_fantassin_v14_*`.
- **Scripts** : `tools/blender/fantassin_refonte/v14/` = `.scratch\fantassin-v14\s14\`. Chaîne ≈ 17 s : `import v14_chaine as C ; C.tout(sortie)`
  (`CO.corps(); CO.tete(); CO.souder(); CO.peau_cou(); CO.assembler(); RT.oeil(); CH.texture(); CH.construire(); PL.livraison(sortie)`).
  Contrôles : `CH.controle()`, `CO.assembler()` (arêtes de bord restantes à l'anneau), `PL.controle`, `PL.cou`. `v14_forme`, `v14_peinture`,
  `v14_refs`, `v14_rendu`, `v14pc` = copies renommées de la v13 (seuls `lumieres`, `reglages`, `raster`, `pyramide` et `K.*` servent).
  - `v14_cheveux` (réécrit) : une mèche = **tube fermé épais** (section à 5 sommets : deux bords, deux sommets de dessus bombé, dessous ;
    épaisseur ≈ 30 % de la largeur ; 7 à 9 anneaux ; racine enfouie de 0,45 cm, pointe effilée). Le chemin part du cuir chevelu, **marche sur
    le crâne** en suivant un champ de direction (radial depuis un épi côté consumé `EPI = (3,2 ; −1,0)`, tourné de 10 à 85° selon la
    distance : tourbillon ; plus gravité), ondule, se décolle, puis **vole librement en crochet** vers l'extérieur et le haut (`crochet`).
    Étages `N1`-`N2` (nuque en pointe), `B1`-`B5` (tour), couronne `C1`-`C2`, 3 mèches par-dessus l'épi (plus de trou), 6 mèches de lisière
    du front côté sain, frange et pattes dessinées à la main (`HEROS`), 9 mèches libres fines. Les mèches proches du visage sont déviées
    vers le bas et l'arrière (`biais`), celles au-dessus de l'oreille vers l'arrière ; `Tete.oreille` écarte les chemins des oreilles ;
    aucun sommet dans la tête (projection finale).
  - Texture cheveux 512 : brun chaud (moyenne sRGB 0,168 / 0,099 / 0,087), racine sombre → pointe plus claire, rainures longitudinales
    **peintes**, bords de mèche assombris ; rugosité 0,62, spéculaire 0,08, opaque, émission nulle, B / R max 0,55 (aucun bleu).
  - `v14_cou` : **raccord cou-buste**. Constat : la peau du corps v5 porte son propre cou et son ancienne tête ; la tête v13 s'arrêtait à
    z = 148,3 par un bord libre évasé (collerette) qui flottait autour du cou du corps (écart jusqu'à 1,4 cm, deux surfaces superposées).
    Correction : le corps est coupé à z = 152 (sous la pomme d'Adam, au-dessus des trapèzes ; l'ancienne tête, ses yeux et sa coque de cheveux
    sont supprimés de la copie), la tête au même plan ; la base du cou de la tête est fondue sur la forme du cou du corps sur 3 cm
    (déplacement max 0,89 cm, rien au-dessus de la mandibule) ; chaque anneau reçoit les sommets de l'autre : **141 sommets confondus des
    deux côtés, écart 0,000 cm, périmètre 39,5 cm, 0 arête de bord après soudure** (aucun vide). `modeler` : plis hérités du cou lissés,
    léger relief des sterno-cléido-mastoïdiens et de la pomme d'Adam. `peau_cou` : sur 2,8 cm au-dessus de l'anneau l'albedo et l'émission
    de la tête fondent vers les texels du corps (lus au point le plus proche), et la peau saine du cou glisse vers la teinte du corps.
  - `v14_retouches.oeil` : texture du globe sain éclaircie (moyenne 0,22 → 0,335, émission 0,30) ; forme et paupières intouchées.
- **Ressemble** : mèches épaisses à volume réel (plus de « papier découpé »), pointes effilées en crochet autour de la silhouette, étages
  lisibles de dos, nuque qui descend en pointe, frange qui laisse les deux yeux visibles (0 % caché), oreilles qui ne percent plus (couvertes),
  plus de trou à la couronne ni de bande de cuir chevelu, racines dans le crâne, brun chaud sans bleu ; cou continu avec le buste de face, de
  profil et de dos (plus de collerette ni de double surface).
- **Ne ressemble pas (sans complaisance)** : la chevelure reste **plus hirsute et moins fluide** que la référence : mèches assez droites,
  **S faibles**, mèches voisines qui se croisent au lieu de se ranger en nappes ; **vue de dessus = moulinet de pointes**, pas la spirale
  lisse et serrée de la référence ; volume du dessus moins haut et moins « coiffé », grande mèche balayée du front absente ; silhouette plus
  large sur les côtés ; liseré clair sur les arêtes des mèches (ombrage des flancs) ; rainures peintes simples. Cou : un peu long et moins
  musclé que les vues chauves (les épaules du corps v5 sont basses, non modifiées) ; la moitié consumée du cou s'arrête à l'anneau (le buste
  v5 n'a pas de zone consumée continue à cet endroit) ; teinte du cou un peu plus orangée côté corps. **Non fait** : frontière sain /
  consumé près du nez (essai abandonné : pastilles de peau dans les ombres du consumé ; l'albedo du visage reste celui de la v13) ; de très
  près, l'albedo v13 garde des éclats de projection autour des paupières.
- **Pièges nouveaux** : une carte normale tangente sur des tubes sans tangentes propres facette les mèches (retirée : rainures peintes) ;
  `Image.pixels` d'une image 8 bits sRGB rend déjà les valeurs du fichier (ne pas reconvertir) ; un test « arêtes de bord près de l'anneau »
  trop large compte les narines et les orbites ; lisser le cou déplace l'anneau hors du plan de coupe (le recaler avant de souder) ;
  une frange dont le dernier point de passage descend sous l'élévation 20° cache l'œil sain ; les mèches du tour proches du visage
  retombent sur la joue sans le biais vers l'arrière.
- **Suite proposée** : cheveux : regrouper les mèches en nappes peignées (3 ou 4 mèches parallèles par nappe, même phase d'ondulation),
  spirale du dessus dessinée à la main comme la frange, ou sculpt haut-poly cuit ; cou : épaissir trapèzes / remonter les épaules sur le
  corps (décision de Juan David), prolonger la zone consumée sur le buste ; poids de peau de `T14` à transférer depuis le corps, puis rig.

## Assemblage v15 — séance PC du 2026-11-26 (après-midi) : proportions tête / cou / corps, livré pour avis, PAS validé
Motif : Juan David : « la tête intégrée au corps a un COU DE 3 MÈTRES, regarde les PROPORTIONS » ; juger sur le **corps entier**, pas sur un gros
plan du cou ; « les cheveux, t'y es presque » (retouches légères seulement). Visage v13 inchangé (validé).
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v15-corps-entier.jpg` (splash art, vue A de `corps_T_et_A_face.png`,
puis corps entier face / 3/4 / profil / dos, tous à la même hauteur semelle → haut des cheveux ; lignes : bleu = sommet du crâne, rouge =
menton, jaune = creux des clavicules 145 cm), `…-avant-apres-corps-entier.jpg` (v14 en haut, v15 en bas, même mise en page),
`…-buste-controle.jpg` (contrôle secondaire, rendu et argile).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v15\15_modele.blend` (copie de `14_modele.blend`, intact). Objets neufs : `T15`,
  `OEIL15_*`, `OREILLE15_*`, `Cheveux15` (5 886 tris), `CORPS15`, `ASSEMBLAGE15` (17 947 tris). Textures `tex15\` (tête et corps : albedo,
  émission ; le matériau `Fantassin` du corps v5 n'est pas modifié, copie `Fantassin15`).
- **Scripts** : `tools/blender/fantassin_refonte/v15/` = `.scratch\fantassin-v15\s15\`. Chaîne ≈ 15 s par `K.bg` :
  `import v15_assemblage as A ; A.essai(1.04, 152.6) ; A.planche(sortie)` (mesures : `A.mesures()`, v14 : `A.mesures14()`).
  - `v15_cou` : copie de `v14_cou` ; la tête est mise à l'échelle autour du menton (`ECH`) puis descendue (`DZ`) ; `poids_cou` s'adapte à la
    hauteur restante entre mandibule et anneau (≈ 1 cm sous le menton quand la tête descend).
  - `v15_assemblage` : corps coupé à 152 cm, base du cou élargie (côtés et nuque, +14 %, naissance des trapèzes) ; cou de la tête évasé
    jusqu'à l'anneau du corps (plus haut vers la nuque) puis soudé sommet à sommet ; vêtements repoussés hors du cou ; cheveux resserrés
    sur les côtés (`serre` 0,86) et mèches libres sous le lobe remontées de 45 % (racines fixes) ; `degager_cheveux` sort les pointes
    entrées dans l'épaulière / le col (33 sommets) ; `consumer_corps` prolonge la peau consumée du cou vers la clavicule gauche.
- **Mesures (cm ; « tête » = menton → sommet du crâne)** — v14 → v15 : tête 20,13 → 20,92 ; hauteur 177,7 → 174,3 ; **8,83 → 8,33 têtes** ;
  menton 156,84 → 152,62 ; **cou visible menton → clavicules 11,8 → 7,6 cm (0,59 → 0,36 tête)** ; épaules (acromions 46,6) / largeur de tête
  3,15 → 3,03 ; largeur des cheveux 34,2 → 30,6. Soudure : 138 sommets des deux côtés, écart 0,000 cm, 0 arête de bord.
  Références lues au pixel (unité = œil → menton, plus fiable que le sommet du crâne caché par les cheveux) : sol → menton 18,4 (vue A) à
  20,7 (4 vues) ; v14 16,0 ; v15 15,0. Cou menton → col : réf. 0,62 à 0,82 ; v14 1,21 ; v15 0,75.
- **Jugement honnête** : le cou n'est plus long ; menton juste au-dessus du col, trapèzes qui montent, cou large. Les références sont
  à ~9,5-10 têtes : la tête v15 y est **plus grosse** que sur l'illustration (sol → menton 15,0 contre 18,4) ; l'agrandir encore (×1,16
  de l'essai précédent, 7,6 têtes) l'éloignait des références, la réduire changerait le visage validé : compromis × 1,04, à trancher par
  Juan David. Épaules du corps v5 encore un peu basses par rapport au menton (réf. : deltoïdes plus hauts) ; chevelure encore plus
  volumineuse que la référence sur les côtés et en profil.
- **Pièges nouveaux** : une hauteur de fondu fixe sous la mandibule n'atteint jamais 1 à l'anneau quand la tête descend (crête) ; une
  remontée de mèches appliquée sans masque `z < zr` écrase toute la chevelure au niveau du lobe ; un essai de proportion se juge avec
  la référence à la même hauteur et une unité lisible (œil → menton), pas en gros plan du cou.
- **Suite proposée** : décision de Juan David sur l'échelle (1,0 à 1,08) ; remonter légèrement deltoïdes / trapèzes du corps ;
  chevelure en nappes ; poids de peau de `T15` depuis le corps, puis rig.

## Bras, cou, cheveux v16 — séance PC du 2026-11-26 (après-midi) : livré pour avis, PAS validé
Motif : Juan David sur la v15 : « Les BRAS et le COU sont vraiment bizarres. Ses CHEVEUX arrivent jusqu'à SOUS le cou. » Visage validé : intouché
(déplacement maximal au-dessus de la mandibule = 0,000 cm). Échelle de tête v15 (× 1,04, menton 152,6) gardée : 8,33 têtes, cou visible menton →
clavicules 7,6 cm, conforme aux mesures v15 ; aucun rendu du corps entier ne montre de problème d'échelle.
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v16-corps-entier.jpg` (splash, vue A, face / 3-4 / profil / dos à la même
hauteur ; lignes bleu = sommet du crâne, rouge = menton, jaune = clavicules) et `…/fantassin-v16-buste.jpg` (ligne 1 : vue A + v15 avant ;
ligne 2 : splash + v16 après ; ligne 3 : buste de référence + v16 en argile ; même échelle).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v16\16_modele.blend` (copie de `15_modele.blend`, intact). Objets neufs : `CORPS16`, `T16`,
  `Cheveux16`, `ASSEMBLAGE16` (22 742 tris, corps 18 456 dont bras subdivisés). Yeux / oreilles : objets v15. Textures : celles de la v15 (inchangées).
- **Scripts** : `tools/blender/fantassin_refonte/v16/` = `.scratch\fantassin-v16\s16\` (+ copies des modules v15). Chaîne ≈ 2 s :
  `import v16_chaine as V ; V.tout() ; V.planches('c3')`.
  - `v16_corps` : un **champ de déplacement spatial** appliqué à la peau ET aux vêtements portés (brassards, bandes, gilet) de `CORPS16` et au cou de
    `T16` ; l'anneau de soudure reçoit le même déplacement des deux côtés (138 sommets, écart 0,000 cm, 0 arête de bord). Bras : une
    subdivision lissée de la peau des bras (788 faces → arrondis possibles), puis gonflements radiaux autour du centre réel de chaque section
    (repère de l'os Mixamo) : deltoïde rond, biceps, triceps, brachial, coude net, masse de l'avant-bras + brachio-radial, poignet élargi, mains × 1,07 ;
    lissage laplacien du champ à la racine du bras puis des positions au pli axillaire arrière (creux en coin hérité du v5, supprimé).
    Cou : élargissement général, crêtes des sterno-cléido-mastoïdiens (sternum → mastoïde), trapèzes arrière-côtés plus forts en bas, nuque ;
    trapèzes remontés de 1,7 cm max (pente cou → acromion), épaulière remontée de 1,36 cm (rigide, pas de pénétration), col repoussé hors du cou.
  - `v16_cheveux` : chaque mèche est raccourcie **le long de son axe** racine → pointe (épaisseur, effilement et crochet gardés), ligne de coupe
    selon l'angle autour de la tête : nuque 155,6 cm, côtés 160,0 (lobes dégagés), avant inchangé (frange intacte), + étagement 0 à 1,1 cm par mèche.
  - `v16_mesure` (sections des bras), `v16_planche` (planches).
- **Mesures (cm) v15 → v16** : biceps largeur × épaisseur 11,0 × 12,0 → **13,8 × 14,9** ; avant-bras (haut) 9,1 × 9,9 → **11,6 × 12,4** ; épaules
  (acromions) 46,6 → 51,3 ; cou à 153,5 cm 13,3 → 15,1 de large, périmètre à l'anneau 44,1 → 48,0 ; cheveux point le plus bas 153,3 (0,7 cm au-dessus
  du menton, sur le col) → **155,7 (3,1 cm au-dessus du menton, au-dessus du col)**. Référence (vue A, lue au pixel, unité œil → menton = 10,2 cm,
  ± 10 %) : haut du bras ≈ 13 cm, avant-bras ≈ 11 cm, cou ≈ 13 cm sous la mâchoire (modèle à 155 cm : 11,9).
- **Ressemble** : bras athlétiques (deltoïde rond, biceps / triceps lisibles, avant-bras épais), épaisseur proche de la référence, raccord épaule
  propre de face et de dos ; cou plus large et plus musclé, trapèzes qui montent ; nuque courte au-dessus du col, plus aucune mèche sur le gilet.
- **Ne ressemble pas (sans complaisance)** : pas de tendons ni de veines (le maillage reste bas-poly ; à faire en carte normale) ; texture v5 des
  bras étirée : grosses taches cyan floues sur l'avant-bras droit et fissures aussi sur le bras gauche (sous l'épaulière) alors que le dessin ne
  les met que sur le bras droit (côté image gauche de face) ; bord du gilet qui forme une petite coiffe au-dessus du deltoïde ; haut du cou encore
  un peu fin juste sous l'oreille ; chevelure toujours plus large que la référence sur les côtés (30,6 cm), oreilles encore à moitié couvertes.
- **Rig** : groupes de sommets conservés ; les sommets nés de la subdivision ont des poids **interpolés** (21 sommets ramenés à 4 influences,
  normalisés, aucun sans poids) : à vérifier en pose (coude, épaule) ; l'os `Head`/`Neck` du rig v5 est toujours placé pour l'ancienne tête
  (161,4 cm) : à recaler sur la tête v15/v16 avant le skinning de `T16`.
- **Pièges nouveaux** : un champ qui touche `z` à l'anneau sort les sommets du plan de coupe (soudure perdue) : mettre le déplacement vertical à 0
  à `ZC` ; `device_commit_files` peut envoyer l'ancienne version d'un fichier tout juste copié dans `/mnt/user-data/outputs` (attendre ~5 s) ;
  repousser les pointes de cheveux hors d'un bord libre (col) sans limite de distance les envoie sous le col.
- **Suite proposée** : avis de Juan David ; texture des bras (fissures seulement sur le bras droit, taches cyan nettes), tendons en carte normale ;
  recaler `Neck`/`Head` du rig, transférer les poids de `T16` et `Cheveux16`, essai de poses.

## Corps + équipement v17 — séance PC du 2026-11-26 (fin d'après-midi) : livré pour avis, PAS validé
Motif : Juan David : « prends une anatomie normale d'un être humain et ajoute par-dessus ce que je vais te donner à modeler. Tu as fait
simplement un COLLAGE par-dessus. Je veux que tout soit bien modelé ET texturé » ; « la couleur des cheveux à revoir simplement ».
Nouvelle référence : `design/art/concepts/fantassin_refs_2026-11-26/planche_equipement.png` (toutes les pièces à plat).
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v17-corps-entier.jpg` (splash + face / 3-4 / profil / dos, planche
d'équipement dessous), `…-equipement.jpg` (une ligne par groupe : pièce de référence puis trois vues), `…-anatomie.jpg` (nu, rendu + argile),
`…-cheveux.jpg`, `…-pose-test.jpg` (pose extrême, skinning).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v17\17_modele.blend` (copie de `16_modele.blend`, intact). Collection `V17` : `HBM17`
  (anatomie, multirésolution 3), `CORPS17` / `NU17_TETE` (contrôles), pièces `E17_*` (≈ 150 objets, matières procédurales `M17_*`) ;
  collection `V17_FINAL` : `Fantassin` (peau visible + tête T16 soudée), `Equipement`, `Vetements`, `Cape`, `Epauliere`, `PEAU17`, `POIDS17`
  (source des poids), `Fantassin_Rig17` ; `Cheveux17`. Atlas `tex17\chr_fantassin_v17_{peau,cuir,drap}_{albedo,normal,orm,emission}.png`
  (+ ao, rough, metal intermédiaires), cheveux `tex17\chr_fantassin_v17_cheveux.png`. GLB test : `glb\chr_fantassin_v17_test.glb` (hors `assets/`).
- **Scripts** : `tools/blender/fantassin_refonte/v17/` = `.scratch\fantassin-v17\s17\`. `import v17_chaine as V` (docstring = ordre) :
  `v17_anatomie` (HBM -> héroïque par champ de déplacement : épaules +2,6 cm, deltoïdes, biceps, avant-bras, pectoraux, trapèzes, cuisses,
  mollets ; × 1,028 ; tête HBM coupée, bord du cou posé sur l'anneau T16 par abscisse curviligne ; `souder` = fermeture éclair 62 -> 138
  sommets, 0 bord ; `peau_cachee` retire la peau couverte), `v17_geo` (coque, nappes autour d'un axe, rubans, boucles, rivets, `sortir`),
  `v17_pieces` (une fonction par pièce), `v17_matieres` (cuir à écailles, toile, drap de cape, doublure, pierre, laiton, bandage, semelle,
  peau avec fissures du bras droit), `v17_cuisson` (regroupement, UV, cuisson Cycles étape par étape, ORM), `v17_rig` (rig v5 recalé,
  chaleur des os, transferts), `v17_export`, `v17_planche`, `v17_godot_test.gd`.
- **Mesures** : corps habillé hors tête **23 535 tris** (peau 6 650 + équipement 11 389 + vêtements 2 748 + cape 2 176 + épaulière 572) ;
  tête T16 4 286 (+ yeux / oreilles 900) ; cheveux 5 886. Poids : 4 influences max, 0 sommet sans poids, sommes = 1 ; cape : os `cape_*`
  + colonne / hanche gauche ; épaulière 100 % `epauliere`. Pénétrations peau : 0 (équipement, vêtements, épaulière), 3 points de cape à
  l'aisselle gauche. UV : 0 % de recouvrement. GLB : `GLTFDocument` Godot 4.7.2 headless err = 0, 70 os, 5 os cape + épaulière, nœuds
  `Fantassin_Rig` > Skeleton3D > `Fantassin`, `Equipement`, `Vetements`, `Cape`, `Epauliere`, `Cheveux` sous `mixamorig_Head`.
- **Ressemble** : anatomie (pectoraux, abdominaux, deltoïdes, avant-bras, mollets, mains, pieds du HBM) ; tout l'équipement est en VRAIES
  pièces posées sur la peau (aucune peau texturée en trompe-l'œil) : gilet, plaques rivetées, bandoulières croisées + boucle, ceinture
  large + boucle, sangle verticale + embout, bracelet clouté + sangles, bandages, brassard, genouillères, bottes hautes à revers + boucles ;
  fissures turquoise sur tout le bras droit seulement ; cheveux brun foncé sans roux ni bleu (sRGB moyen 0,11 / 0,08 / 0,06).
- **Ne ressemble pas (sans complaisance)** : **cape** = nappe raide qui pend derrière le bras, sans le drapé sur l'épaule, bords trop peu
  déchiquetés, trous carrés ; **épaulière** trop petite, dalles trop régulières et trop claires, la grande fissure n'est pas reprise ;
  **jupe** : lanières de drap courtes, pas la cascade de pointes turquoise ; **bottes** : semelle crantée peu visible, pas de bout carré
  massif ; **plastron** : plaques peu lisibles (faible relief), pas la pointe en V ; **pantalon** : pas de plis amples ni de poche visible
  (cachée sous la jupe) ; écailles du cuir trop régulières ; ombres de plis de la cape cuites dans l'albédo un peu marquées.
- **Pièges nouveaux** : un objet masqué (`hide_viewport`) n'entre pas en édition : `smart_project` multi-objets laisse ses UV en plein
  carré (recouvrement 100 %) ; le minuteur `K.bg` n'a pas de sélection valide pour `bpy.ops.object.bake` (cuire en appels MCP directs,
  une à trois étapes par appel) ; la cuisson AO prend la distance du monde (10 m) : la fixer à 6 cm ; le test « dans le corps » par
  parité doit éviter les rayons vers le haut (peau ouverte au cou) ; recréer le rig déparente cheveux / yeux / oreilles.
- **Étape 2** : épée et lames dorsales (non commencées), puis cape (drapé sur l'épaule, bords en pointes, os de cape pilotés), épaulière
  plus grosse et fissurée, jupe en cascade, bottes à grosse semelle ; avis de Juan David avant tout.

## Corps athlétique + gilet + épaulière DÉTAILLÉS v18 — séance PC du 2026-11-26 (soir) : livré pour avis, PAS validé
Motif : Juan David sur la v17 : « beaucoup trop musclé, l'allure est ATHLÉTIQUE, rapide, pas un bodybuilder » ; « aucun effort : des aplats,
des formes rondes ; je t'ai donné les images pour que tu fasses des DÉTAILS ». Méthode imposée : UNE pièce à la fois, haut-poly détaillé ->
bas-poly cuit. Cette passe = corps + gilet + épaulière SEULEMENT (cape, jupe, bottes, pantalon, bracelets, épée, lames : non retouchés).
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v18-{corps-entier,gilet,epauliere,anatomie}.jpg`.
- **Fichiers PC** (non commités) : `.scratch\fantassin-v18\18_modele.blend` (copie de `17_modele.blend`, intact). Collections `V18`
  (`HBM18` anatomie multires 3, `CORPS18` soudé, `FORME18` mannequin), `V18_HP` (haut-polys `G18_*_HP`, `E18_*_HP`), `V18_BP`
  (bas-polys par pièce), `V18_FINAL` (`Gilet18`, `Epauliere18`, `Equipement18` / `Vetements18` / `Cape18` = objets v17 déformés sur le
  nouveau corps, `Fantassin18`, `Fantassin_Rig18`, `PONT18`). Atlas `tex18\chr_fantassin_v18_{gilet,epauliere}_{albedo,normal,ao,courbure,
  rough,metal,orm,emission}.png` (2048). Tables CC0 : `cc0\`. GLB d'essai : `glb\chr_fantassin_v18_test.glb` (hors `assets/`).
- **Scripts** : `tools/blender/fantassin_refonte/v18/` = `.scratch\fantassin-v18\s18\` (sys.path : s18 puis s17 ; `v18pc` redirige les
  chemins de `v17pc`). Ordre : `v18_anatomie` (`charger(neuf=True)`, `athletique()`, puis `v17_anatomie.cou(o)` et `souder('HBM18','CORPS18')`)
  -> `v18_forme.forme(); combler()` -> `v18_gilet.construire(1..5)` (un appel MCP par étape) -> `v18_epauliere.construire(sous)` ->
  `v18_cuisson.preparer / cuire (une carte par appel) / orm / final` -> `v18_habiller.tout()` -> `v18_glb.rig(); corps(); poids();
  exporter(); godot()` -> `v18_planche.corps(); anatomie(); pieces(...)` puis, dans le cloud, `v18_planches_pil.py <rendus> <sortie>`.
  - `v18_anatomie` : champ athlétique depuis la base HBM (pas depuis v17). **Erreur v17 trouvée** : l'axe articulaire J passait à 1,5 cm d'un
    bord du bras et 8 cm de l'autre ; le « gonflement radial » v17 DÉPLAÇAIT le bras au lieu de le grossir uniformément. v18 : ligne médiane
    réelle (centroïdes des sections) ; mesures par coupe plane du maillage évalué (`mesures()`).
  - `v18_forme` : mannequin de couture (torse lissé, repoussé à ≥ 3,5 mm de la peau multires, enveloppe tendue sous les pectoraux : plus de
    « poitrine ») ; `Proj` (placage par projection planaire) et `Bande` (placage le long d'un tracé, sans distorsion).
  - `v18_detail` : patron plat -> prisme d'épaisseur réelle (Delaunay contrainte, vrais trous) -> placage 3D -> biseau -> remaillage voxel ->
    relief géométrique (craquelures de Voronoï 3D déformées + craquelures fines locales + attribut « fis » pour les lignes claires, éclats
    d'arête, sillons de piqûre) -> réduction ; rivets (dôme + collerette) et points de couture modélisés un par un ; boucle de laiton.
  - `v18_gilet` : gilet de base (emmanchures en ellipse, plis de flexion, piqûres de bord / côté / découpe), col montant en V, plastron
    pointu bombé, 2 rangs de lames pointues devant + dos, plaque dorsale, sangle horizontale + 2 pattes, 2 bandoulières croisées
    (perforations en paires = vrais trous, 2 rangs de piqûres), boucle 6,8 cm avec ardillon + passant, 43 rivets, 3 722 points.
  - `v18_epauliere` : 5 dalles (patrons × 1,32), coins cassés, biseau franc 6 mm, faîtage sur les 2 grandes dalles, dôme AJUSTÉ au corps
    (carte de rayons lissée, ≥ 5 mm au-dessus du gilet / des bandoulières), craquelures + cratères + éclats, grande fissure = sillon de
    12 mm + attribut « lum » (émission turquoise), sangle sous la dalle avant + plaque de laiton à 2 rivets.
- **Mesures (cm)** : biceps (prof. × larg., périmètre) v17 15,2 × 12,3 (43,6) -> **v18 10,8 × 10,6 (34,2)** ; avant-bras haut 9,9 × 11,7 ->
  8,4 × 10,1 ; bas d'avant-bras 6,3 -> 5,7 ; taille 30,5 × 21,7 -> 28,4 × 20,6 ; cuisse 17,8 × 20,6 -> 16,7 × 18,0 ; mollet 9,5 × 12,9 ->
  9,1 × 11,2 ; épaules : +1,0 cm (v17 +2,6). Splash (unité œil-menton 10,2 cm, ± 15 %) : biceps ≈ 10, haut d'avant-bras ≈ 10.
  Triangles : gilet haut-poly 308 600 -> **bas-poly 4 680** ; épaulière haut-poly ≈ 170 000 -> **bas-poly 1 766**. Recouvrement UV 0.
  GLB : Godot 4.7.2 headless (`GLTFDocument`, exe Windows lancé depuis Blender) **err = 0**, 70 os, nœuds `Fantassin_Rig` > Skeleton3D >
  `Fantassin` (11 240 tris avec la tête), `Gilet` (NOUVEAU nœud, 4 680), `Epauliere` (1 766), `Equipement` (7 403), `Vetements`, `Cape`,
  cheveux / yeux / oreilles sous `mixamorig_Head` ; poids : 4 influences max, 0 sommet sans poids. Corps habillé hors tête ≈ 25 700 tris
  (budget 25 k dépassé de ≈ 0,7 k : le reste v17 n'est pas encore réduit).
- **Ressemble** : silhouette fine et nerveuse (bras longs, biceps modeste, taille fine) ; gilet : composition de la planche (col montant,
  bandoulières croisées perforées, boucle carrée + ardillon au croisement, plastron pointu, sangle horizontale à pattes, lames pointues),
  relief réel visible de près (craquelures, biseaux usés, rivets, piqûres, trous) et conservé sur le bas-poly cuit ; épaulière : grosses dalles
  épaisses qui se chevauchent, arêtes cassées, réseau de fissures, fissure turquoise, taille proche du splash.
- **Ne ressemble pas (sans complaisance)** : épaulière moins anguleuse que la planche (dalles encore un peu « coussin », réseau de cellules
  trop régulier), lueur turquoise fine et pâle (pas le halo saturé dans les jointures), pierre plus sombre que le splash (choix demandé) ;
  gilet : cuir plus gris et moins contrasté que la planche, bandoulières un peu étroites, lames du bas moins grandes ; fissures du bras
  (droit, côté épée comme le splash) encore blanchâtres et diffuses (matière v17) ; peau du GLB sans atlas cuit (couleur de base seulement) ;
  le reste de l'équipement (v17) est seulement recalé sur le corps.
- **Pièges nouveaux** : les sangles bas-poly avaient des faces retournées -> cuisson NOIRE (recalcul des normales avant le dépliage) ; un
  appel de cuisson 2048 sur 300 k tris dépasse 140 s si on enchaîne deux cartes (une carte par appel) ; l'export glTF refuse les tangentes
  sur des n-gones (trianguler AVANT de cuire la normale) ; le dôme de l'épaulière « vole » si on l'agrandit uniformément (carte de rayons) ;
  inclure le col dans l'appui fait monter la dalle du haut en aileron le long du cou ; `pointiness` / AO local ne suffisent pas pour des
  lignes de craquelure claires : passer par un attribut de couleur calculé avec le relief.
- **Suite proposée** : avis de Juan David sur ces deux pièces ; puis une pièce à la fois avec la même méthode (cape, jupe, bottes, pantalon,
  bracelets, épée, lames) ; atlas peau v18 (fissures turquoise nettes du bras droit, tendons de l'avant-bras).

## Gilet + épaulière DÉCALQUÉS v19 — séance PC du 2026-11-26 (soir) : livré pour avis, PAS validé
Motif : Juan David sur la v18 : « des GROSSES COUCHES : des PLAQUES AU-DESSUS DE PLAQUES ÉPAISSES ; tu as fait de toutes petites couches fines ;
tu as CENTRÉ la boucle alors qu'elle est SUR LE CÔTÉ ; épaulière ARRONDIE alors qu'elle est TRÈS DYNAMIQUE, avec des LIGNES MARQUÉES » ;
puis « niveau de détail au MAXIMUM ». Méthode imposée : DÉCALQUER la planche (polygones relevés), pas l'interpréter. Cette passe = gilet +
épaulière SEULEMENT (corps, tête, cheveux v18 intouchés).
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v19-{gilet,epauliere,corps-entier}.jpg` (référence | rendu au même
cadrage | superposition des contours + scores ; gros plans référence / haut-poly / bas-poly cuit ; splash + 4 vues).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v19\19_modele.blend` (copie de `18_modele.blend`, intact). Collections `V19_HP`
  (`G19_*` gilet, `E19_*` épaulière), `V19_BP`, `V19_FINAL` (`Gilet19` 5 705 tris, `Epauliere19` 1 906 tris, matières `M19F_GILET` /
  `M19F_EPAULIERE`). Atlas `tex19\chr_fantassin_v19_{gilet,epauliere}_{albedo,normal,ao,courbure,rough,metal,orm,emission}.png` (2048).
  GLB d'essai `glb\chr_fantassin_v19_test.glb` (hors `assets/`). Rendus `r19\`. Matières de travail `M19_{CUIR,PIERRE,LAITON,FIL,FISSURE}`.
- **Scripts** : `tools/blender/fantassin_refonte/v19/` = `.scratch\fantassin-v19\s19\` (sys.path : s19, s18, s17 ; `v19pc` redirige les
  chemins). Ordre : `v19_matieres.creer()` -> `v19_gilet.construire(1..5)` (1 : base + col v18 recopiés puis COUPÉS au contour relevé ;
  2 / 3 : plaques face / dos ; 4 : bandoulières + boucle + passant ; 5 : rivets + points) -> `v19_epauliere.construire('dalles' | 'joints' |
  'laiton')` -> `v19_cuisson.bas() ; preparer() ; cuire(pièce, carte)` (UNE carte par appel MCP, pas de minuteur) `; orm()` -> GLB : noms
  permutés vers `Gilet18` / `Epauliere18` puis `v18_glb.poids() / exporter(<chemin v19>)`, Godot via `v19_godot_test.gd`.
  Contrôle : `v19_controle` (silhouette, couleur, identifiants, halo) puis, dans le cloud, `v19_comparer.py` (IoU) et `v19_planches_pil.py`.
  - **Relevé** (`v19_trace.json`) : recadrages de la planche (gilet 365,395-570,805 ; épaulière 30,395-370,715), 16 plaques du gilet
    (couche, épaisseur, coutures gravées), tracés des 2 bandoulières, boucle (centre à 35 % de la largeur depuis la gauche de l'image =
    côté DROIT du personnage), 15 rivets, contour de silhouette ; 8 dalles de l'épaulière (couche, inclinaison, épaisseur), plaque de laiton
    + 2 rivets, 3 fissures lumineuses. Repères : gilet isotrope 1,8 mm/px (épaules 1,47 m, pointe 0,81 m) ; épaulière 1,25 mm/px dans le
    plan image de la vue de la planche (face, élévation 35°).
  - **Gilet** : chaque plaque = prisme 7 à 13 mm plaqué de face (dos en miroir), posé sur un CHAMP de hauteur (max local + lissage des
    pièces déjà posées) : les couches s'empilent et se relèvent en écaille (jusqu'à 2,7 cm d'empilement), biseau 2,4 mm, voxel 0,9 mm,
    craquelures en écailles + fines + éclats + coutures gravées (losange du plastron, axe des lames) ; bandoulières 27 px (≈ 4,9 cm) × 9,5 mm,
    œillets percés, B passe DESSUS ; boucle 7,2 cm placée par recherche du point du tracé le plus proche du centre relevé.
  - **Épaulière** : dalles PLANES (vraies facettes) dont la face supérieure, vue de la planche, a exactement le contour relevé ; plan
    tangent à un PORTEUR ellipsoïde de l'épaule (centre 0,20 / 0 / 1,37 m, demi-axes 22 / 12,5 / 11,5 cm) mélangé à l'inclinaison relevée,
    marche de 1,6 cm par couche, avancée si elle entre dans le corps ; joints ouverts 1 cm ; ruban turquoise émissif AU FOND des joints
    relevés (tracé brisé) ; chanfrein 4,5 mm, cratères, craquelures, éclats ; 120 à 160 k tris par grande dalle.
- **Mesures** : IoU silhouette gilet **0,863** (isotrope ; 0,857 boîte), épaulière **0,910** (0,907) ; IoU par dalle (visible) : A 0,55,
  B 0,55, C 0,85, E 0,91, F 0,85, G 0,79, H 0,84 (D non mesurée : couleur d'identifiant confondue) ; par plaque du gilet : moyenne 0,48
  (plastron 0,67, lame2_c 0,75, lame2_g 0,84, lame3_d 0,92 ; lame1_c, lame2_d, plaque_cote_d, patte_d < 0,21). Boucle : réf. 34,7 / 28,0 %,
  rendu 37,9 / 28,3 % (x / y de la pièce). Haut-poly 2 032 402 tris (gilet) / 819 272 (épaulière) ; bas-poly 5 705 (budget 6 000) / 1 906
  (3 000) ; recouvrement UV 0 ; corps habillé hors tête **24 969** tris (Equipement18 réduit 7 403 -> 5 480 pour tenir le budget) ;
  GLB : Godot 4.7.2 headless `GLTFDocument` **err = 0**, 70 os, nœuds `Gilet` / `Epauliere` ; poids 4 influences, 0 sommet sans poids.
- **Ressemble** : composition du gilet (col montant + chevrons, X des bandoulières, boucle sur le CÔTÉ, plastron en pointe, sangle
  horizontale à pattes, 3 rangs de lames empilées en pointe) avec de vraies couches épaisses ; épaulière en dalles plates anguleuses
  décalées, pointe en haut, lueur dans les joints, laiton riveté côté cou, grande et débordant le bras sur le corps entier.
- **Ne ressemble pas (sans complaisance)** : gilet plus large que la planche aux aisselles (le corps athlétique est plus large que le
  gilet dessiné à plat) et lames du bas qui s'évasent sur les flancs ; col v18 réutilisé (pas le col arrondi en cœur de la planche) ;
  bords des plaques moins clairs / moins « liserés » que la planche ; plaques de côté peu lisibles (IoU faible) ; épaulière : pierre plus
  plate et plus uniforme, cratères trop ronds et réguliers, lueur moins large et moins saturée (pas les veines qui débordent sur la pierre),
  dalle A (pointe) moins large que la planche dans sa partie basse ; vue de profil l'épaulière reste haute sur l'épaule ; atlas 2048 (une
  carte 4096 du gilet dépasse les 140 s d'un appel MCP : il faudrait cuire par moitiés) ; lames du bas du gilet longues (planche) : elles
  passent sous la ceinture / la jupe v17 (à régler avec la passe jupe).
- **Pièges nouveaux** : `K.copie` partage les données : faire `o.data = o.data.copy()` avant de couper ; `v18_cuisson.final()` crée
  `M18F_*` (nom codé) : renommer en `M19F_*` ; `v18_gilet.Sangle` crée ses objets dans `V18_HP` : fixer `G18.HP` ; le rendu
  d'identifiants (Workbench) sort désaturé : classer par TEINTE ; une dalle hors du corps n'a pas d'appui : porteur ellipsoïde ;
  `bpy.ops.object.bake` hors minuteur, une à trois cartes par appel (albédo gilet 132 s).
- **Crédits** : aucun nouvel asset externe (tout procédural ; tables CC0 de la v18 non utilisées dans cette passe).
- **Suite proposée** : avis de Juan David ; si validé, col arrondi de la planche, liserés clairs des plaques, veines lumineuses qui
  débordent sur la pierre, puis la jupe (lames du bas du gilet dessous) et les autres pièces une par une avec la même méthode de décalque.

## Gilet / épaulière corrigés + TOUTES les pièces v20 — séance PC du 2026-11-26 (nuit) : livré pour avis, PAS validé
Motif : Juan David a VALIDÉ la direction du gilet et de l'épaulière v19 ; il exige le niveau de détail MAXIMUM sur toutes les pièces
(« arrête de faire le minimum »), plaques épaisses empilées, fidélité à la planche. Tête / visage (v13/v16) et corps athlétique (v18) : intouchés.
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v20-*.jpg` (corps entier caméra de jeu, haut-poly face / profil / dos,
une planche de comparaison par pièce : référence | rendu | superposition + IoU).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v20\20_modele.blend` (copie de `19_modele.blend`, intact ; 684 Mo). Collections
  `V19_HP` (gilet / épaulière, objets `G19_*` corrigés + `G20_COL_*`, `E20_*`), `V20_HP` (nouvelles pièces : `P20_*` pantalon,
  `B20_*` bottes, `J20_*` jupe / ceinture, `C20_*` cape, `A20_*` brassard / bandage, `W20_*` épée, `L20_*` lames), `V20_BP`, `V20_FINAL`
  (`Gilet20`, `Epauliere20`, `Equipement20`, `Vetements20`, `Cape20`, `Epee20`, `Lames20`, `Fantassin20`, `POIDS20`). Atlas
  `tex20\chr_fantassin_v20_{gilet,epauliere,cuir,tissu,armes}_{albedo,normal,ao,rough,metal,orm,emission}.png` (2048) + essai
  `chr_fantassin_v20_gilet_normal_4096.png`. GLB d'essai `glb\chr_fantassin_v20_test.glb` (77 Mo, hors `assets/`). Rendus `r20\`.
- **Scripts** : `tools/blender/fantassin_refonte/v20/` = `.scratch\fantassin-v20\s20\` (sys.path : s20 devant s19, s18, s17).
  Cloud d'abord : `python3 v20_trace.py ; python3 v20_trace_armes.py` (DÉCALQUE automatique de la planche : silhouettes, trous, masques
  lueur / bordeaux / laiton / pierre -> `v20_trace.json` + `v20_masque_*.png`). Puis Blender : `v20_correctifs` (`matieres, liseres,
  fissures, serrer, col_coeur, epauliere(nom) x8, dos, joints, lueurs`) -> `v20_pieces` (`matieres ; pantalon(1..3) ; bottes(1..4, ±1) ;
  jupe(1..4) ; cape(1..4) ; brassard(1,2) ; bandage(1,2) ; epee(1..3) ; lames(1..3) ; alleger()`, chaînes longues via `K.bg`) ->
  `v20_cuisson` (`bas_gilet_epauliere ; preparer(atlas) ; cuire(atlas, carte)` UNE carte par appel ; `assombrir ; orm ; final ;
  scinder('tissu'|'armes')`) -> `v20_glb` (`poids_source ; corps ; poids ; exporter ; godot ; budget`) -> `v20_planches` (`tout ;
  corps_jeu ; corps_hp`) -> cloud : `v20_comparer.py <r20> <tmp>` puis `v20_planches_pil.py <r20> <tmp> <sortie>`.
- **Correctifs gilet** : largeur aux aisselles et aux flancs ramenée sur la silhouette relevée (champ en x entre 0,84 et 1,34 m, max
  37 mm de rentrée sur les lames de côté, 54 mm sur les bandoulières), en gardant l'épaisseur de couche d'origine au-dessus de la peau ;
  col roulé ARRONDI EN CŒUR (pointe en V devant à 1,466 m, lobes à 1,524, dos 1,530 ; bourrelet, plis, piqûre de 152 points) ;
  liserés clairs (`bord`, 3,5 mm) ; craquelures modulées (zones lisses par bruit basse fréquence, 0 à 84 % selon la plaque) + 2 à 4
  grandes fissures ramifiées profondes par plaque. **Épaulière** : cratères irréguliers (ellipses à bord déchiqueté, 3 tailles, grappes),
  pierre variée (`var`, 2 échelles + décalage par dalle), joints 2,6 cm plus lumineux, halo sur la pierre le long des joints, VEINES en
  éclair qui débordent des joints (rubans émissifs `E20_VEINES_*` + sillon).
- **Nouvelles pièces (haut-poly -> bas-poly cuit)** : pantalon ample (2 × 160 k : plis de tombé, plis de compression blousés au-dessus
  des bottes, coutures et piqûres ; poche plaquée sur la cuisse DROITE = sac + rabat + patte décalqués, rivets, sangle de cuisse +
  boucle) ; bottes (2 × 170 k : bout carré massif, semelle crénelée 2,6 + 1,3 cm avec trépointe piquée, revers, 2 sangles croisées
  rivetées, boucle sur le revers droit comme la planche) ; jupe / ceinture (sous-couche à pointes déchirées = silhouette de la planche,
  lueur décalquée ; 9 tassettes rivetées sur 3 rangs, ceinture perforée, grande boucle DÉCENTRÉE, sangle verticale perforée + 2e boucle
  + embout pointu) ; cape (260 k : silhouette déchirée décalquée vue de dos, 4 trous, doublure bordeaux décalquée, fissure lumineuse
  décalquée, plis, enroulement côté épaulière, écharpe roulée autour du cou) ; brassard clouté (4 lames empilées, 12 rivets, sangle +
  boucle) sur l'avant-bras droit ; bandage (7 bandes croisées) au poignet gauche ; ÉPÉE (lame bleu-noir bombée 220 k, plaques de pierre
  écaillées des deux faces, fissure décalquée, garde de laiton en croix rivetée, collier, bague, poignée enroulée, pommeau) ; 2 LAMES
  courbes (4 lames décalquées, manches enroulés, bagues, croix de laiton rivetée) dans le dos, croix redressée à ±35° de la verticale.
- **Mesures (IoU de silhouette, rendu haut-poly vs planche, même vue, échelle isotrope / boîte)** : gilet **0,889** / 0,878 (v19 0,863) ;
  cape **0,874** / 0,900 ; épée **0,864** / 0,861 ; botte droite 0,801 ; lames 0,796 ; botte gauche 0,746 ; épaulière **0,738** / 0,748
  (v19 0,910 : la planche v20 inclut les dalles du dos et les veines vues de la planche, et le cadrage a changé — chiffre à NE PAS lire
  comme un progrès) ; jupe 0,707 / 0,792 ; brassard 0,707 / 0,843 ; pantalon 0,688 / 0,845 (la planche montre les jambes à plat,
  écartées) ; bandage 0,585.
- **Budget** (bas-polys) : peau hors tête 7 190 + gilet 6 077 + épaulière 1 906 + équipement (jupe, bottes, brassard, bandage, poche)
  7 998 + pantalon 798 + cape 1 598 = **corps habillé hors tête 25 567 tris** (cible ~25 k : +2 %) ; épée 1 844, lames 1 302 (hors
  budget du corps) ; tête / cheveux inchangés. Haut-polys : ≈ 6,4 M tris au total (illimité, non exporté).
- **Cuisson** : atlas 2048 (contrat). Essai 4096 : la normale du gilet en 4096 cuit en **135 s** (une seule carte, sous la limite
  MCP) — fichier `…gilet_normal_4096.png` (15 Mo) gardé à côté, NON branché (le contrat dit 2048 ; à décider). Mesure de temps : avec
  l'occlusion de matière active, l'albédo du gilet prenait 451 s ; coupée (AO réintroduite par la carte AO et `assombrir`) puis scène
  réduite à l'atlas : 95 s. Cage élargie pour le tissu (4,5 cm / 10 cm) et le cuir (2,2 / 5,5 cm) : taches noires de rayons perdus sur
  les plis du pantalon et de la cape avec la cage v19 (corrigé et revérifié sur le rendu de dos).
- **Contrôles** : GLB Godot 4.7.2 headless (`GLTFDocument`, exe Windows lancé depuis Blender) **err = 0**, 28 images, 11 matières,
  70 os (cape + épaulière = 5), nœuds `Fantassin_Rig` > `Skeleton3D` > `Fantassin`, `Gilet`, `Epauliere`, `Equipement`, `Vetements`,
  `Cape` (skin), `Epee` sous `mixamorig_RightHand`, `Lames` sous `mixamorig_Spine2`, `Cheveux` / yeux / oreilles sous `mixamorig_Head`
  (les fuites RID à la sortie du script sont celles du mode headless, pas du GLB). Poids : 4 influences max, 0 sommet sans poids,
  sommes = 1 (6 objets). Rig : origine 0, échelle 1, rotation X 90° (export Y-up). Recouvrement UV : 0 à 0,2 %. Trous / normales
  (bas-polys) : épée et lames fermées (0 bord), équipement 0 bord / 1 arête non-manifold, gilet 135 bords (pièces ouvertes v19) /
  5 non-manifold, épaulière 268 bords (dalles ouvertes dessous, cachées), peau 1 094 bords (peau couverte retirée) et 20 faces à
  normale incohérente (soudure du cou v16, non touchée) ; aucune normale inversée sur les pièces. Pénétrations (sommets > 2 mm sous la
  peau) : gilet 19 / 3 138, équipement 13 / 4 069, pantalon 21 / 432, cape 41 / 805 (aisselle gauche, comme v17).
- **Ressemble** : silhouette générale de la planche (épaulière massive, X des bandoulières, ceinture + grande boucle décentrée, sangle
  qui pend, pantalon bouffant blousé, bottes massives à bout carré et semelle crénelée, cape déchirée turquoise / bordeaux, épée
  large à fissure, lames en croix qui dépassent des épaules) ; gilet plus fidèle qu'en v19 (IoU 0,889, aisselles ajustées, col en cœur).
- **Ne ressemble pas (sans complaisance)** : **épaulière** de face plus éclatée que la planche (dalles qui débordent en haut et à
  gauche, IoU 0,738 dans la vue de planche ; les veines sont visibles mais plus fines et plus pâles que le halo saturé dessiné) ;
  **cape** : l'écharpe roulée est un boudin régulier, pas le drapé torsadé de la planche, et la cape tombe plate derrière (pas le pan
  drapé sur l'épaule) ; **jupe** : la sous-couche à pointes reste une nappe avec un grand trou (le masque de la planche suit les pointes
  devant la sangle) et les pointes sont moins nombreuses / moins fines que la planche ; bord turquoise trop uniforme ; **lames de la
  jupe et tassettes** moins découpées que le dessin ; **bandage** (IoU 0,585) : bandes trop régulières ; **pantalon** : plis encore
  « tuyau » sur le bas (pas les cassures nettes), entrejambe ouvert entre les deux jambes sous la jupe ; **épée** : la garde est une
  croix plate (la planche a des blocs en relief) et le pommeau est simplifié ; plaques de pierre moins nettes en bord ; **lames
  dorsales** : manches plus longs que la planche (IoU des manches faible) ; **bottes** : texture cuir trop « écailles » (la planche est
  plus lisse et plus brillante). Ces points sont à reprendre si Juan David valide la direction.
- **Vu sur les rendus du GLB d'essai (bas-polys)** : la tête du nœud `Fantassin` sort SANS sa texture peinte (couleur de base seule,
  visage lisse et pâle) — défaut d'assemblage du GLB d'essai hérité de v18 (atlas peau / tête non branché), la tête v13/v16 validée
  n'est pas modifiée ; anneau noir au cou (bas-poly du col en cœur à vérifier) ; dalles du dos de l'épaulière sombres vues de dos.
- **Pièges nouveaux** : `bpy.ops.object.bake` dure 4 à 7 min par carte quand les matières de travail ont un nœud d'occlusion
  (16 échantillons) : le couper pendant la cuisson ; un appel MCP qui dépasse 140 s laisse Blender travailler (journal JSON
  `cuisson_log.json` à relire par `device_bash`) mais le serveur MCP peut tomber (« Request timed out ») puis revenir seul ;
  `Tube.rayons` : lancer depuis l'axe vers l'extérieur (sinon les hanches touchent les mains) et limiter au plan médian ; `scinder`
  après `final` : nommer l'objet cuit autrement que les nœuds (sinon `K.remove` supprime la source) ; trianguler épée / lames avant
  l'export (tangentes).
- **Suite proposée** : avis de Juan David pièce par pièce (planches `fantassin-v20-cmp-*.jpg`) ; puis épaulière (dalles du haut
  rentrées, halo plus large), écharpe drapée de la cape, pointes de la jupe, garde de l'épée en blocs ; décision 2048 / 4096 ;
  seulement ensuite : poses de test, animations, intégration.

## Cou réparé v21 — séance PC du 2026-11-27 (MCP Blender 4.5.17) : livré pour avis, PAS validé
Motif : Juan David sur le GLB v20 : « le COU est cassé : tête séparée du corps, cou énorme et inhumain, anneau noir autour » ; il veut une vraie
réparation (proportions humaines, raccord continu, trapèzes naturels sous le col), visage et cheveux gelés.
Planches : `production/qa/evidence/fantassin-3d-2026-11-26/fantassin-v21-cou-gros-plans.jpg` (buste de référence, puis v20 / v21 rendus DEPUIS
LES GLB : face, 3/4, profil, dos), `…-cou-camera-jeu.jpg` (caméra de jeu 80° / 3,9 m / -10°, tête agrandie + corps entier recadré),
`…-cou-argile.jpg` (peau seule, grille 1 cm).
- **Diagnostic (trois causes, mesurées)** :
  1. *Tête « séparée » / blanche* : `CORPS18` (HBM18 + T16 joints) n'avait plus qu'UN emplacement de matière, `M18_PEAU` (procédurale) ;
     les 4 234 faces de la tête avaient perdu `M15_TETE`. Toute la chaîne v18 -> v20 en hérite, et l'export glTF ne garde d'une matière
     procédurale que sa couleur de base : dans le GLB v20, `Fantassin` = 1 surface `M18_PEAU`, `albedo_tex = aucune` (test Godot) -> tête
     ET peau du corps blanches. Ce n'était ni l'échelle ni la position de la tête : identiques dans le .blend et le GLB (pas touchées en v21).
  2. *Cou énorme* : base du cou de T16 évasée en v15 / v16 : 16,9 cm de large à l'anneau (z = 152), 17,1 à 150, plus large que la mâchoire ;
     « étagère » visible à la nuque (marche du pont 62 -> 138 sommets).
  3. *Anneau noir* : l'écharpe roulée de la cape. Son haut-poly `C20_CAPUCHE_HP` a ses 68 352 faces retournées (ordre des sommets de
     `v20_pieces.capuche`) -> normale cuite inversée (canal B moyen 0,11 au lieu de ~1) ; cage tissu 4,5 cm trop épaisse pour un boudin de
     5 cm en plus. Le « 20 normales incohérentes » du rapport v20 : 0 arête à enroulement incohérent mesurée sur `Fantassin20` ; il s'agissait
     d'arêtes à pli fort (15 dans la tête autour des oreilles, intouchées).
- **Correction** (`.scratch\fantassin-v21\21_modele.blend`, copie de `20_modele.blend` qui reste intact ; collection `V21_FINAL`) :
  - `Fantassin21` = copie de `Fantassin20` (poids de peau et armature gardés). Cou ramené sur une ellipse cible (demi-largeur 6,0-6,4 cm,
    avant 6,0, nuque 4,5-5,4) de 148,5 cm jusqu'à la mâchoire, raccord progressif vers les trapèzes / clavicules d'origine sous 148,5 (cachés
    par le col montant du gilet), puis lissage de Taubin (sans retrait). Masque figé : 1 975 sommets de T16 au-dessus de la ligne
    mâchoire -> oreille -> occiput, **déplacement max 0,000 mm** (visage, crâne, oreilles, yeux, cheveux intouchés ; tête ni agrandie ni déplacée).
    Déplacement max du cou 3,19 cm. Topologie inchangée (11 840 tris) : soudure d'origine gardée.
  - Matières : emplacement 1 `M15_TETE` (textures peintes v15, non modifiées) sur le visage et le crâne ; emplacement 0 `M21_PEAU` = atlas
    2048 CUIT depuis `M18_PEAU` (albédo, émission des fissures, rugosité, normale ; UV neuves : les UV HBM sortaient de 0-1 jusqu'à 7,9 x 3,9 ;
    recouvrement 0,3 %) sur le corps, le pont ET le cou de la tête (sa texture v14/v15 était striée avec une bande sombre à la nuque). La
    couture de matière est sous la mâchoire et sous la lisière des cheveux ; sur 3,5 cm les texels du corps fondent vers la couleur de la
    tête à la couture (lissée, puis exacte sur 8 mm ; émission prolongée sur 1 cm).
  - Écharpe : normales du haut-poly recalculées, recuisson de la SEULE écharpe (cage 6 mm / 1,5 cm) recopiée dans des copies v21 de l'atlas
    tissu (`tex21\chr_fantassin_v21_tissu_*`, matière `M21F_TISSU` sur `Cape20` et `Vetements20` ; texels hors écharpe identiques à v20).
  - Aucune autre pièce d'équipement modifiée (gilet, épaulière, équipement, armes : objets v20 tels quels).
- **Mesures (cm)** v20 -> v21 : largeur du cou à 154,5 (sous l'oreille) 12,7 -> **11,8** (cible 11,9-13 : en bas de fourchette) ; à 152
  (anneau) 16,9 -> **12,5** ; à 150 (dans le col) 17,1 -> 13,3 ; à 148 18,2 -> 15,1 (trapèzes) ; périmètre à 152 47,9 -> **37,8** ;
  menton 152,48 (inchangé) ; cou visible menton -> clavicules (145, ligne v15) **7,5** (inchangé) ; menton -> col du gilet devant 5,0.
  Soudure : 138 sommets côté tête, 62 côté corps, 200 faces de pont, **0 arête de bord**, 0 arête à enroulement incohérent, ombrage lisse
  partout (0 face plate) ; arêtes à pli > 60° dans 147-154 cm : 14 -> 10 (toutes sous le menton, angle mâchoire / gorge).
  Budget : peau hors tête 7 192, corps habillé hors tête **25 569** tris (v20 25 567 ; cible ≤ ~25,6 k).
- **GLB d'essai** `.scratch\fantassin-v21\glb\chr_fantassin_v21_test.glb` (84 Mo, hors `assets/`). Godot 4.7.2 headless (`GLTFDocument`,
  `v21_godot_test.gd` = test v20 + matière / texture de chaque surface) : **err = 0**, 35 images, 12 matières, **70 os**, contrat de nœuds
  identique à v20 ; `Fantassin` = 2 surfaces `M21_PEAU` (albédo 2048) + `M15_TETE` (albédo 2048) ; `Cape` / `Vetements` `M21F_TISSU`.
  Même test sur le GLB v20 : `Fantassin` 1 surface `M18_PEAU albedo_tex=aucune` (cause 1 confirmée). Commande (depuis Blender, s21 en tête
  de sys.path) : `import v21_glb as GL ; GL.exporter() ; GL.godot()` ; ou à la main :
  `"C:\Program Files\Godot\Godot_v4.7.2-stable_win64.exe" --headless --path C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v21\glb -s v21_godot_test.gd`.
- **Scripts** : `tools/blender/fantassin_refonte/v21/` = `.scratch\fantassin-v21\s21\` (sys.path : s21, s20, s19, s18, s17). Ordre :
  `v21_cou.diagnostic() ; reparer() ; controle() ; mesures()` -> `v21_peau.matieres() ; deplier() ; cuire() ; raccord() ; final()` (≈ 16 s)
  -> `v21_echarpe.copier_atlas() ; retourner_hp() ; cuire()` (≈ 22 s) -> `v21_glb.exporter() ; godot() ; budget()` -> `v21_rendu.tout()`
  (via `K.bg`, ≈ 4 min) -> cloud : `python3 v21_planches_pil.py <r21> <sortie>`.
- **Ressemble** : tête peinte dans le GLB (plus de tête blanche), cou continu de la mâchoire au col sans marche, sans couture de teinte ni
  bande sombre, largeur humaine sous l'oreille, nuque droite qui rentre dans le col montant ; écharpe de couleur tissu (plus d'anneau noir).
- **Ne ressemble pas / reste à valider (sans complaisance)** : la peau du corps est désormais cuite depuis la matière procédurale v18 :
  fissures turquoise sur tout le côté gauche du cou et de la nuque (motif procédural, plus chargé que le buste de référence où le cou n'a que
  quelques veines côté consumé) ; transition teinte visage sain / cou un peu plus claire sous le menton ; sterno-cléido-mastoïdiens et pomme
  d'Adam peu marqués (lissage) ; trapèzes / clavicules : formes v18 gardées sous le col (le col montant du gilet les cache, non remodelés) ;
  pli net sous le menton (angle mâchoire / gorge, 10 arêtes > 60°) ; l'écharpe reste le boudin régulier v20 (drapé à refaire, déjà noté) ;
  la cuisson peau ne couvre que la peau visible (la peau couverte est retirée depuis v18). Non vérifié : poses / skinning du cou en mouvement.
- **Pièges nouveaux** : `K.copie` puis `o.data.copy()` : un attribut ajouté APRÈS la copie n'existe pas sur la source -> stocker le masque
  « tête » en attribut sur la copie (`tete`) car les sommets du cou bougent ; les faces du pont avec les UV d'anneau (`uv_pont`) étirent la
  texture en traits verticaux : les déplier avec le corps ; `bake.use_clear` vide toute l'image : recuire une pièce dans une image temporaire
  puis recopier sur son masque UV ; un haut-poly généré par script peut avoir toutes ses normales inversées : vérifier avec
  `recalc_face_normals` avant toute cuisson ; `device_commit_files` puis import immédiat peut lire l'ancien fichier : relire / recharger.
- **Suite proposée** : avis de Juan David sur le cou ; si validé : peindre le masque des fissures du cou (quelques veines côté consumé comme le
  buste), puis poses de test du cou (rotation tête ±40°), puis reprise des pièces (épaulière, écharpe drapée, jupe, garde de l'épée).

## Réglages v22 — séance PC du 2026-11-27 (MCP Blender 4.5.17) : bottes, prise de l'épée, bras infesté, épée refaite — livré pour avis, PAS validé
Motif : Juan David sur la v21 (« déjà beaucoup mieux ») : bottes encore trop carrées ; il ne tient pas bien l'épée ; le bras droit de la splash
est envahi d'une vraie infestation turquoise (pas de filets fins) ; l'épée doit égaler les 2 nouvelles planches `fantassin_refs_2026-11-27/`
(`epee_3_vues.png`, `epee_3q_gros_plans.png`). Tête, visage, cheveux, cou v21 : GELÉS (aucun sommet de la tête ni peau du cou touchés).
Planches (`production/qa/evidence/fantassin-3d-2026-11-26/` et `/mnt/user-data/outputs/fantassin-v22/`) : `fantassin-v22-bottes-avant-apres.jpg`,
`…-poing-3-angles.jpg`, `…-bras-vs-splash.jpg`, `…-epee-iou-hautpoly.jpg`, `…-epee-iou-baspoly.jpg`, `…-epee-34.jpg`, `…-corps-camera-jeu.jpg`
(+ `-zoom`, simple recadrage x3 du même rendu). Tous les rendus du personnage viennent du GLB d'essai réimporté (ce que voit Godot).
- **Fichiers PC** (non commités) : `.scratch\fantassin-v22\22_modele.blend` (copie de `21_modele.blend`, qui reste intact ; **1,76 Go**).
  Collections `V22_HP` (épée haut-poly `W22_*`), `V22_BP` (épée bas-poly), `V22_FINAL` (`Epee22`, `Bottes22`, `Equipement22`) ; bottes
  haut / bas-poly `B22_*` dans `V20_HP` / `V20_BP`. Atlas `tex22\chr_fantassin_v22_{epee,bottes}_{albedo,normal,ao,rough,metal,orm,emission}.png`
  et `chr_fantassin_v22_peau_{albedo,orm,normal,emission}.png` (2048). GLB d'essai `glb\chr_fantassin_v22_test.glb` (115 Mo, hors `assets/`).
  Rendus `r22\`.
- **Scripts** : `tools/blender/fantassin_refonte/v22/` = `.scratch\fantassin-v22\s22\` (sys.path : s22, s21, s20, s19, s18, s17).
  Cloud d'abord : `python3 v22_trace_epee.py <sortie>` puis `python3 v22_trace_epee.py <sortie> decalque` (silhouettes, masques, éclair
  filtré -> `v22_epee_decalque.json`, `v22_epee_{face,dos}_{lum,coeur}.png`, à copier dans s22). Blender :
  `v22_epee` (`matieres ; lame ; pierre ; garde ; poignee ; rivets ; bas_poly`) -> `v22_cuisson.preparer('epee', bp, hp)` + `cuire('epee', carte)`
  (UNE carte par appel ; l'AO dépasse 140 s : la lancer par minuteur `bpy.app.timers`) `; assombrir ; orm ; final` ->
  `v22_bras` (`copier ; rasteriser ; peindre ; appliquer` ; `remettre` repart des cartes v21) -> `v22_poing` (`restaurer` (os des doigts et
  peaux depuis 21_modele.blend) `; regler ; appliquer ; attacher_epee`) -> `v22_bottes.tout()` puis cuisson `bottes` -> `v22_glb`
  (`equipement ; epee ; exporter ; godot ; budget`) -> `v22_rendu` (`scene(tag) ; poing ; bras ; bottes ; corps`) et `v22_epee_rendu`
  (vues ortho calées pixel pour pixel sur la planche) -> cloud : `v22_iou_epee.py <r22> <décalque> <hp|bp> <sortie.jpg>`,
  `v22_planches_pil.py <r22> <sortie>`.
- **1. Bottes** (`v22_bottes`) : empeigne refaite (sections super-ellipse : flancs n ≈ 3 au lieu de 5, arêtes plus arrondies), bout ARRONDI en plan
  (quart d'ellipse sur les 22 derniers %), dessus facetté comme la planche (cou-de-pied en pente, cassure à 68 %, coque du bout, chanfrein
  avant : hauteur du bout 5,8 -> 4,0 cm), bout relevé de 9 mm, couture du bout rapporté (sillon), tige resserrée à la cheville (-6 mm) et
  évasée vers le revers (+7 mm) ; semelle qui suit le pied (plus de dalle rectangulaire), crampons 3 cm / 1,2 cm de profondeur, cambrure
  avant ; revers, sangles croisées, rivets et boucle du revers droit : étape 3 de v20 relancée sur la nouvelle botte (inchangés).
  Haut-poly 2 x (170 k + 80 k + 3 x 60 k) ; bas-poly 2 x (760 + 320 + 300) = **2 760 tris** (v20 : 2 592), atlas `bottes` 2048 séparé
  (2e surface `M22F_BOTTES` du nœud `Equipement` ; les faces des anciennes bottes, z < 43 cm, sont retirées d'`Equipement20`).
- **2. Prise de l'épée** (`v22_poing`, résultats dans `v22_poing.json`) : axe de la poignée posé contre la paume (rayon 15,5 mm = rayon de
  la poignée v22, reculé de 2,6 cm vers le talon de la main, incliné de 40° sur la ligne des métacarpiens : prise de force en diagonale,
  la lame descend de 21° sous l'horizontale en pose de repos) ; chaque phalange (MCP, PIP, DIP, rotation +X Mixamo) se ferme pas à pas
  jusqu'au contact (index 73/58/10°, majeur 95/41/4°, annulaire 95/47/0°, auriculaire 95/52/0°) ; pouce cherché par grille + raffinement
  (bout du pouce par-dessus l'index, 11,5 mm de la cible). **La pose des doigts devient la pose de REPOS** (matrices des os édités, os
  « 4 » réalignés, pose remise à zéro) : poids de peau inchangés, contrôle maillage évalué = maillage de base (écart 0,000 mm), 70 os,
  mêmes noms. **Décalage local d'`Epee` sous `mixamorig:RightHand`** (repère de l'os, m / quaternion wxyz) : translation
  (0,02134 ; 0,06183 ; 0,03305), rotation (0,33781 ; -0,32194 ; -0,88033 ; 0,08519) = Euler XYZ (25,89° ; -147,32° ; -47,88°). Repère local de
  l'épée : origine = centre du poing sur l'axe, +Y vers la pointe, +X vers l'arête A, +Z = face avant (vers le dos de la main).
  Mesures : peau des doigts / paume à 10,8 mm minimum de l'axe (5 % sous 15,6 mm : la poignée de 15,5 mm s'enfonce de 0 à 5 mm dans les
  coussinets, ce qui se lit comme une prise serrée) ; pouce à 8,7 mm de l'axe (il appuie sur la poignée, ~7 mm d'interpénétration).
  **Attention animation** : la main est désormais FERMÉE au repos ; une animation Mixamo qui ferme aussi les doigts les fermera deux fois
  (filtrer les pistes des doigts droits, ou les remettre à zéro, lors du reciblage).
- **3. Bras droit infesté** (`v22_bras`, atlas peau copié en v22, matière `M22_PEAU` sur l'emplacement 0 de `Fantassin21`) : chaque texel
  du bras relié à sa position 3D (rastérisation UV), réseau calculé EN 3D dans le repère « bras déroulé » (cellules ~2,4 fois plus longues
  que larges le long du bras) : grandes veines (Worley gauchi 2 fois, largeur 2,4-4,6 mm), branches (1-1,5 mm) sur la moitié du bras,
  radicelles près des grandes veines ; halo bleu-gris autour ; cœurs « tendon » turquoise sombre ; plages d'émission saturées par endroits
  (bruit basse fréquence : surtout épaule / deltoïde / biceps, moins sur l'avant-bras, peu sur la main) ; sillon de 1,1 mm dans la normale.
  Zone : de l'épaule (deltoïde et trapèze jusqu'à x = -10 cm) à la main ; tête et cou exclus (emplacement 1 `M15_TETE` non touché, aucun
  texel à |x| < 10 cm). Les anciens filets fins v18 du bras (118 k texels d'émission + traits clairs) sont effacés avant (flou pondéré).
  Turquoise d'émission = (0 ; 0,80 ; 0,72), le même que la cape, l'épaulière et l'épée (≠ bleu foudre).
- **4. Épée refaite** (`v22_epee`) : DÉCALQUE des 3 vues (silhouette de face = contour exact de la lame, profil = épaisseur, éclair de face /
  dos filtré (cœur + ramifications reliées, reflets d'arête retirés) + 14 ramifications procédurales) ; plaques de pierre relevées à la main
  sur agrandissements (4 de face, 3 de dos, ailerons). Échelle : poignée 46 px = 31 mm -> 0,674 mm/px, épée 1,05 m, lame 9,9 cm de large.
  Haut-poly **≈ 1,41 M tris** : lame obsidienne FACETTÉE (arête centrale, plans à faible pente jusqu'à 58 % de la demi-largeur puis biseau franc
  vers un tranchant à 10 % d'épaisseur, pointe effilée), écailles cristallines (cellules de 14 mm inclinées une à une + sillons + liserés
  cyan), éclair turquoise en sillon émissif ; fourreau de pierre traversant + 7 plaques imbriquées (couches décalées de 0,6 à 1,6 mm,
  craquelures, éclats, cratères) ; garde en T laiton patiné (matière `M22_LAITON`, plus sombre / olive) : barre, chapeaux en équerre aux
  deux bouts, traverses avant / arrière, 43 rivets + 4 trous ; contre-garde noire en 3 blocs ; collier ; virole rivetée, bague, poignée
  enroulée en spirale (marche de 1,9 mm par tour, pas 2 cm), 2e virole, pommeau cylindrique riveté (6 rivets + bouton).
  **IoU silhouette (rendu ortho calé sur la planche, trous du masque bouchés)** : haut-poly face **0,962**, dos **0,932**, profil **0,864** ;
  bas-poly cuit 0,962 / 0,931 / 0,864. Bas-poly **1 136 tris** (budget 2,5 k : respecté ; v20 1 844), atlas `epee` 2048, matière `M22F_EPEE`.
- **Budget** : peau hors tête 7 192 + gilet 6 077 + épaulière 1 906 + équipement 8 166 + pantalon 798 + cape 1 598 = **corps habillé hors tête
  25 737 tris** (cible ≈ 25,6 k : **dépassé de ≈ 140 tris, +0,5 %**, dû aux bottes 2 760 au lieu de 2 592). Épée 1 136, lames 1 302 (hors corps).
- **Contrôles réellement faits** : GLB d'essai exporté puis ouvert dans **Godot 4.7.2 headless** (`GLTFDocument`, `v22_godot_test.gd`) :
  **err = 0**, 43 images, 14 matières, **70 os**, cape + épaulière = 5, nœuds `Fantassin_Rig` > `Skeleton3D` > `Fantassin` (2 surfaces
  `M22_PEAU` + `M15_TETE`), `Gilet`, `Epauliere`, `Equipement` (2 surfaces `M20F_CUIR` + `M22F_BOTTES`), `Vetements`, `Cape`, `Epee` sous
  `mixamorig_RightHand` (1 136 tris, `M22F_EPEE`), `Lames` sous `mixamorig_Spine2`, cheveux / yeux / oreilles sous `Head` (fuites RID en
  sortie = mode headless). Poids `Equipement22` : 4 influences max, 0 sommet sans poids, sommes = 1. Recouvrement UV : épée 0, bottes 0,4 %.
  Commande : `"C:\Program Files\Godot\Godot_v4.7.2-stable_win64.exe" --headless --path C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v22\glb -s v22_godot_test.gd`
  (ou depuis Blender : `import v22_glb as GL ; GL.exporter() ; GL.godot()`). Pas de test GdUnit4 (aucun code de jeu touché).
- **Ressemble** : épée — silhouette très proche des 3 vues (IoU 0,96 de face), lame large effilée facettée, pierre imbriquée, garde en T
  à blocs rivetés, poignée enroulée et pommeau riveté ; poing réellement fermé autour de la poignée, garde juste au-dessus du poing,
  pommeau qui dépasse sous la paume, lame vers le bas et l'avant en pose de repos ; bras droit couvert d'un réseau large ramifié lumineux
  de l'épaule à la main, lisible à la caméra de jeu.
- **Ne ressemble pas (sans complaisance)** : **bottes** — bout arrondi et plus bas, mais les flancs restent presque verticaux : la botte
  garde une allure « bloc » au rendu bas-poly (le bas-poly de 760 tris lisse les facettes du haut-poly) ; sangles et revers seulement en
  normale cuite sur le bas-poly (pas de relief de silhouette). **Épée** — l'obsidienne rend plus claire / turquoise pâle que le bleu-noir des
  planches dans le rendu 3/4 (éclairage du banc de rendu ; la vue de face est plus juste), l'éclair est un sillon émissif net mais moins
  « électrique » (pas de halo diffus sur la pierre ni d'étincelles) ; le rendu 3/4 de la planche est mal cadré (lame coupée, trop serré) ;
  contre-garde et ailerons de pierre plus simples que les gros plans ; écailles plus régulières que la planche. **Bras** — réseau plus
  « cellulaire » (mailles fermées) que les fissures en arborescence de la splash ; plages lumineuses moins saturées et moins larges que la
  splash sur l'avant-bras ; la main reste peu touchée. **Prise** — pouce légèrement enfoncé dans la poignée (7 mm) et bout du pouce qui
  se recourbe vu de l'extérieur ; l'inclinaison exacte de la splash (lame plus basse) demandera une rotation du poignet en animation.
  Non vérifié : skinning du poing en mouvement (aucune pose de test), rendu dans Godot (seulement chargement headless).
- **Pièges nouveaux** : exporter avec des scènes `GLB_*` importées dans le fichier fait partir leurs objets dans le GLB (doublons) :
  `v22_glb.nettoyer()` avant `exporter()` ; `bpy.ops.pose.armature_apply` refuse le contexte du MCP : appliquer la pose au repos en
  copiant `pose_bone.matrix` dans `edit_bone.matrix` (parents d'abord) ; `repere_paume()` remet la pose à zéro : l'appeler AVANT de
  fermer les doigts ; un rendu qui dépasse 140 s laisse le serveur MCP « indisponible » quelques minutes puis Blender redémarre
  (`sys.modules` vide : remettre les chemins s17-s22 dans `sys.path`) ; `K.only` (cuisson) masque au rendu les objets des scènes GLB :
  `v22_rendu.montrer()` ; une copie de matière cuite déjà existante prend un suffixe `.005` (renommer avant `exporter`).
- **Crédits** : aucun asset externe (tout procédural ; aucune IA payante).
- **Suite proposée** : avis de Juan David sur les 4 points ; si validé : bottes (bas-poly plus fin sur le bout ou facettes marquées dans le
  bas-poly), éclair de l'épée avec halo sur la pierre, poses de test (poing en mouvement, rotation du poignet de la splash), puis animations.

## Intégration v22 DANS LE JEU — 2026-11-27 (demande explicite de Juan David : « pousse cette version du Fantassin pour que je puisse la jouer »)
Validation d'intégration du modèle v22 TEL QUEL (défauts connus acceptés : bottes encore blocs, pouce 7 mm dans la poignée, épaulière / cape /
jupe perfectibles). Branche `claude/2026-11-27-fantassin-integration-v22`. Planches : `production/qa/evidence/fantassin-integration-v22-2026-11-27/`.
- **Installé** : `assets/models/characters/chr_fantassin_anim.glb` (2,9 Mo, géométrie + 10 clips) + 43 textures WebP EXTERNES
  `chr_fantassin_anim_<pièce>[_n|_orm|_emission].webp` (2048, 15,3 Mo ; VRAM compressée, `_n` en carte normale) = **18,2 Mo**. Même `uid` que
  l'ancien GLB. L'ancien modèle (GLB, 29 WebP, `.import`) et l'ancien clip d'ultime sont dans `assets/models/characters/legacy/` (`.gdignore`,
  `LISEZMOI.md` = retour arrière).
- **Fabrication** (cloud, sans Blender) : `python3 -I tools/art/fantassin_glb_jeu.py <chr_fantassin_v22_test.glb> assets/models/characters/legacy/chr_fantassin_anim.glb <sortie>`
  puis `godot --headless --path . -s tools/art/recibler_ultime_fantassin.gd` (repart toujours de `legacy/fantassin_quaternius.res` : le copier
  d'abord dans `assets/animations/`) puis contrôle `godot --headless --path . -s tools/qa/verif_fantassin_v22.gd`.
- **Clips reciblés** (le GLB v22 n'en avait aucun) : les 10 clips Mixamo de l'ancien GLB + l'ultime Quaternius, os par os (repos différents :
  rouleaux jusqu'à 94°, bras en A au lieu de T, hanche ×1,06). Écart de direction des membres vs ancien modèle **≤ 1,9°** sur tous les clips.
  Doigts NON animés : la main droite v22 est fermée au repos (une piste de doigts Mixamo l'aurait fermée deux fois).
- **Deux défauts trouvés et corrigés** : (1) la lame du GLB de Blender suit -Z du nœud `Epee`, le jeu l'attend sur +Y (`_fit_sword`, rallonge
  d'énergie, estoc plongeant) -> repère tourné, rendu identique, test `tests/unit/player/fantassin_model_test.gd` (vu échouer sans la
  correction) ; (2) la prise v22 sortait la lame à ~52° de l'ancienne dans TOUS les clips (épée à l'horizontale au repos) -> main droite
  tournée de 52,5° (repère de la main) : direction de la lame ≤ 0,9° de l'ancien modèle.
- **Épée** : `fantassin.json > weapon.model_blade = true` garde l'épée v22 (avant : remplacée par `wpn_epee_fantassin.glb`), émission au repos
  `model_glow_rest` 3 ; pulsations, aura et rallonge d'énergie inchangées. Menu et fiche (`main_menu.gd`, `hero_stage.gd`) idem. `false` = retour
  à l'épée d'énergie. `data_version` 78.
- **Budget** : 39 609 tris (ancien 117 200), 15 surfaces (ancien 17), 14 matières ; VRAM des textures ≈ 115 Mo (ancien ≈ 64 Mo, +51 Mo sur
  4 096 Mo provisoires d'ADR-0012) ; 70 os, 6 maillages skinnés (ancien 1). Taille : sommet du crâne 1,754 m (ancien 1,758), collision inchangée.
- **Vu en jeu** (rendu opengl3 logiciel du cloud) : repos, course, dash, attaques 1 et 3, ultime, estoc plongeant, combos, sélection du héros, hub.
  **À regarder sur PC** : dos très turquoise (cape turquoise + liseré Toon + émission des fissures à 6) ; poignet droit plié de 52° dans certaines
  poses ; doigts gauches figés ouverts ; ombres / rendu Forward+ non vus (le cloud n'a que le rendu de compatibilité).

## Idle avec prestance — 2026-11-27 (demande de Juan David : « une pose de base un peu mieux que celle-là : il se dandine dans tous les sens »)
Branche `claude/2026-11-27-fantassin-idle-prestance`. Planches : `production/qa/evidence/fantassin-idle-prestance-2026-11-27/`.
- **Diagnostic de l'ancien idle** (clip Mixamo reciblé, 2,63 s, `tools/qa/mesure_posture_fantassin.gd -- idle`) : épée tenue HAUTE
  (pointe à 1,65 m), épaules qui roulent de 19,9°, torse qui pivote de 24,7°, tête qui se déplace de 29 cm, pieds qui glissent de 18 cm,
  bras gauche écarté à 56° (bras « en A » du clip), bouclage imparfait (1,06°). Le bassin ne se déplaçait pas (roulis 4,8°) : le dandinement vient
  du haut du corps et des pieds, pas d'un balancement du bassin.
- **Banques** (CC0, crédits `assets/animations/CREDITS-fantassin-posture.md`) : Quaternius UAL 1 (copie glTF GitHub, téléchargée hors
  dépôt dans `/home/claude/j-ponzo/…`) et UAL 2 (copie du PC `.scratch/roster-motion/`). Outil `tools/art/recibler_ual_fantassin.gd`
  (reciblage par os, repère du modèle, doigts au repos). Regardés : `Sword_Idle` (accroupi, rejeté), `Idle_Loop` (référence du
  repos), `Idle_Rail_Loop` (idée de l'appui), `Idle_Shield_Loop`, `Sword_Block`, `Idle_No_Loop` (rejetés). Aucun clip de banque
  ne correspondait à un guerrier lourd à une épée : la posture est refaite par cibles.
- **Fabrication** : `godot --headless --path . -s tools/art/fabriquer_posture_fantassin.gd` -> `assets/animations/fantassin_posture.res`.
  Poses-clés (pieds plantés : écart 42 cm, gauche devant, pointes ouvertes ; bassin 4,5 cm plus bas, tourné de 9° ; buste droit, menton
  baissé ; épée basse à droite, pointe vers l'avant à 7 cm du sol), cuites à 30 i/s. Garde-fous à chaque image : pointe jamais sous
  le sol, lame jamais à moins de 1,5 cm des jambes (la poignée s'écarte). Main droite : doigts jamais animés.
- **Clips** : `idle` (4,8 s, boucle, 2 respirations : buste, épaules, bassin ±4 mm), `idle_pointe` (4,6 s, pointe posée et traînée
  sur ~40 cm en suivant des yeux, relevée d'un coup sec), `idle_canne` (5 s, lame plantée devant à droite, poids dessus, main gauche sur
  la hanche), `idle_nuque` (3,4 s), `idle_moulinet` (3 s, épée qui tourne 2 fois autour de la poignée, sur le côté), `idle_lancer`
  (3,4 s, l'épée QUITTE la main : piste du nœud `Epee`, parabole de 1,05 m, 2 tours dans le plan de face, rattrapée au poing).
- **Mesures** (`production/qa/evidence/…/mesures.txt`) : nouvel idle épaules 0,3°, bassin 0°, torse 0°, tête 1,4 cm, pieds 0, bassin
  latéral 0,8 cm, bouclage 0,06° ; toutes les variantes : pieds 0, pointe ≥ 0,3 cm au-dessus du sol (contact pointe / canne ≤ 1 cm
  pendant plus d'1 s), lame / corps ≥ 10 cm, début et fin = pose de l'idle (< 2°).
- **Jeu** : `hero_animator.gd` (`install_posture`, `pin_sword`, `_rest`, `play_rest_variant`), réglages `fantassin.json > poses > rest`
  (délai 6 à 11 s, poids des variantes, fondus 0,3 / 0,45 s), hasard `Rng.cosmetic()` (ADR-0007). Le lecteur ne remet pas une piste
  absente du clip suivant à sa valeur de départ (vérifié : épée restée en l'air à 1,56 m après un lancer interrompu) : `pin_sword`
  ajoute une piste constante « épée en main » à chaque clip qui n'anime pas l'épée ; `suspend()` remet aussi l'épée en main.
  Menu (`main_menu.gd`) et fiche du héros (`hero_stage.gd`) jouent `posture/idle` (sans variantes).
- **Vérifs** : import Godot 4.7.2, tests `tests/unit/player/fantassin_posture_test.gd` (11) verts, suite complète (voir la PR),
  captures studio et caméra de jeu (rendu opengl3 logiciel du cloud) : `tools/qa/capture_posture_fantassin.gd`,
  `tools/qa/capture_posture_jeu.gd`.
- **À juger sur PC** : poing droit fermé pendant le rattrapé (doigts non animés) ; main gauche ouverte (doigts gauches figés depuis
  v22) ; nuque peu lisible de dos ; pas d'étincelles quand la pointe gratte (VFX possible) ; transitions idle ↔ course à regarder en jeu.
- **Retour arrière** : supprimer `assets/animations/fantassin_posture.res` (le jeu, le menu et la fiche reviennent seuls à l'`idle`
  du GLB, sans variantes), ou `poses > rest > variants` = {} pour garder l'idle sans variantes.

## Cape vivante + idle joueur — 2026-11-27 (retours de Juan David en jeu : « la cape n'est pas du tout une cape mais une texture collée au personnage » ; « la pose est trop sérieuse, j'aimerais une pose un peu animée, ou limite il s'amuse un peu avec l'épée »)
Branche `claude/2026-11-27-fantassin-cape-vivante`. Planches et mesures : `production/qa/evidence/fantassin-cape-vivante-2026-11-27/`.
- **Diagnostic** : `Cape20` (1 598 tris) était un drap plaqué sur le dos (même peau que le gilet, aucun volume, aucune épaisseur) ; ses
  4 os `cape_front_*` / `cape_back_*` (côté gauche seulement, parent Spine2) n'étaient animés par rien. Aucune cape n'est peinte dans les
  atlas `gilet` / `tissu` (vérifié à l'image) : la « texture collée » était ce maillage.
- **Méthode choisie** : `SpringBoneSimulator3D` (présent dans Godot 4.7.2, vérifié dans le binaire ; absent de `docs/engine-reference/`) sur
  une VRAIE cape v27 modélisée dans Blender, 3 chaînes de 4 os. Pourquoi : natif (C++), ~17 µs par héros (mesuré), purement visuel
  (modificateur de squelette, rien dans la simulation de partie), collisions capsules intégrées, réglable dans les données. Écartés :
  simulation par code GDScript (plus lente, à maintenir), SoftBody3D (physique, coûteux, non déterministe côté rendu, inutile).
- **Mesh v27** (Blender 4.5.17 sur le PC, `tools/blender/fantassin_refonte/v27/v27_cape.py`, fichier `.scratch/fantassin-cape-27/27_cape.blend`
  sur le PC, NON versionné) : surface paramétrée posée sur le dos (rayons sur corps / gilet / équipement / vêtements), du col et des épaules
  jusqu'au genou, glissée SOUS les lames dorsales (3,2 cm de jeu mini, 0 sommet par-dessus au repos), tombe ensuite librement en s'évasant ;
  épaisseur 7 mm (deux faces + tranche, solidify), plis verticaux modélisés, ourlet en dents de scie, 2 lambeaux arrachés, 3 trous aux bords
  effilochés ; haut-poly = bas-poly lissé (Catmull-Clark 3) + froissés fins, cuit en normale 1024 (Cycles). 1 844 tris (ancienne cape 1 598) :
  **corps habillé hors tête ≈ 25 983 tris, +246 (+1,0 %) au-dessus des ≈ 25 737 de v22**.
- **Os** : `cape_{d,m,g}_{1..4}` (parent `mixamorig_Hips`, racine à 0,92 m juste sous les pommeaux des lames), 82 os au total. Poids : partie
  haute transférée du corps (rigide sous les lames), partie libre sur les chaînes (fondu entre colonnes et rangées).
- **GLB de jeu** (cloud) : `python3 -I tools/art/cape_fantassin_glb.py <GLB v22 sans cape v27> <cape27.glb> <cape27_normal.png> assets/models/characters assets/models/characters`
  -> `chr_fantassin_anim.glb` (contrat de nœuds inchangé, nœud `Cape` = maillage `Cape27`, matière `M27F_CAPE`, faces simples) + 4 textures
  `chr_fantassin_anim_cape[_n|_orm|_emission].webp` (1024, ~0,4 Mo) ; bande des fesses (0,80 à 0,975 m, 185 sommets) mêlée à 50 %
  max à la cuisse du même côté (`LEG_BLEND`) : sans cela la cuisse qui recule traversait la cape près de la racine ; endroit = îlot turquoise de l'atlas `tissu` v22, envers + tranche =
  îlot bordeaux (doublure visible dessous et dans les trous), trous d'atlas rebouchés, ourlet assombri, craquelures cyan qui luisent vers
  l'ourlet (fissure turquoise). GLB v22 d'origine : `git show 8e9fe7c:assets/models/characters/chr_fantassin_anim.glb`.
- **Jeu** : `src/gameplay/player/cape_vivante.gd` (installé par `player.gd`, `main_menu.gd`, `hero_stage.gd`), réglages `fantassin.json > cape`
  (raideur par articulation, amortissement, gravité, rayon, capsules bassin / cuisses / mollets, flottement = force opposée à la vitesse +
  rafale au hasard COSMÉTIQUE `Rng.cosmetic()`), garde de téléportation (modificateur avant les ressorts : coupe l'influence 3 images puis
  reprend ; avant correction la chaîne partait à 89° l'image d'une réapparition). `data_version` 80.
- **Mesures** (`tools/qa/mesure_cape_fantassin.gd`, modèle seul, 60 i/s ; `mesures-cape.txt`) : chaîne du milieu à ~5° au repos, ~52° vers
  l'arrière en course, ~70° au dash, 30° de côté dans les virages ; retombée à ±3° du repos en 0,25 s après l'arrêt ; pas de NaN ; partie
  libre (~600 sommets) : 0 à 2 sommets au contact en locomotion (≤ 4 cm, transitoires échantillonnés une image sur trois), jusqu'à 10
  sommets (≤ 3,3 cm) dans l'attaque 1 (fente : la jambe arrière passe sous l'ourlet), 3 dans `idle_canne` (5 cm) ; lames : 0 au repos,
  3 cm dans l'attaque 2. Le test `fantassin_cape_test` (0 sommet au repos et en course) passe seul 3 fois sur 3 ; il a échoué une fois
  dans la suite complète AVANT le mélange cuisse (1 sommet, 1,2 cm) : il dépend du pas de temps réel. Coût : ~17 µs par héros
  (8 héros : 354 µs l'image avec cape / 220 µs sans, rendu coupé) — négligeable devant 16,6 ms (ADR-0012 ; seuls les héros ont une cape).
- **Idle 2e passe** (`tools/art/fabriquer_posture_fantassin.gd`) : `idle` 3,2 s en boucle, deux appuis nets (genoux qui plient d'un coup,
  rebond 2,8 cm, pieds 0), épée qui se balance dans la main (sinus « carré », pointe ≥ 4,7 cm du sol), buste et regard qui suivent, tête qui
  penche ; bassin latéral 0,5 cm, roulis 0,3° (pas de dandinement). Variantes ajoutées : `idle_epaule` (épée sur l'épaule, tapote 3 fois en
  « sifflotant », main gauche sur la hanche, lame à 21 cm du corps et loin des lames dorsales), `idle_danse` (petit saut sur place, pieds
  décollés de 7 cm, retombe aux mêmes appuis, « ta-da »), `idle_poignet` (tour de lame au poignet dans un sens puis l'autre, finit en garde) ;
  délai 3,5 à 7 s (avant 6 à 11), lancer plus fréquent (poids 1,3). Doigts droits jamais animés. `mesures-idle.txt`.
- **Tests** : `tests/unit/player/fantassin_cape_test.gd` (8 : os, maillage / budget / matière, installation, coupure, traîne puis retombe,
  pas de pénétration corps / lames au repos et en course, sonde de mesure vue échouer puis corrigée, téléportation vue échouer puis
  corrigée), `fantassin_posture_test.gd` (idle vivant sans dandinement, 8 variantes, saut : glissement horizontal seulement),
  `fantassin_model_test.gd` (82 os).
- **Pas au niveau / à juger sur PC** : collisions = capsules sur les articulations, pas sur chaque sommet (la toile entre deux colonnes peut
  frôler une jambe en fente) ; colonnes `d` / `g` à ±17 cm, entre les jambes et les bords : 5 colonnes (ou colonnes posées sur les jambes)
  supprimeraient les contacts d'attaque ; froissés cuits atténués (0,45) car trop réguliers ; pas de « sourire en coin » (tête sans
  expressions) ; rendu Forward+ et Toon non vus (cloud = compatibilité opengl3) ; la cape reste turquoise vive comme l'atlas v22.
- **Retour arrière** : `fantassin.json > cape > enabled = false` (cape v27 figée au repos), ou revenir au GLB v22
  (`git show 8e9fe7c:assets/models/characters/chr_fantassin_anim.glb > assets/models/characters/chr_fantassin_anim.glb`, supprimer les 4 webp
  `_cape` et remettre `fantassin_model_test` à 70 os) ; idle : `git show 8e9fe7c:assets/animations/fantassin_posture.res`.

### Reprise sur le PC (Blender, la cape v27 est déjà faite ; seulement pour l'améliorer)
1. Ouvrir `C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-cape-27\27_cape.blend` (contient `Cape27`, `Cape27_HP`, les 12 os sur `Fantassin_Rig18`).
2. Dans la console Python de Blender : `import sys; sys.path.insert(0, r'C:\Users\escoj\Documents\best-slayer\tools\blender\fantassin_refonte\v27'); import v27_cape as C`
   puis, après réglage (ex. `C.COLS = {"d": 0.2, "dd": 0.35, "m": 0.5, "gg": 0.65, "g": 0.8}` pour 5 chaînes) : `C.construire(); C.cuire_normale(); C.os_et_poids(); C.exporter()`.
3. Cloud ou PC : `python3 -I tools/art/cape_fantassin_glb.py <GLB v22 de 8e9fe7c> .scratch/fantassin-cape-27/cape27.glb .scratch/fantassin-cape-27/cape27_normal.png assets/models/characters assets/models/characters`
   (5 chaînes : ajouter les noms à `NEW_BONES` et `fantassin.json > cape > chains`), import Godot, `tests/unit/player/fantassin_cape_test.gd`,
   `godot --headless --fixed-fps 60 --path . -s tools/qa/mesure_cape_fantassin.gd`, captures `tools/qa/capture_cape_jeu.gd` / `capture_cape_fantassin.gd`.
