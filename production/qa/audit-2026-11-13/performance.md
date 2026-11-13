# Audit performance — chemins chauds (2026-11-13)

Branche `claude/2026-11-13-audit`. Revue de code en lecture seule, Godot 4.7.2, rendu Forward+ (aucun
`rendering_method` dans `project.godot`, donc Forward+ par défaut), D3D12 sous Windows, physique Jolt.
Budget de référence : ADR-0012 (16,6 ms ; rendu 7,0 ms ; gameplay 3,0 ms ; interface et Feedback 1,0 ms ;
60 ennemis ; 2 000 appels de dessin ; effets P4 puis P3 réduits au-delà du budget de lisibilité).

## Ce qui est mesuré, ce qui est déduit

- **Mesuré par le coordinateur (headless, CPU seul)** : simulation ≈ 2-3 ms par image avec 30 à 40 ennemis ;
  première lame boomerang 29 ms ; apparition d'un ennemi 2-11 ms (30-60 ms quand plusieurs apparaissent dans la
  même image) ; ouverture de l'écran de niveau 10-15 ms ; pire image 14-17 ms en combat ; un pic isolé à 226 ms.
- **Déduit de la lecture du code (non mesuré)** : toutes les causes ci-dessous. Les coûts sont des **estimations
  d'ordre de grandeur**, à confirmer par une capture.
- **Angle mort important** : en headless, le rendu est factice. La compilation des shaders et des pipelines,
  l'envoi des maillages et textures au GPU et le coût des lumières **n'apparaissent pas** dans ces bancs. En jeu
  réel, les saccades de première utilisation (constats 3, 6, 7, 10) peuvent donc être **plus fortes** que mesuré.
  Il faut une capture fenêtrée (profileur Godot, profileur visuel, moniteurs « draw calls » et « objets ») sur la
  machine cible.

## Classement par rapport gain/risque

