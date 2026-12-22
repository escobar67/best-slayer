# 1. Rendu : lumière, décors, personnages

Relecture en lecture seule. Captures prises au commit 657336bf ; code relu à c84fbae5. Rien n'a pu être compilé ni lancé ici.
Chemins : `U` = `unreal/`, `S` = `U/BestSlayer/Source/BestSlayer/Private`, `G` = racine du dépôt.
Captures : `pcm` = `partie-complete-materiaux`, `ac` = `apres-correction`, `21c` = série du 21 décembre.

## Image d'ensemble et lumière en jeu : 5/10 (vu en jeu)
La base est solide (ombres portées, contrejour froid, braises chaudes), mais l'image est figée, sous un ciel bleu vide et sans étalonnage.
Les corrections du 22 décembre (sol, alcôves, liseré, télégraphe) vont dans le bon sens ; aucune image ne les montre encore.

- **R01** [P1][certain] Ciel bleu saturé et vide — le joueur voit un aplat bleu, sans nuage ni lune, au-dessus des murs. Preuve : toutes les captures pcm ; moyenne mesurée du ciel RGB (34,69,112), saturation 0,70 ; `S/Arena/BSArenaActor.cpp:139` (SkyAtmosphere seule) et `:758` BuildLighting, qui n'utilise pas les couleurs `sky` du JSON. Godot : `fonderie_ciel.gdshader`, nuages gris ardoise, moyenne (40,44,54), saturation 0,23 (capture `horde-fonderie-vue-apres.jpg`). Correction attendue : dôme de ciel peint, comme au Radôme, alimenté par les couleurs `sky`. Critère de réussite : nuages lisibles et saturation moyenne du ciel sous 0,30 dans vague_1_10s.
- **R02** [P1][certain] Air immobile — aucune cendre, escarbille ni vapeur dans la cour ; la Fonderie paraît éteinte. Preuve : captures pcm et ac ; aucun code d'arène ne lit `atmosphere` (Cendres 320, Escarbilles 160), `sparks` ni `steam`. Godot : `G/src/levels/fonderie/fonderie_decor.gd:949` _sparks et `:1107` _steam. Correction attendue : systèmes de particules d'ambiance pilotés par le JSON. Critère de réussite : sur 3 captures prises à 1 s d'écart, cendres et vapeur visibles et déplacées.
- **R03** [P1][certain] Aucun étalonnage en Fonderie — noirs, tons chauds et contraste ne suivent pas la direction artistique. Preuve : `S/Arena/BSArenaActor.cpp:786-793` ne règle qu'exposition, vignette et halo, alors que `S/Arena/Radome/BSRadomeArenaActor.cpp:396-411` pose saturation, contraste, occlusion et table de couleurs. Godot : profil `fonderie` de `G/assets/data/arena_grade.json`. Correction attendue : appliquer le même bloc à la Fonderie. Critère de réussite : même cadrage Unreal et Godot, écart de luminance moyenne sous 15 %.
- **R04** [P1][probable] Pas de lumière rebondie par le décor — flancs et creux tombent au noir net, les feux chauds n'éclairent pas la pierre voisine. Preuve : `S/Arena/BSArenaActor.cpp:123`, tout le décor est un UProceduralMeshComponent, type que Lumen ne met pas dans son cache de surface ; des lumières d'appoint sans ombre compensent. Même cas au Radôme. Correction attendue : convertir le décor en StaticMesh. Critère de réussite : murs et sol présents dans la vue Lumen Scene, halo orange visible sur la pierre près d'une vasque. À confirmer d'abord avec cette vue.
- **R05** [P1][certain] Matériau par défaut à la première attaque du boss — sur une quinzaine de mètres, le sol devient une grille grise. Preuve : pcm boss_03s, message « Preparing Shaders (2) » ; aucun préchargement de PSO dans le code. Correction attendue : précharger les matériaux de combat pendant le chargement. Critère de réussite : première attaque sans grille ni message, cache de shaders vidé au préalable.
- **R06** [P2][certain] Grain en blocs — bruit carré qui scintille dans les ombres. Preuve : pcm victoire_02s (porte), matin victoire_02s (jambes du boss) ; `U/BestSlayer/Config/DefaultEngine.ini:15` MegaLights actif. Correction attendue : réduire les lumières qui se recouvrent ou augmenter les échantillons. Critère de réussite : aucun bloc visible à 100 % sur la porte, caméra fixe.

Corrigé dans le code, à revoir en jeu : corps entier peint en orange, rouge ou vert pendant les télégraphes ; bandes de cour presque noires ; silhouettes noires (liseré) ; zones de danger qui grimpaient sur les murets ; caméra de victoire dans la porte.

