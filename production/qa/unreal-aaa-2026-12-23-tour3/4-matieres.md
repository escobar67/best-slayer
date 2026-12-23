# Tour 3 : matières et modèles (commit d8d5c918)

**Méthode.** Lecture du chemin complet (données, `matin.ps1 -Retour`, C++), puis `check_materials.py` et `check_models.py` relancés (0 écart). Les 5 ennemis ont été préparés pour de vrai en Python, hors du dépôt. Le liseré est recalculé texel par texel (scripts `q/t3m.py` et `q/t3m2.py`).
**Limites.** Rien n'a été compilé ni vu dans Unreal. Le calcul du liseré prend une sphère éclairée par la lune à 0,95, la contre-lumière à 2 lux et un ciel froid estimé. Il ignore les feux de forge, Lumen, le relief et la conversion finale des couleurs : ce sont des ordres de grandeur. Les règles internes d'Unreal citées (tailles d'écran des niveaux de détail, formule du reflet) sont connues, non relues ici. Les héros n'ont pas pu être exportés (Godot absent).

« Aujourd'hui » = `presentation.json` du commit. « Avec les valeurs » = liseré des ennemis 0,08 / puissance 4 / albedo 1, et entrée Fissureur.

## Verdicts

| N° | Aujourd'hui | Avec les valeurs |
|---|---|---|
| R17 | rouvert | corrigé dans le code, à revoir en jeu |
| R18 | rouvert | rouvert (Fissureur) ; Tank corrigé dans le code |
| R19 | corrigé dans le code | idem |
| R21 | corrigé dans le code | idem |
| R22 | rouvert | rouvert (boss, Fantassin) ; ennemis corrigés dans le code |
| R23 | corrigé dans le code | idem |
| R24 | corrigé dans le code | idem |
| R25 | corrigé dans le code | idem |
| R26, moitié modèles | corrigé dans le code | idem |
| R27 | corrigé dans le code | idem |

- **R17.** Saturation identique à Godot (`setup_materials.py:123-129`, écart max 0,004).
  - Aujourd'hui, le liseré ramène les quatre ennemis à une teinte de 219 à 229°. L'écart de couleur Tireur/Pétard tombe à 0,8-1,0.
  - Avec les valeurs, il remonte à 1,7-1,8, autant que sans aucun liseré (1,7-1,9). Le liseré n'est donc plus en cause. Tireur et Pétard restent proches sous la lumière froide.
- **R18.**
  - Fissureur : il n'apparaît jamais en jeu, même avec son entrée dans `presentation.json`. Voir E20.
  - Tank : chaîne vérifiée sur un GLB réellement préparé (`tank_warm` en émission, force 1,1, comme Godot). Effet discret : 1,2 % des texels, émission médiane 0,007 et 0,047 au 90e centile. Aujourd'hui, le liseré à 0,45 la noie.
- **R19.** Rugosité remappée (`setup_materials.py:239-247`, `models.json` > contremaitre > `roughness_min` 0,3) : médiane 0,255 → 0,478. Reflet 0,18. Le métal de la carte est presque nul (0,05), donc la baisse du reflet agit bien. « Aucun reflet blanc étendu » reste à confirmer dans `boss_12s`.
- **R21.** Normales soudées (Tank 1 423, Tireur 860), gardées à l'import (`import_models.py:107`), et maillage plein.
- **R22.** Part du liseré dans la lumière du corps (critère : moins de 25 %), selon l'angle de la lune :

| Modèle | Aujourd'hui | Avec les valeurs |
|---|---|---|
| Faucheur | 69-75 % | 17-22 % |
| Tireur | 62-69 % | 12-16 % |
| Tank | 69-75 % | 16-22 % |
| Pétard | 59-67 % | 10-14 % |
| Contremaître | 57-65 % | inchangé |
| Mère-Crachat | 55-63 % | inchangé |
| Grand Recycleur | 64-71 % | inchangé |
| Astrarique | 23-29 % | inchangé |
| Fantassin | 33-40 % | inchangé |
| Sévère | 23-30 % | inchangé |
| Demain-9 | 18-23 % | inchangé |
| Brèche | 19-25 % | inchangé |

  Le second critère (teinte du Pétard entre 10 et 40°) n'est pas atteint dans mon calcul : 352° lune de face, 277° à contre-jour. Sans aucun liseré, on a déjà 1° et 289° : c'est la lumière froide, pas le liseré. Critère à reformuler. Le contrôle automatique annonce 16° parce qu'il suppose une lumière blanche (voir R32).
- **R23.** `lods: 1` pour les cinq ennemis, passé à `make_lods` (`import_models.py:503`). L'import efface d'abord l'ancien dossier (`:140`), donc aucun ancien niveau ne reste. Agit seulement avec `-Retour`. Coût : voir R31.
- **R24.** `material_look.py:24-30` : S = 2 × s², soit 0,3 → 0,18, 0,35 → 0,245 et 0,5 → 0,5. Formule juste et appliquée une seule fois sur chaque chemin.
- **R25.** `setup_materials.py:579-581` crée l'erreur, `matin.ps1:177-181` la recopie dans `resume.json`. Limites : R29.
- **R26, moitié modèles.** `prepare-models.ps1:31-97` : un échec par modèle, les autres continuent, code de sortie 1. Le résumé ne nomme pas les modèles en échec : voir R29.
- **R27.** `material_look.py:111-117` : luminosité appliquée avant la conversion. 1,2 → × 1,517 ; paramètre `Brightness` laissé à 1, donc pas de double effet. Albédo au-dessus de 1 : 0,02 % des texels du Fantassin, négligeable.

**Espaces de couleur : aucun défaut trouvé.** Teinte, liseré et masque chaud sont convertis une fois ; normales et rugosité sont en linéaire ; `*_warm` reste en sRGB.

**Lave du Fissureur : pas de contresens.** Teinte 22°, contre 29° pour l'orange réservé `#FF8A1F`. Ses attaques sont de type feu et `feedback.json:143` lui donne déjà cette couleur de préparation. À surveiller une fois visible : la lave brille en permanence (luminance 0,70 sur 5 % des texels, pour un corps vers 0,015). Elle peut masquer la montée orange de son attaque.

## Matières et modèles : 6,5/10 (lu dans le code, calcul hors moteur)
Les conversions Godot → Unreal sont justes et la chaîne `-Retour` est cohérente. Jamais vu dans le moteur, donc 7 au plus.
Il manque le Fissureur, et le liseré des boss dépasse encore la matière. **5,5/10 si les valeurs en attente ne sont pas posées.**

- [P1][certain] E20. Fissureur jamais présent en partie — le joueur ne rencontre pas cet ennemi, ni ses veines de lave. Preuve : `BSWaveWorld.cpp` (`SpawnableTypes` et `ClassFor` : quatre types, sinon `nullptr`), `BSGameDataLoader.cpp:233` (mêmes quatre), aucune classe Fissureur dans `Private/Enemies`. Le journal le dit : « types pas encore portés, retirés du tirage ». Godot : `arena_waves.json:52` et `:61`. Correction attendue : porter l'ennemi ; d'ici là, ne pas compter R18 comme fini. Critère de réussite : un Fissureur visible en vague, veines allumées.
- [P1][probable] R22. Liseré des boss trop fort — Contremaître, Mère-Crachat et Grand Recycleur bleu-gris, matière recouverte. Preuve : `presentation.json:381` (0,3, puissance 3, sans `albedo`), 55 à 71 % de la lumière du corps. Fantassin (`:382`, 0,22) : 33 à 40 %. Godot : liseré des héros teinté par la matière (`rim_tint` 1). Correction attendue : boss vers 0,06-0,08, puissance 4, albedo 1 ; héros vers 0,10-0,12, albedo 1. Critère de réussite : moins de 25 % pour chaque modèle.
- [P1][probable] R28. Le héros garde les réductions automatiques retirées aux ennemis — doigts, visage et armure simplifiés sur le personnage toujours à l'écran. Preuve : aucun `lods` pour les quatre héros dans `models.json`, donc 3 niveaux (`import_models.py:469`). Caméra à 3,9 m (`hero_controller.json:6`) : taille d'écran 0,37 à 0,44, sous le seuil usuel de 0,5. En combat de boss (+2,6 m) : environ 0,22, sous 0,25. Le niveau réellement affiché n'est pas prouvé. Godot : modèles source de 33 000 à 34 000 triangles. Correction attendue : `lods: 1` pour les héros. Critère de réussite : aucune différence en jeu avec `r.ForceLOD 0`.
- [P2][certain] R29. Des échecs d'import passent sans être nommés — une matinée paraît réussie avec d'anciens modèles. Preuve :
  - `import_models.py:493-517` : aucun `try` par modèle. Une exception arrête tous les suivants, après effacement de l'ancien dossier (`:140`).
  - GLB introuvable : noté dans `import-modeles.json` seulement (`:497-500`).
  - `setup_materials.py:554-598` : un modèle sans maillage ne crée aucune erreur.
  - `matin.ps1:164-165` : le résumé dit « code 1 » sans nom, et `prepare-models.log` n'est pas copié dans les preuves (`:182`).
  - `matin.ps1:177-181` : l'ancien `materiaux-modeles.json` n'est pas supprimé avant ; si le script plante, son contenu est relu comme neuf.
  
  Correction attendue : `try` par modèle, erreur « aucun maillage », rapports supprimés au départ, journal copié. Critère de réussite : un GLB retiré exprès est nommé dans `resume.json`.
- [P2][certain] R30. « Roche mate » et « fer mat » rendus plus lisses que la carte seule. Preuve : `material_look.py:80` multiplie la carte par 0,85. Une multiplication ne peut que lisser : Grand Recycleur, médiane 0,57 → 0,48 ; Fissureur, 0,27 → 0,23, avec 87 % de la carte déjà sous 0,35. Godot ignore ce bloc sur une carte cuite (`painted_look.gd:43-52`) et garde 0,57 et 0,27. Le reflet réduit compense en partie. Correction attendue : facteur 1, et `roughness_min` pour obtenir du mat. Critère de réussite : rugosité médiane d'au moins 0,57 (Recycleur) et 0,6 (Fissureur).
- [P3][probable] R31. Ennemis lointains en maillage plein. Preuve : 60 × 6 000 = 360 000 triangles par passe, redessinés dans les ombres (lune et feux de forge), sans version légère au loin. Probablement tenable sur RTX 4060 et conforme à l'art-bible (5 à 10 000 par ennemi), mais jamais mesuré à 60. Correction attendue : mesurer d'abord ; si besoin, une réduction sous 0,12 de taille d'écran. Critère de réussite : 60 ennemis sous 16,6 ms.
- [P3][certain] R32. Le contrôle automatique du liseré est trop optimiste. Preuve : `check_materials.py:114-130` utilise une lumière blanche et la couleur moyenne ; il affiche la valeur en place (135 %) en simple information, sans échouer, et ne regarde ni boss ni héros. Par texel, la teinte n'agit qu'à 48-67 %, car les couleurs sont sombres (`setup_materials.py:134`). Correction attendue : lumière de l'arène, calcul par texel, échec au-dessus de 25 %. Critère de réussite : le contrôle est rouge sur les valeurs actuelles des boss.

**Ce qui est déjà bon :** conversions de reflet, luminosité, saturation et teinte exactes ; ordre préparer → importer → matériaux correct ; les 5 ennemis Tripo se préparent sans erreur.