| # | Fichier:ligne | Problème | Fréquence | Coût estimé | Sévérité | Responsable |
|---|---|---|---|---|---|---|
| 1 | `src/gameplay/enemies/enemy_shapes.gd:29,60` | `load()` du GLB non conservé : la scène importée est relue à chaque apparition | par ennemi apparu | 2-10 ms | Haute | gameplay-programmer |
| 2 | `src/gameplay/waves/wave_manager.gd:522` | Scène de boss chargée de façon synchrone au moment de l'apparition | par boss | 50-250 ms (candidat n° 1 pour le pic de 226 ms) | Haute | gameplay-programmer |
| 3 | `src/gameplay/player/boomerang.gd:11,85` + `:58,73` | Premier lancer : chargement du GLB des lames, instanciation, `find_children`, stylisation, 1re compilation du shader fantôme et 1re OmniLight | 1re utilisation | ≈ 29 ms (mesuré) | Haute | gameplay-programmer + technical-artist |
| 4 | `src/vfx/sword_arc.gd:19,40-80` | Maillage du croissant reconstruit en GDScript (SurfaceTool, ~720 sommets, tableaux temporaires) à chaque coup | par coup d'épée (1 à 3 par attaque) | 0,5-1,5 ms par trace | Haute | technical-artist |
| 5 | `src/gameplay/waves/wave_manager.gd:323-332` | Toutes les annonces échues apparaissent dans le même tick (groupe de 1 à 4), plus `_announced.duplicate()` à chaque tick | par groupe (toutes les 0,7 s) | coût d'apparition × 4 dans une seule image | Haute | gameplay-programmer |
| 6 | `src/core/toon.gd:57` + `src/gameplay/enemies/enemy_base.gd:401` | `emission_enabled = true` au premier flash ou à la première alerte : le matériau change de variante de shader | 1re touche par type (puis chaque nouvel ennemi : matériau dupliqué) | compilation de variante : 5-50 ms la 1re fois (invisible en headless) | Haute (à confirmer GPU) | technical-artist |
| 7 | `src/gameplay/player/boomerang.gd:66-80` | Traînée : nouveau `MeshInstance3D` + `ShaderMaterial` + `Tween` toutes les 25 ms par lame | 40 par seconde par lame (× N lames avec Jumeau ou Renfort) | ~7 dessins transparents vivants par lame, et des allocations continues | Moyenne-haute | technical-artist |
| 8 | `src/core/fx.gd:16-35, 104-159, 163-189, 201-220` | Chaque effet alloue un maillage (TorusMesh, QuadMesh, CylinderMesh, ImmediateMesh), un matériau, un nœud et un tween ; `ring()` court déclenche aussi `impact()` (3 nœuds) | par coup, par explosion, par compétence | 0,05-0,2 ms par effet ; une claque au sol (`roster_kit.gd:293-296`) ≈ 14 nœuds dans la même image | Moyenne | technical-artist |
| 9 | `src/core/fx.gd:16,40,76,163,201` + `src/vfx/sword_arc.gd:16` | Budget de lisibilité **partiel** : seuls `Fx.impact`, les étincelles et les chiffres passent par `register_effect` ; anneaux, éclairs, traînées, flammes, piliers, traces d'épée et fantômes n'ont aucun plafond | permanent en combat chargé | nombre d'effets transparents non borné (contraire à ADR-0012) | Moyenne | technical-artist (+ game-designer pour les priorités) |
| 10 | `src/gameplay/enemies/projectile.gd:59`, `boomerang.gd:58`, `roster_kit.gd:726` | Une `OmniLight3D` créée par orbe ennemi, par lame et par onde de Faille | par projectile | coût GPU par pixel couvert ; 20 orbes = 20 lumières dynamiques de 3 m | Moyenne (à mesurer GPU) | technical-artist |
| 11 | `src/gameplay/waves/wave_manager.gd:436-443` (appelé `:190`, `:275`) | `get_nodes_in_group("enemy").filter(lambda)` + `is_ancestor_of` + `get_meta` à chaque tick physique | 60 par seconde × N ennemis | 0,1-0,3 ms par tick à 60 ennemis | Moyenne | gameplay-programmer |
| 12 | `src/gameplay/combat/hit_query.gd:18-39, 44, 50, 70` + `wave_manager.gd:416-424` | Chaque requête alloue `PhysicsShapeQueryParameters3D`, un tableau d'exclusion et un dictionnaire ; et elle **modifie la forme partagée** (rayon et hauteur), ce qui oblige Jolt à reconstruire la forme | par lame, par orbe et par coup, à chaque tick | 0,02-0,05 ms par requête ; ×(orbes + lames + éclairs) | Moyenne-basse | engine-programmer |
| 13 | `src/gameplay/enemies/enemy_base.gd:140-148` + `src/core/toon.gd:44` | Matériaux dupliqués par ennemi (et une passe de contour `ShaderMaterial` par surface stylisée) : aucun partage d'état, plus d'appels de dessin, coût à l'apparition | par ennemi | appels de dessin × 2 sur les surfaces à contour ; à mesurer face à la limite de 2 000 | Moyenne-basse | technical-artist |
| 14 | `src/ui/hud_danger.gd:22-51` ; `src/ui/hud.gd:318-338` ; `src/ui/hud_extra.gd:163-183` | Balayage de tous les ennemis et orbes, dictionnaires et tri à chaque image ; textes reformatés à chaque image (`Label.text` ignore une valeur identique, mais le formatage et les `call()` restent) | par image | 0,1-0,3 ms | Basse | ui-programmer |
| 15 | `src/ui/levelup_ui.gd:378-389` ; `src/core/feedback/readability_model.gd:55` | Cartes de niveau détruites puis recréées à chaque ouverture (10-15 ms mesurés, jeu en pause en solo) ; `update()` alloue un `filter` avec lambda à chaque `register_effect` | par montée de niveau ; par effet | 10-15 ms une fois ; négligeable à faible | Basse | ui-programmer |

## Détail et corrections

### 1. GLB d'ennemi relu à chaque apparition — `enemy_shapes.gd:29,60` (Haute)

`load(MODELS[id])` renvoie une `PackedScene` qui n'est conservée nulle part. Le cache de ressources de Godot ne
garde que des références faibles : la scène est libérée à la fin de `_use_model`. L'apparition suivante relit
donc le `.scn` importé depuis le disque. Si plus aucun ennemi de ce type n'est vivant, maillages et textures sont
aussi relus. S'y ajoute `ResourceLoader.exists()` (accès au système de fichiers) à chaque appel. C'est la cause
la plus probable des 2-11 ms par apparition. Correction sans risque : un cache statique qui conserve la
référence et garde le repli sur les primitives.

```gdscript
# enemy_shapes.gd
static var _scenes := {}  # id -> PackedScene (null = pas de modèle : silhouette en primitives)

static func _scene(id: String) -> PackedScene:
	if not _scenes.has(id):
		_scenes[id] = load(MODELS[id]) as PackedScene if MODELS.has(id) and ResourceLoader.exists(MODELS[id]) else null
	return _scenes[id]

static func decorate(enemy: Node3D, body_mat: BaseMaterial3D) -> Array:
	...
	if _scene(id) != null:
		return _use_model(enemy, body, id)
	...

# _use_model, ligne 60
	var model := _scene(id).instantiate() as Node3D
```

