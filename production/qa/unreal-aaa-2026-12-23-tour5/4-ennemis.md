# Tour 5 : ennemis des vagues (lot c14a2fef, version Unreal)

| N° | verdict | preuve |
|---|---|---|
| E03 cône du Tank | **tenu** (lu dans le code, à voir en jeu) | `BSEnemyTypes.cpp:75-117` : ouvert au début de la préparation, suit l'orientation, retiré à la fin, à l'interruption et à la mort (`BSEnemyBase.cpp:877`). Même portée et même angle que le coup (`:69`, `:116`). Réserve : E26 |
| E04 projection au mur (règle et événement) | **tenu** | `BSEnemyBase.cpp:623-627` (armement), `:749-766` (contact), `:784-827` (étourdissement 1 s, Élite 0,5 s, son, secousse, événement `WallSlam`). L'événement n'a pas encore d'abonné : attendu, l'effet est dans un autre lot |
| E05 résistances | **partiel** | Coups du héros : `BSEnemyBase.cpp:602-603`, explosions `:583-584`, lecture `BSGameDataTypes.h:130`. Trou : l'orbe renvoyé n'indique pas son type, `BSEnemyProjectile.cpp:153-161` |
| E06 contournement d'obstacles | **tenu** (géométrie simulée seulement) | `BSEnemyBase.cpp:215-222`, `:768`, `:829-844`, fidèle à `enemy_base.gd:826-880` ; test TenReapersSkirtObstacles vert |
| E13 ennemi tombé hors de l'arène | **tenu** | `BSEnemyBase.cpp:846-868` : sous -5 m pendant 1 s, mort sans récompense ; `OnDied` est diffusé, donc la vague le décompte. Un corps coincé entre 0 et -5 m n'est pas couvert, comme dans Godot |
| E14 trois ennemis absents | **tenu** | `BSWaveWorld.cpp:122-157` (7 types, normaux et Élites), `BSGameDataLoader.cpp:~231`, `BSMatchDirector.cpp:182` ; règles dans `BSEnemySpecials.cpp`. Réserves : E24, E25, E27 |
| E20 modèles du Soigneur et du Volant | **tenu** (aperçu hors moteur) | `unreal/tools/export_enemy_shapes_glb.gd`, `models.json` ; images `soigneur-*.jpg` et `volant-*.jpg` |

**Chemin suivi :** `DefaultEngine.ini:5` (BSMatchGameMode) → `BSMatchGameMode.cpp` StartPlay → `BSMatchDirector.cpp:182` (types) → `BSWaveWorld.cpp:127-157` (classe) → `BSMatchDirector.cpp:861-863` (apparition, abonnement à la mort) → `:1076` et `:337-358` (décompte) → `BSWaveFlow.cpp:163` (fin de vague). Aucune rupture trouvée.

**Limites :** rien n'a été compilé dans Unreal ni vu en jeu. `run.sh ennemis` : 34 tests sur 34 verts. Les 6 images sont des rendus logiciels, pas des captures d'Unreal. Les notes sont donc plafonnées à 7.

## Règles et vagues : 7/10 (lu dans le code)
Les sept types apparaissent, attaquent, meurent et sont décomptés, avec les valeurs de Godot.
Il reste un type de dégât perdu sur l'orbe renvoyé. Aucun ennemi intouchable capable de bloquer une vague n'a été trouvé : le Fissureur reste sous terre 2,65 s au plus (Élite 3,5 s).

- **E05, reste à faire** [P2][certain] L'orbe renvoyé compte comme un coup physique pour les résistances — renvoyer un orbe sur un Tank fait 25 % de dégâts en moins, et le Soigneur ne subit pas ses 20 % de plus. Preuve : `BSEnemyProjectile.cpp:153-160` remplit `bPhysical` mais pas `DamageType` ; un type vide devient « physique » (`BSGameDataTypes.h:132`). Godot : `projectile.gd:148` transmet `"type": damage_type` (« faille »). Correction attendue : `Packet.DamageType = DamageType;`. Critère de réussite : un test renvoie un orbe « faille » sur un Tank (résistance 0) et sur un Soigneur (+20 %).

## Annonces et effets : 6/10 (aperçu hors moteur)
Sur les images, le cône rouge, la fissure orange, le soin nacré et la ligne de piqué se distinguent bien et respectent les couleurs réservées.
La mort du Fissureur peut être invisible, et la fissure s'approche d'un motif interdit.

