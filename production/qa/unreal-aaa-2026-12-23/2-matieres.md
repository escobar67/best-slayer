# Tour 2 : matières des personnages (commit 76c2380d, base c84fbae5)

Méthode : lecture du code, mesures Python sur les textures, les cartes et les captures, et un petit rendu hors moteur des GLB (pose de repos, 3 à 4 angles, lune + contre-lumière + ciel aux valeurs du jeu, liseré du maître). Ce rendu ignore reflets, Lumen, relief et tonemapper : ses valeurs sont des ordres de grandeur. Il retombe sur la capture (Tireur : saturation prédite 0,040, mesurée 0,03 à 0,05 dans `vague_2_10s`). Rien n'a été revu dans Unreal. Les captures datent d'avant 9545221c (liseré actuel) et d'avant ce correctif.

## Verdicts
- **R17 : rouvert.** La saturation est juste (`unreal/tools/setup_materials.py:123` rejoue `Image.adjust_bcs` de `painted_look.gd:117`, écart max 0,004 ; `check_materials.py` passe). Mais elle ne change presque rien (albédo du Tireur : 0,185 → 0,214) et le liseré ajouté depuis recouvre la couleur. Voir A et B.
- **R18 : rouvert (partiel).**
  - Tank : chaîne correcte en lecture (masque `relief/tank_warm.png`, `glb_add_relief.py`, nom `tank_warm` non pris pour une carte linéaire, force 1,1). Elle n'agit qu'avec `matin.ps1 -Retour` (voir D). Effet faible : 0,9 % des pixels du Tank allumés, émission médiane de 0,035 à 0,05 en linéaire, sous le liseré (jusqu'à 0,45). Critère « laiton brillant dans l'ombre » peu probable.
  - Fissureur : rien. Il est absent de `unreal/tools/models.json` et de `presentation.json > models`, alors que ses veines faisaient partie de R18.
- **R19 : rouvert.** Bonne cause trouvée (le bloc `contremaitre_peint` ne vise pas le robot) et rugosité multipliée par 1,8, mais la carte Tripo est elle-même lisse : médiane 0,255, 80 % des texels sous 0,35 (avant : 93 %). `RoughnessFactor` 1,0 la laisse telle quelle, et le reflet est environ 1,7 fois celui de Godot (voir C). Critère « aucun reflet blanc étendu » non atteint, à confirmer en jeu.
- **R21 : rouvert.** La soudure est correcte, mais ne touche (écart > 5°) que 4,8 % des sommets du Tireur et 8 % du Tank, soit 5 à 6 % de la surface. La capture montre un maillage réduit : ce n'est pas la cause principale. Voir B.

## D'où vient la perte de couleur (Tireur, saturation de la couleur moyenne)
| Étape cumulée | Saturation |
|---|---|
| Texture brute | 0,467 |
| Saturation 0,5 (voulue, comme Godot) | 0,224 |
| Teinte froide `#D2D8E0` (voulue, comme Godot) | 0,169 |
| Lune et ciel froids | 0,073 |
| Contre-lumière bleue 2 lux (propre à Unreal) | 0,061 |
| Liseré de la capture (blanc 0,1, puissance 4) | 0,040 |
| **Liseré actuel (`#B9CCE8`, 0,45, puissance 2,6)** | **0,113, mais bleue (teinte 217°)** |

- Le grand saut propre à la scène est l'éclairage froid sur un albédo déjà gris. Le liseré actuel aggrave ensuite tout : la mesure remonte, mais c'est du bleu, pas la couleur du modèle. Un contrôle sur la seule saturation donnerait donc un faux vert.
- Exposition : elle n'est pas en cause à elle seule, elle multiplie matière et liseré de la même façon (`BSArenaActor.cpp:789`).
- Texture : pas en cause. Les fichiers sont colorés (Tireur 0,47, Tank 0,37, Pétard 0,48).
- Godot (`horde-fonderie-gros-plan-apres.jpg`) : Pétard à 0,43 et 0,50. Ses AgX contraste 1,4 et contraste 1,12 (`arena_grade.json`) ne sont pas repris dans Unreal ; part probable, non chiffrée.

**Tireur, Tank et Pétard se distingueront-ils par la couleur ? Non, pas avec le liseré actuel.** Teintes moyennes prédites : 217°, 226°, 234°, toutes bleu-gris. L'écart de couleur (plan ab) Tireur/Tank tombe de 2,8 sans liseré à 1,5. Il restera la silhouette et des taches locales : gueule verte, pagne rouge, ventre orange.

## Matières des personnages : 5/10 (lu dans le code, aperçu hors moteur)
Portage de `painted_look.gd` soigné et testé, mais les quatre critères de réussite ne sont pas atteints ou pas démontrés.
Deux causes principales, liseré et niveaux de détail, sont hors du correctif.

- [P1][certain] R22 (A). Liseré qui repeint les ennemis en bleu-gris : le joueur voit trois corps pâles de même teinte. Preuve : `unreal/BestSlayer/Data/presentation.json:373` (0,45, puissance 2,6), choisi par `setup_materials.py:383`, ajouté en émission pure ; albédo linéaire voisin de 0,03, donc le liseré fait de 62 à 75 % de la lumière du corps et dépasse la matière sur environ la moitié des pixels (rendu hors moteur). Godot : `fantassin.json:318` avertit qu'au-delà de 0,1 le héros vire au blanc. Correction attendue : essayer 0,06 à puissance 4, ou 0,10 à puissance 6, ou teinter le liseré par la couleur de base ; reprendre aussi les boss (0,3) et les héros (0,22). Critère de réussite : liseré sous 25 % de la lumière du corps, teinte moyenne du Pétard entre 10° et 40°.
- [P1][probable] R23 (B). Ennemis affichés en niveau de détail réduit à la distance de combat : facettes, doigts et tuyaux disparus, lentille du Tireur détachée du corps, détails de texture perdus. Preuve : `vague_3_10s` (Tank et Tireur) et `vague_3_25s`, comparés au GLB de 6 000 triangles rendu sous le même angle : la forme est différente, pas seulement l'ombrage. `import_models.py:469` et `:480` créent 2 réductions automatiques sans fixer ni taille d'écran ni qualité ; à 3-5 m un Tireur n'occupe que 0,47 à 0,28 de l'écran. Non prouvé : le niveau réellement affiché n'est pas dans les journaux. Godot : maillage plein. Correction attendue : `LOD_COUNT = 1` pour les ennemis (6 000 triangles), ou seuils très bas (moins de 0,12). Critère de réussite : doigts du Tank et tuyaux du Tireur visibles à 5 m ; vérification rapide avec `r.ForceLOD 0`.
- [P2][probable] R24 (C). Reflet recopié sans conversion : matières plus brillantes que dans Godot. Preuve : `material_look.py:71` et `:82` passent 0,3 tel quel. Godot calcule F0 = 0,16 × s² = 0,0144, Unreal 0,08 × s = 0,024, soit 1,67 fois plus (formules moteur connues, non relues ici) ; seul 0,5 est identique. Correction attendue : `Specular` = 2 × s² (0,3 → 0,18) et, pour le Contremaître, un plancher `RoughnessMin` vers 0,45. Critère de réussite : pas de reflet blanc étendu sur le torse dans `boss_12s`.
- [P1][certain] R25 (D). Le passage court ne corrige ni R18 ni R21, sans le dire. Preuve : `matin.ps1:160` ne lance que les matériaux ; préparation et import seulement avec `-Retour` (`:161-166`). `setup_materials.py:547` ne signale que l'absence de `BaseColor` : un Tank sans `tank_warm` passe sans erreur. Correction attendue : erreur si le modèle a un `warm_glow` et pas d'`Emissive`. Critère de réussite : `resume.json` nomme le manque.
- [P2][certain] R26 (E). Un échec de préparation n'arrête pas `-Retour`. Preuve : `prepare-models.ps1` lève une erreur dès le Fantassin, premier de la liste, si Godot est introuvable ; Tank, Pétard et Tireur ne sont alors pas préparés. `matin.ps1:164-165` note seulement le code et importe les anciens fichiers. Correction attendue : continuer modèle par modèle et marquer le résumé en rouge. Critère de réussite : Tank préparé même sans Godot.
- [P2][probable] R27 (F). Luminosité multipliée en linéaire : Fantassin plus sombre que dans Godot. Preuve : `setup_materials.py` (`Brightness`, après conversion) contre `painted_look.gd` (`albedo_color` en sRGB, converti ensuite) : 1,2 donne environ 1,5 dans Godot et 1,2 dans Unreal. Même écart pour Brèche (0,88) et Demain-9 (0,95), trop clairs. Correction attendue : convertir la valeur comme la teinte. Critère de réussite : facteur 1,5 pour le Fantassin.

Enchaînement avec `-Retour` : ordre correct (préparer, importer, matériaux), noms de matériaux et d'images cohérents, espaces de couleur corrects.

Ce qui est déjà bon : saturation identique à Godot et testée ; usure, métal et rugosité des ennemis alignés ; masque du Tank fidèle à la règle de Godot.