Préchauffage conseillé : appeler `_scene()` pour les 4 types au chargement de l'arène, puis instancier un
ennemi de chaque type hors champ pendant 2 images (même principe que `levelup_ui.gd:98 _prewarm`) pour
compiler ses variantes de shader (voir constat 6).

### 2. Boss chargé de façon synchrone — `wave_manager.gd:522` (Haute)

`load(BOSSES[boss_id])` est appelé à l'instant de l'apparition. Une scène de boss, avec ses modèles, matériaux et
scripts, est le candidat le plus probable du pic isolé de 226 ms. Correction : demander le chargement en tâche de
fond dès le début de partie (la liste des boss du mode est connue), et garder les références.

```gdscript
# wave_manager.gd
var _boss_scenes := {}  # chemin -> PackedScene, références gardées

func _prefetch_bosses() -> void:  # à appeler dans _ready / au début de partie
	for path: String in BOSSES.values():
		if ResourceLoader.exists(path):
			ResourceLoader.load_threaded_request(path)

func _boss_scene(path: String) -> PackedScene:
	if not _boss_scenes.has(path):
		var status := ResourceLoader.load_threaded_get_status(path)
		_boss_scenes[path] = (ResourceLoader.load_threaded_get(path) if status != ResourceLoader.THREAD_LOAD_INVALID_RESOURCE
				else load(path)) as PackedScene
	return _boss_scenes[path]

# _spawn_boss, ligne 522
	var scene := _boss_scene(BOSSES[boss_id])
```

Le tirage du boss (`Rng.stream("boss")`, ligne 508) n'est pas touché : le déterminisme est préservé. Reste
l'instanciation et la première compilation des shaders du boss. Un préchauffage hors champ pendant la pause
précédente (`Phase.BREAK`) les absorberait. Vérifier `ResourceLoader.load_threaded_*` dans
`docs/engine-reference/godot/` avant d'écrire le code.

### 3. Premier lancer de la lame boomerang — `boomerang.gd:11,85` (Haute, 29 ms mesurés)

Au premier lancer, dans la même image : `load()` synchrone du GLB `chr_fantassin_lames.glb`, `instantiate()`,
`find_children`, `Toon.stylize` (duplication des matériaux et passe de contour), première `OmniLight3D` et
première utilisation de `hero_ghost.gdshader` (traînée) et du matériau d'énergie. Correction : précharger et
préchauffer au chargement du Fantassin.

```gdscript
# boomerang.gd
const BLADES_SCENE := preload("res://assets/models/characters/chr_fantassin_lames.glb")

static func _blade_mesh() -> Mesh:
	if _cached_mesh == null:
		var scene := BLADES_SCENE.instantiate()
		var mi := scene.find_children("*", "MeshInstance3D", true, false)[0] as MeshInstance3D
		_cached_mesh = mi.mesh
		scene.free()
	return _cached_mesh

## Préchauffage (appelé une fois au chargement du Fantassin) : maillage en cache et shaders compilés hors combat.
static func prewarm(parent: Node3D) -> void:
	_blade_mesh()
	var probe := MeshInstance3D.new()
	probe.mesh = _cached_mesh
	probe.material_override = _energy_material(0.01)
	parent.add_child(probe)
	probe.position = Vector3(0.0, 1.0, -2.0)  # devant la caméra, presque invisible
	await parent.get_tree().process_frame
	await parent.get_tree().process_frame
	probe.queue_free()
```

`player.gd` (initialisation du Fantassin, vers la ligne 230) appellerait `BoomerangScript.prewarm(self)`.
Il faudra peut-être ajouter au préchauffage une sonde stylisée (`Toon.stylize`) et une `OmniLight3D` éphémère.
Mesurer le premier lancer avant et après.

### 4. Trace d'épée reconstruite à chaque coup — `sword_arc.gd:19,40-80` (Haute)

`_arc_mesh` génère 24 × 4 quads et un aileron avec des tableaux GDScript imbriqués, puis `SurfaceTool.commit()`,
**à chaque coup**. Le finisher en lance jusqu'à 3 (`player.gd:1565-1582`). Les paramètres prennent peu de
valeurs distinctes (portée, demi-angle, côté, couleur) : un cache suffit, et il est sans risque. Le maillage est
en lecture seule ; l'animation passe par le matériau et l'échelle.