Ce qui est déjà bon : opposition froid et chaud lisible ; vraies ombres portées ; environ 90 images/s.

## Décor et surfaces de la Fonderie : 4,5/10 (vu en jeu)
Les volumes et le plan sont justes, mais îlots et machines restent des boîtes et des prismes, loin de la planche d'ambiance.
La pierre est convaincante ; les détails qui font une fonderie manquent.

- **R07** [P1][certain] Modèles existants non utilisés — le joueur se bat autour de boîtes : caisses lisses, lingots en dalles, presses en panneaux plats. Preuve : pcm vague_2_10s ; `S/Arena/BSArenaActor.cpp:278` BuildDecor et `:556`. Godot : `G/src/levels/fonderie/fonderie_islands.gd:116` place `env_fonderie_{caisses,creuset,lingots,poutrelles,presse}.glb`. Correction attendue : importer ces cinq modèles, comme le script du Radôme le fait déjà pour deux d'entre eux. Critère de réussite : les cinq modèles visibles en jeu, aucune boîte nue à moins de 10 m du joueur.
- **R08** [P1][certain] Vasques sans flamme — une lueur orange sort de bols vides. Preuve : captures pcm et ac ; `S/Arena/BSArenaActor.cpp:621` n'ajoute qu'un prisme de braise. Godot : `fonderie_decor.gd:760` _forge et `:931` _flame_mat. Correction attendue : flammes animées et étincelles sur chaque vasque. Critère de réussite : flamme visible à la distance de jeu et en mouvement sur deux captures.
- **R09** [P2][certain] Cylindres creux et à facettes — tuyaux et cuves ouverts aux bouts, volant vu comme un rectangle. Preuve : `S/Arena/BSArenaMeshBuilder.cpp:139` AddTube sans bouchons, `:34` AddTri à normales plates ; pcm boss_12s et boss_30s, cuve de droite. Correction attendue : bouchons, normales lissées, axe du volant tourné vers la cour. Critère de réussite : aucune facette ni bout ouvert visible à 8 m.
- **R10** [P2][certain] Sol uniforme — ni grilles, ni plaques de métal, ni gravats, avec des taches noires qui se répètent. Preuve : `fonderie-vue-large.png` ; `U/tools/arena/build_fonderie.py`, commentaire vers la ligne 312, « pas les plaques encastrées ni le parallaxe ». Godot : `fonderie_decor.gd:1027` _floor_grate et `:308` _wall_rubble. Correction attendue : grilles, plaques, suie sous les îlots et tas de gravats. Critère de réussite : au moins trois repères de sol distincts en vue large, aucune tache répétée visible.
- **R11** [P2][certain] Alcôves éclairées sans source visible — la lumière vient de nulle part. Preuve : captures pcm. Godot : `fonderie_decor.gd:389` et `:1042` _neon_tube. Correction attendue : lampes ambre, les barres blanches étant proscrites par la direction artistique. Critère de réussite : une lampe visible dans chaque alcôve éclairée.
- **R12** [P3][certain] Lointain et piliers simplifiés — tours sans créneaux ni fenêtres allumées, piliers qui ressemblent à des échelles. Preuve : `S/Arena/BSArenaActor.cpp` BuildDecor (tours : `:628`) ; captures pcm pour les piliers, tours jamais vues en jeu. Godot : `fonderie_decor.gd:526-653`. Correction attendue : créneaux, fenêtres et croisillons. Critère de réussite : château reconnaissable en silhouette.

Corrigé dans le code, à revoir en jeu : porte de forge grise et sans matière ; sol trop clair, bruité et brillant ; gueule du four brûlée au blanc ; alcôves noires. Attention : `build_fonderie.py` ne tourne qu'avec `matin.ps1 -Retour`, sinon les corrections de matières (porte, sol, four) resteront invisibles.

Ce qui est déjà bon : pierre des arcades crédible ; plan de la cour fidèle ; four central qui donne un point de repère.

## Arène du Radôme : 5,5/10 (aperçu hors moteur)
Jamais vue dans Unreal : la note ne peut pas dépasser 7. Le code est plus complet que celui de la Fonderie (ciel peint, étalonnage, occlusion, modèles réels).
L'éclairage n'a jamais été réglé sur une image du moteur et l'aperçu est nettement plus sombre que Godot.