- **E24** [P2][certain] Fissureur tué en s'enfonçant ou en remontant : il meurt sous le sol — le joueur porte le coup fatal et ne voit ni chute ni cadavre entier, jusqu'à 1,6 m trop bas pour un corps d'environ 1,2 m. Preuve : `BSEnemySpecials.cpp:124-127`, le cas `Dead` ne remet pas `Depth` à 0 ; `BSEnemySpecials.h:32` continue d'abaisser le corps, et `BSEnemyBody.cpp:50-56` l'applique aussi au cadavre. Godot : `fissureur.gd`, `_on_phase_entered`, `_set_depth(0.0)` à la mort. Correction attendue : remettre `Depth` et `RiseFrom` à 0 à la mort (ou remonter en 0,1 s). Critère de réussite : tué à mi-enfouissement, le corps est posé au sol, et un test le vérifie.
- **E25** [P2][certain pour le code, probable pour la perception] Fissure à rameaux lumineux et sans dalles — le joueur voit une ligne brisée orange avec des branches latérales, proche des « éclairs en racine » au sol interdits par Juan David (`HANDOFF.md:~832`), au lieu d'un sol qui se soulève. Preuve : `BSEnemyFx.cpp:219-226` (« Rameaux vers les bords ») ; `effets-tank-fissureur.jpg`. Godot : plaques inclinées, `enemies.json:118` `fissure_look > slab_*`. Correction attendue : retirer les rameaux, montrer la largeur par des dalles soulevées et de la poussière. Critère de réussite : couloir et largeur lisibles depuis la caméra de jeu, sans branche lumineuse ; image validée par Juan David.
- **E26** [P2][probable] Cône du Tank et fissure plats sur sol inégal (point reconnu par l'auteur) — sur une rampe ou au bord d'une estrade, une partie de la zone dangereuse passe sous le sol : le joueur est touché hors du dessin visible. Preuve : dessin à 3 cm au-dessus d'un plan à la hauteur des pieds (`BSEnemyFx.cpp:102-153`, `:159`), avec test de profondeur (`setup_vfx_materials.py:168-173`). Godot : ses commentaires mentionnent des estrades et terrasses gravissables (`enemy_base.gd`, `_skirt_obstacles`). Correction attendue : projeter chaque point sur le sol, ou utiliser un décalque. Critère de réussite : captures sur rampe et bord d'estrade, contour entier visible.
- **E28** [P3][probable] Nom de l'Élite Volant caché par ses ailes — l'étiquette est à environ 1,9 m des pieds, pour un modèle de 2,46 m, avec test de profondeur. Preuve : `BSEliteComponent.cpp`, BuildLabel, `LabelLiftCm = 45`. Correction attendue : la placer au-dessus du modèle. Critère de réussite : nom lisible ailes ouvertes à 10 m.
- **E29** [P3][certain] Les images ne montrent pas les valeurs du jeu — cône de 350 cm / 55° / 1 s sur l'image contre 270 cm / 45° / 0,8 s en jeu ; fissure de 8 × 1,5 m contre 4 × 1,6 m ; ni foule ni Élite. Preuve : `unreal/tools/enemy-fx-preview/preview.cpp`. Correction attendue : lire `enemies.json` dans l'outil. Critère de réussite : mêmes valeurs, plus une vue à 20 ennemis avec 3 Tanks.
- **E30** [P3][probable] Coût des annonces en foule non mesuré — elles sont redessinées à chaque image hors du budget d'effets, environ 250 quads ou plus par Tank. Preuve : `BSVfxWorld.cpp:1349`. Critère de réussite : temps d'image relevé sur le PC avec 60 ennemis.

## Modèles : 7/10 (aperçu hors moteur)
Le Soigneur (robe, lanterne) et le Volant (ailes) sont très différents des autres silhouettes et soignés.
Leur rendu dans la lumière froide de l'arène et leurs clips dans Unreal restent à voir. Aucun défaut P0 à P2 trouvé.

## Sons : 5/10 (lu dans le code, jamais entendu)
Chaque attaque a un son, mais plusieurs sont empruntés et marqués provisoires.
C'est hérité de Godot, donc fidèle, mais nettement sous le niveau AAA.

- **E27** [P2][certain pour les fichiers, probable pour la confusion] Le Soigneur sonne comme une récompense — le joueur entend une montée de niveau ou une gemme alors que l'ennemi se soigne. Soigneur et Volant n'ont ni impact, ni mort, ni voix propres, et le Volant reprend la voix de la Mère Crachat. Preuve : `assets/data/audio.json:1822-1824` (`level_up_1.wav`, `gem_1.wav`) et `~1875-1916`. Godot : identique. Correction attendue : sons propres aux deux types, sans parenté avec les récompenses. Critère de réussite : à l'écoute en aveugle, soin ennemi et gemme ne sont pas confondus.

## Points reconnus par l'auteur
| Point | Gravité pour le joueur |
|---|---|
| Un seul niveau de détail (Soigneur, Volant) | **P3** : peu d'exemplaires à la fois (12 % du budget de vague au plus). Nombre de triangles non relevé ; à mesurer sur le PC |
| Fissureur traversable tant qu'il touche quelqu'un à sa sortie | **P3** : évite d'éjecter ou de coincer le héros ; il reste frappable |
| Cône du Tank non vérifié sur sol inégal | **P2** : c'est une annonce de danger, voir E26 |

## Ce qui est déjà bon
- Chemin complet branché dans le mode par défaut, Élites comprises.
- La zone dessinée du Tank est exactement celle qui touche, sur sol plat.
- Silhouettes et couleurs d'annonce immédiatement distinctes sur les images.