```gdscript
# sword_arc.gd
static var _mesh_cache := {}

static func _cached_arc(radius: float, half: float, width: float, side: float, color: Color) -> ArrayMesh:
	var key := "%.2f|%.3f|%.2f|%d|%s" % [radius, half, width, signi(int(side)), color.to_html()]
	var mesh: ArrayMesh = _mesh_cache.get(key)
	if mesh == null:
		if _mesh_cache.size() > 64:
			_mesh_cache.clear()  # portée modifiée par les objets : garde-fou
		mesh = _arc_mesh(radius, half, width, side, color)
		_mesh_cache[key] = mesh
	return mesh

# spawn(), ligne 19
	mi.mesh = _cached_arc(radius, deg_to_rad(half_angle_deg), width, side, color)
```

### 5. Apparitions groupées dans le même tick — `wave_manager.gd:323-332` (Haute)

Les membres d'un groupe sont annoncés ensemble et ont le même `due_tick` : jusqu'à 4 `instantiate()` +
`_ready()` dans la même image, soit 30-60 ms mesurés. `_announced.duplicate()` est en plus alloué à chaque tick.
Correction : plafonner le nombre d'apparitions par tick, avec une valeur lue dans les données
(`waves.json`), et parcourir le tableau sans le copier. L'ordre et la règle restent fonction du tick, donc
déterministes. En revanche, l'instant d'apparition de certains ennemis recule d'un ou deux ticks : **à valider
par le créateur ou le game-designer**, puisque cela modifie la simulation sous autorité serveur (ADR-0006).

```gdscript
func _advance_markers() -> void:
	var cap := int(cfg.get("max_spawns_per_tick", 2))
	var spawned := 0
	var i := 0
	while i < _announced.size():
		var announcement: Dictionary = _announced[i]
		if int(server.tick) < int(announcement["due_tick"]) or spawned >= cap:
			i += 1
			continue
		_announced.remove_at(i)
		var marker: MeshInstance3D = announcement["marker"]
		_spawn_markers.erase(marker)
		marker.queue_free()
		if phase == int(announcement["phase"]) and not game_over:
			_spawn_enemy(announcement["entry"], announcement["pos"])
			spawned += 1
```

Si le constat 1 ramène une apparition sous 1-2 ms, ce plafond devient un filet de sécurité plutôt qu'une
nécessité. Appliquer **d'abord** le constat 1, mesurer, puis décider.

### 6. Changement de variante de shader au premier coup — `toon.gd:57`, `enemy_base.gd:401` (Haute, à confirmer GPU)

`Toon.stylize` produit des matériaux sans émission. Au premier flash (`Toon.flash`) ou à la première alerte
d'attaque (`set_glow`), `emission_enabled = true` change la clé de variante du `StandardMaterial3D` : Godot
génère et compile un nouveau shader à la première touche de chaque combinaison. Ensuite, chaque nouvel ennemi
(matériau dupliqué) refait la bascule, et la recherche de variante a son propre coût. Correction : activer
l'émission dès la stylisation, à énergie 0, sans aucun effet visuel ; flash et alerte ne touchent plus que
`emission` et `emission_energy_multiplier`. Retirer les lignes `emission_enabled = true` de `Toon.flash` et de
`set_glow`. Dans `Toon.flash`, tuer aussi le tween précédent, sur le modèle de `WeaponAura.pulse`.

### 7. Traînée du boomerang — `boomerang.gd:66-80` (Moyenne-haute)

Un `MeshInstance3D`, un `ShaderMaterial` et un `Tween` toutes les 25 ms, pour chaque lame. Avec Boomerang
Jumeau et Lame de renfort, sans limite de nombre (`player.gd:1099`), le coût monte linéairement. Correction : une
réserve de 8 fantômes par lame, réutilisés en anneau. L'alpha passe par `set_instance_shader_parameter("alpha", …)`,
ce qui demande `instance uniform float alpha` dans `hero_ghost.gdshader` (technical-artist). Plafonner aussi
globalement, par exemple 3 lames avec traînée au-delà desquelles les autres n'en ont pas.

### 8. Allocations par effet dans `fx.gd` (Moyenne)

- `ring()` (l. 17-18) crée un `TorusMesh` neuf à chaque appel ; les dimensions sont toujours identiques
  (0,88 / 1,0) et seule l'échelle varie. Un `static var` partagé suffit. Idem pour `QuadMesh` (l. 113, 206) et
  `CylinderMesh` (l. 167).