- **R13** [P1][certain] Aucune capture prévue — l'arène peut être cassée sans que personne ne le voie. Preuve : `U/tools/matin.ps1` `:191`, `:216`, `:234` lancent toujours L_Fonderie, jamais BSMap=radome ; `U/BestSlayer/Data/arena_render_radome.json` se dit « JAMAIS réglé sur une image d'Unreal ». Correction attendue : ajouter un passage Radôme au lancement du matin. Critère de réussite : vue large, vague et boss du Radôme capturés à chaque passage.
- **R14** [P1][probable] Piste trop sombre — héros et ennemis risquent de s'y fondre. Preuve : `apercu-1.png`, piste brun très foncé ; exposition 0,3 non calibrée. Godot : `radome-1-debut-crepuscule.jpg`, piste lisible sous un ciel doré. Correction attendue : régler exposition et teinte de piste sur capture Unreal. Critère de réussite : silhouettes lisibles en niveaux de gris, luminance de piste à 15 % près de Godot.
- **R15** [P2][certain] Poussière dorée absente — le crépuscule perd sa profondeur. Preuve : `look_dusk.atmosphere` (Poussiere 240) n'est lu par aucun code Unreal. Godot : même capture de crépuscule. Correction attendue : particules d'ambiance, communes avec la Fonderie. Critère de réussite : poussière visible à contrejour.
- **R16** [P2][probable] Ciel et piste pauvres en détail — nuages, fissures et flaques peu ou pas visibles. Preuve : `apercu-1.png` face à la capture Godot ; l'aperçu peut ne pas tout rendre. Correction attendue : vérifier dans le moteur puis renforcer. Critère de réussite : nuages dorés et fissures visibles en vue de jeu.

Corrigé dans le code, à revoir en jeu : plaques de neige en grille répétée sur la toundra (`sols-hlsl.png` ne la montre plus).

Ce qui est déjà bon : dôme éventré et montagnes, silhouette forte ; modèles réels réutilisés ; étalonnage et occlusion branchés.

## Modèles et matières des personnages en scène : 6/10 (vu en jeu)
Le Fantassin et le Contremaître texturés tiennent la comparaison ; les ennemis, vus le plus souvent, sont délavés et perdent leur couleur de rôle.
Les autres héros et boss texturés n'apparaissent dans aucune capture relue : ils ne sont pas couverts par cette note.

- **R17** [P1][certain] Ennemis gris plâtre — Tireur, Tank et Pétard se confondent dans la mêlée. Preuve : pcm vague_3_25s et vague_2_10s ; Tireur moyen RGB (95,98,90), saturation 0,14. Godot : `horde-fonderie-gros-plan-apres.jpg`, laiton, ventre orange et tissu rouge avec les mêmes valeurs de saturation. Cause probable : `U/tools/setup_materials.py:187-190` désature en espace linéaire, `G/src/core/painted_look.gd:96-117` en sRGB. Correction attendue : désaturer comme Godot ou recalibrer .38/.5. Critère de réussite : chaque type reconnu à sa couleur à la distance de jeu, saturation à 0,05 près de Godot.
- **R18** [P1][certain] Lueurs de rôle absentes — laiton du Tank et veines de lave du Fissureur éteints. Preuve : `G/assets/data/enemies.json:67` et `:74` (`warm_glow`) ; `U/tools/setup_materials.py:327-329` ne lit que metallic et roughness. Godot : `painted_look.gd` apply_warm_glow. Correction attendue : masque émissif tiré de la texture. Critère de réussite : laiton et veines brillants dans une zone d'ombre.
- **R19** [P2][certain] Contremaître trop brillant — aspect plastique ou chrome plutôt que métal usé. Preuve : pcm boss_12s et boss_30s ; metallic .35, roughness .55. Correction attendue : rugosité plus haute et variée. Critère de réussite : aucun reflet blanc étendu sur le torse.
- **R20** [P2][probable] Jambes du héros perdues dans le sol — bottes noires sur sol sombre. Preuve : ac vague_1_10s, pcm vague_3_10s ; le sol a encore été assombri depuis (`floor_value_scale` 0,6), un liseré ajouté. Correction attendue : vérifier puis relever liseré ou sol. Critère de réussite : contour des pieds lisible dans l'ombre.
- **R21** [P3][certain] Facettes visibles de près sur Tireur et Tank. Preuve : pcm vague_3_25s. Correction attendue : normales lissées ou carte de relief cuite. Critère de réussite : contour lisse à 5 m.

Corrigé dans le code, à revoir en jeu : personnages gris sans texture (vu réparé) ; Sévère en cône et sphère, modèles ajoutés depuis mais jamais vus texturés ; tête du Contremaître hors cadre.

Ce qui est déjà bon : héros très réussi (cape, lame lumineuse) ; ombres ancrées au sol ; matières du Contremaître détaillées.