- `glow_material` et `_additive_material` créent un `StandardMaterial3D` par effet, parce que l'alpha est animé
  sur le matériau. Piste : animer `GeometryInstance3D.transparency` (par instance), avec un matériau partagé
  par couleur ou le même matériau additif à couleur de sommet. À valider par le technical-artist pour le rendu
  additif.
- `ring()` court (≤ 0,36 s, l. 34) appelle `impact()` : 3 nœuds, 3 matériaux, 3 tweens par anneau.

### 9. Budget de lisibilité partiel (Moyenne)

`ReadabilityModel` existe et respecte ADR-0012, mais seuls `Fx.impact` (l. 107), `_sparks` et `number` de
`feedback_service.gd` l'appellent. Échappent à tout plafond : `Fx.ring`, `beam`, `nova` (6 à 9 éclairs),
`streak` (traînées des croissants, `severe_crescents.gd:402,429`), `flame` (traînées des flammèches,
`kit_bolts.gd:127`), `pillar`, `SwordArc.spawn`, les fantômes du boomerang, `_fault_visual`
(`roster_kit.gd:713`) et les traînées de dash. Correction : passer `Fx._budget()` avec une priorité dans
`beam`, `streak`, `flame` et `ring` long (P4) et dans `ring` court et `pillar` (P3), et ajouter un plafond dur de
nœuds d'effet vivants (compteur statique incrémenté et décrémenté par le `queue_free`). Les priorités sont une
décision de design (GDD Feedback & juice R3) : à faire valider.

### 10. Lumières dynamiques à la volée (Moyenne, à mesurer GPU)

`projectile.gd:59` crée une `OmniLight3D` par orbe de Tireur ; s'y ajoutent `boomerang.gd:58` et
`roster_kit.gd:726`. En Forward+, une lumière de plus ne recompile pas de shader, mais chaque lumière coûte par
pixel couvert, et l'éclairage du premier rendu peut aussi provoquer une compilation de pipeline (non mesurable
en headless). Chaque orbe crée en plus son propre `SphereMesh` et son propre `StandardMaterial3D` (l. 37, 41).
Correction : un maillage et un matériau partagés par taille d'orbe ; lumière seulement sur les N premiers orbes
(par exemple 6), les autres utilisant un halo additif.

### 11 à 15 (basses ou moyennes-basses)

- **11** — tenir `_alive_count` et `_wave_alive_count` à jour par compteurs, sur `enemy_spawned` et `died`
  (déjà connectés lignes 370-371), au lieu de requêter le groupe à chaque tick.
- **12** — `HitQuery` : mettre en cache les formes par (rayon, hauteur) arrondis, sur le modèle de
  `_wedge_cache`, au lieu de modifier `_capsule` et `_cylinder` partagés ; réutiliser un
  `PhysicsShapeQueryParameters3D` statique. `_spawn_floor_free` : capsule et requête créées une seule fois.
- **13** — partager les matériaux par type d'ennemi. Le flash individuel passerait par un `material_overlay`
  partagé à `instance uniform`, ou par `set_instance_shader_parameter`. Changement de rendu : technical-artist.
- **14** — `hud_danger` : rafraîchir à 15 Hz et réutiliser les tableaux. `hud.gd` et `hud_extra.gd` :
  reformater seulement quand la valeur source change (seconde entière, invite modifiée).
- **15** — `levelup_ui` : construire 3 cartes une fois, puis mettre à jour leur contenu. `ReadabilityModel.update` :
  compacter `_active` sur place, sans `filter` ni lambda.

## Mesures à faire pour confirmer (dans cet ordre)

1. Banc d'apparition avant et après le constat 1 (`tools/qa/bench_hitch.gd`) : durée de `_spawn_enemy` par type,
   avec ou sans ennemi du même type vivant.
2. Capture **fenêtrée** sur la machine cible, scène « 60 ennemis » d'ADR-0012 : profileur Godot (Script, Physique,
   Rendu), moniteurs d'appels de dessin et d'objets, première touche de chaque type d'ennemi, premier lancer de
   lame, première apparition de boss.
3. Reproduire le pic de 226 ms avec horodatage : vérifier s'il coïncide avec `_spawn_boss` (constat 2).

## Points à faire valider par le créateur

- Constat 5 : apparitions étalées d'un ou deux ticks (effet sur le rythme des vagues ; valeur `max_spawns_per_tick` dans les données).
- Constat 9 : priorités P3 et P4 des effets aujourd'hui hors budget, et valeur du plafond dur.
- Constat 10 : orbes sans lumière au-delà de N, ce qui change la lisibilité du vert acide des tirs.
