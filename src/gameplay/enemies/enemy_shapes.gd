extends RefCounted
## Silhouettes provisoires des ennemis (bible artistique §3 : « la forme dit le rôle »), construites en primitives
## en attendant les modèles 3D. Les pièces de corps partagent le matériau de l'ennemi (flash, couleur d'Élite) ;
## les pièces d'accent sont en métal sombre. Présentation seulement : aucune collision ajoutée.
##   Faucheur (corps à corps) : voûté, penché en avant, bras-lames, pointes dans le dos.
##   Tireur (tir) : cuve ronde, bouche cerclée, petites pattes.
##   Tank (tank) : carré, épaulières, casque, bouclier riveté.
##   Pétard (kamikaze) : petit, rond, cerclé, pattes courtes.
##   Fissureur (zone, feu) : bête de roche à quatre pattes, basse et large, veines de lave (modèle Tripo seulement).
##   Soigneur (soutien, 2026-12-16) : grand et fin, robe longue et capuche pointue, bâton plus haut que lui surmonté
##   d'une lanterne nacrée en cage (« Lantern », allumée par soigneur.gd). Procédural seulement (pas de GLB).

const PaintedLook := preload("res://src/core/painted_look.gd")
const GameData := preload("res://src/core/game_data.gd")


## Modèles riggés et animés (Chantier 3, 2026-11-14 ; tools/blender/build_enemies.py) : pièces dures sur squelette,
## clips idle / move / attack_windup / attack / hit / death joués par enemy_animator.gd. Prioritaires sur MODELS.
const RIGGED_MODELS := {
	"faucheur": "res://assets/models/enemies/enm_faucheur_rig.glb",
	"tireur": "res://assets/models/enemies/enm_tireur_rig.glb",
	"tank": "res://assets/models/enemies/enm_tank_rig.glb",
	"petard": "res://assets/models/enemies/enm_petard_rig.glb",
}
## Modèles Tripo riggés (2026-12-09, tools/blender/rig_ennemis_tripo.py, option « mixte » choisie par Juan David) :
## Pétard et Tank sur les os et clips de build_enemies.py, Faucheur sur l'humanoïde Tripo (clips reportés).
## Tireur (2026-12-10, GLB envoyé par Juan David) : os et clips de build_enemies.py + 2 pattes du milieu.
## Prioritaires sur RIGGED_MODELS quand enemies.json > modeles_tripo > actif est vrai (faux = retour aux anciens).
const TRIPO_MODELS := {
	"faucheur": "res://assets/models/enemies/enm_faucheur_tripo_rig.glb",
	"tank": "res://assets/models/enemies/enm_tank_tripo_rig.glb",
	"petard": "res://assets/models/enemies/enm_petard_tripo_rig.glb",
	"tireur": "res://assets/models/enemies/enm_tireur_tripo_rig.glb",
	# Fissureur (2026-12-11, « lava monster » envoyé par Juan David) : pas d'ancien modèle, celui-ci sert toujours
	"fissureur": "res://assets/models/enemies/enm_fissureur_tripo_rig.glb",
}
## Repli : modèles statiques d'après les concepts du moodboard (TRELLIS, allégés), bougés par enemy_motion.gd.
const MODELS := {
	"faucheur": "res://assets/models/enemies/enm_faucheur.glb",
	"tireur": "res://assets/models/enemies/enm_tireur.glb",
	"tank": "res://assets/models/enemies/enm_tank.glb",
	"petard": "res://assets/models/enemies/enm_petard.glb",
}
const Motion := preload("res://src/gameplay/enemies/enemy_motion.gd")
const Animator := preload("res://src/gameplay/enemies/enemy_animator.gd")
const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const EnemyVariety := preload("res://src/vfx/enemy_variety.gd")
## Scènes des modèles gardées en mémoire (audit du 2026-11-13) : sans référence, Godot libère le GLB dès qu'il est
## instancié et le relit à chaque apparition (2 à 11 ms par ennemi, une vague en fait apparaître plusieurs à la fois).
static var _scenes := {}


## Scène du modèle de `id` (chargée une fois) : le modèle riggé s'il existe, sinon le statique, sinon null.
static func model_scene(id: String) -> PackedScene:
	if not _scenes.has(id):
		var path := model_path(id)
		_scenes[id] = load(path) as PackedScene if path != "" else null
	return _scenes[id]


## Chemin du modèle de `id` : Tripo (si activé dans les données), sinon riggé, sinon statique, sinon "".
## Un type qui n'a QUE son modèle Tripo (Fissureur) le garde même quand l'interrupteur est coupé.
static func model_path(id: String) -> String:
	var tables: Array[Dictionary] = [RIGGED_MODELS, MODELS, TRIPO_MODELS]
	if tripo_models_enabled():
		tables.push_front(TRIPO_MODELS)
	for table: Dictionary in tables:
		if table.has(id) and ResourceLoader.exists(table[id]):
			return table[id]
	return ""


## Interrupteur des modèles Tripo (enemies.json > modeles_tripo > actif).
static func tripo_models_enabled() -> bool:
	var block: Dictionary = GameData.get_domain("enemies").get("modeles_tripo", {})
	return bool(block.get("actif", false))


## Charge à l'avance les modèles de tous les types (début de partie), pour que la première vague ne saccade pas.
static func preload_models() -> void:
	for id: String in MODELS.keys() + TRIPO_MODELS.keys():   # tous les types (le Fissureur n'a que son modèle Tripo)
		model_scene(id)


## Habille l'ennemi. Renvoie les matériaux du modèle 3D (flash, alerte, Élite), vide si silhouette en primitives.
static func decorate(enemy: Node3D, body_mat: BaseMaterial3D) -> Array:
	var body := enemy.get_node_or_null("Body") as Node3D
	if body == null:
		return []
	var id := str(enemy.get("enemy_id"))
	if model_scene(id) != null:
		return _use_model(enemy, body, id)
	var accent := StandardMaterial3D.new()
	accent.albedo_color = Color(0.13, 0.12, 0.14)
	accent.metallic = 0.4
	accent.roughness = 0.6
	PaintedLook.stylize_material(accent, {"outline": 0.02, "rim": 0.25})
	# Les autres pièces existantes (yeux, bouclier, tube, mèche) passent aussi en rendu peint
	for c in body.get_children():
		if c is MeshInstance3D and c.name != "Mesh":
			PaintedLook.stylize(c, {"outline": 0.015 if not c.name.begins_with("Eye") else 0.0, "rim": 0.3})
	match str(enemy.get("enemy_id")):
		"faucheur":
			_faucheur(body, body_mat, accent)
		"tireur":
			_tireur(body, body_mat, accent)
		"tank":
			_tank(body, body_mat, accent)
		"petard":
			_petard(body, body_mat, accent)
		"soigneur":
			_soigneur(body, body_mat, accent)
	return []


static func _use_model(enemy: Node3D, body: Node3D, id: String) -> Array:
	# Les primitives restent dans la scène (cachées) : le code de jeu peut encore les lire (bouclier du Tank)
	for c in body.get_children():
		if c is Node3D:
			(c as Node3D).visible = false
	var model := model_scene(id).instantiate() as Node3D
	# Modèle riggé (AnimationPlayer) : animateur de clips ; modèle statique : mouvements procéduraux
	var rigged := model.find_child("AnimationPlayer", true, false) != null
	var holder: Node3D = Animator.new() if rigged else Motion.new()
	holder.name = "Model"
	body.add_child(holder)
	holder.add_child(model)
	model.rotation.y = PI   # les modèles exportés regardent +Z ; l'avant des ennemis est −Z
	if rigged:
		holder.call("setup", enemy, model, id)
	else:
		holder.call("setup", enemy, id)
	# Pas de contour : sur un maillage généré et allégé, la coque inversée crée des points noirs
	# Métal, rugosité, usure et détails chauds par type (enemies.json > materials, audit 2026-12-04 point 44)
	var block: Dictionary = (GameData.get_domain("enemies").get("materials", {}) as Dictionary).get(id, {})
	var opts := {"outline": 0.0, "brightness": 1.0, "rim": 0.3, "rim_tint": 0.2, "materials": block}
	opts.merge(look_options(GameData.get_domain("enemies").get("look", {}) as Dictionary, id), true)
	var mats: Array = PaintedLook.stylize(model, opts)
	for m: BaseMaterial3D in mats:
		if PaintedLook.is_pbr(m) or m.has_meta(PaintedLook.PBR_META):
			continue                            # cartes cuites ou réglé par les données
		m.metallic *= 0.5                       # moins de reflets parasites sur la texture générée
		m.roughness = maxf(m.roughness, 0.7)
	_apply_look(enemy, model, id, mats)
	return mats


## Matière commune des ennemis (direction artistique globale, 2026-12-14, design/art/direction-artistique.md § 7) :
## options de rendu `saturation`, `tint`, `brightness`, `rim`, `rim_tint` lues dans `enemies.json > look` — bloc
## `default`, remplacé clé par clé par `types > <id>`. `enabled` false (ou bloc absent) = aucune option (ancien rendu).
## Les détails chauds (`materials > warm_glow`) sont calculés sur la texture d'origine : ils gardent leur couleur. Pure.
##   look_options({"enabled": true, "default": {"saturation": 0.5}, "types": {"tank": {"saturation": 0.7}}}, "tank")
##     == {"saturation": 0.7}
static func look_options(look: Dictionary, id: String) -> Dictionary:
	if not bool(look.get("enabled", false)):
		return {}
	var out: Dictionary = {}
	for src: Dictionary in [look.get("default", {}), (look.get("types", {}) as Dictionary).get(id, {})]:
		for k: String in src:
			if not k.begins_with("_"):
				out[k] = src[k]
	return out


## Variante d'aspect propre à cet ennemi (audit AAA constat 10, 2026-12-11 ; feedback.json > crowd_variety > looks) :
## teinte désaturée multipliée aux matériaux du modèle (déjà propres à l'ennemi), rugosité, carrure et taille du
## modèle seul (collisions inchangées). Les couleurs de rôle (télégraphes, tirs, feu) ne passent pas par ici.
static func _apply_look(enemy: Node3D, model: Node3D, id: String, mats: Array) -> void:
	if bool(enemy.get("is_elite")):
		return   # l'Élite garde la matière de son type : il se signale par sa taille et son liseré (constat 16)
	var cfg := CrowdVariety.config(GameData.get_domain("feedback"))
	var v := EnemyVariety.look(cfg, enemy.get_instance_id(), id)
	if str(v["name"]) == "" and (v["scale"] as Vector3) == Vector3.ONE:
		return
	var tint: Color = v["tint"]
	var rough := float(v["roughness_add"])
	for m: BaseMaterial3D in mats:
		var c := m.albedo_color
		m.albedo_color = Color(c.r * tint.r, c.g * tint.g, c.b * tint.b, c.a)
		m.roughness = clampf(m.roughness + rough, 0.0, 1.0)
	model.scale *= v["scale"] as Vector3
	enemy.set_meta(&"look", str(v["name"]))


static func _part(parent: Node3D, mesh: Mesh, mat: Material, pos: Vector3, rot_deg := Vector3.ZERO, scale := Vector3.ONE) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	mi.position = pos
	mi.rotation_degrees = rot_deg
	mi.scale = scale
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	parent.add_child(mi)
	return mi


static func _cone(r: float, h: float) -> CylinderMesh:
	var m := CylinderMesh.new()
	m.top_radius = 0.0
	m.bottom_radius = r
	m.height = h
	m.radial_segments = 8
	return m


static func _box(size: Vector3) -> BoxMesh:
	var m := BoxMesh.new()
	m.size = size
	return m


static func _faucheur(body: Node3D, mat: Material, accent: Material) -> void:
	var torso := body.get_node("Mesh") as Node3D
	torso.rotation_degrees.x = -16.0      # voûté, penché vers l'avant (−Z)
	torso.position.z -= 0.08
	for side in [-1.0, 1.0]:
		var blade := PrismMesh.new()
		blade.size = Vector3(0.12, 0.9, 0.05)
		_part(body, blade, accent, Vector3(0.5 * side, 0.85, -0.45), Vector3(-75, 0, 8 * side))
		_part(body, _box(Vector3(0.18, 0.5, 0.18)), mat, Vector3(0.42 * side, 1.05, -0.2), Vector3(-40, 0, 12 * side))
	for i in 3:
		_part(body, _cone(0.09, 0.32), accent, Vector3(0.0, 1.25 - i * 0.22, 0.38), Vector3(70, 0, 0))


static func _tireur(body: Node3D, mat: Material, accent: Material) -> void:
	var tank := body.get_node("Mesh") as Node3D
	tank.scale = Vector3(1.3, 0.85, 1.3)
	var ring := TorusMesh.new()
	ring.inner_radius = 0.12
	ring.outer_radius = 0.2
	_part(body, ring, accent, Vector3(0, 0.85, -0.66), Vector3(90, 0, 0))
	for i in 4:
		var a := TAU * i / 4.0 + PI / 4.0
		_part(body, _box(Vector3(0.1, 0.35, 0.1)), accent, Vector3(cos(a) * 0.38, 0.12, sin(a) * 0.38), Vector3(0, 0, 0))
	_part(body, _box(Vector3(0.9, 0.08, 0.9)), accent, Vector3(0, 0.75, 0), Vector3(0, 45, 0))


static func _tank(body: Node3D, mat: Material, accent: Material) -> void:
	for side in [-1.0, 1.0]:
		_part(body, _box(Vector3(0.45, 0.35, 0.7)), accent, Vector3(0.78 * side, 1.65, 0.0), Vector3(0, 0, -12 * side))
	_part(body, _box(Vector3(0.62, 0.42, 0.6)), mat, Vector3(0, 1.98, -0.05))
	_part(body, _box(Vector3(0.66, 0.1, 0.2)), accent, Vector3(0, 1.98, -0.36))   # visière
	var shield := body.get_node_or_null("Shield") as Node3D
	if shield:
		_part(body, _box(Vector3(1.9, 0.12, 0.22)), accent, shield.position + Vector3(0, 0.78, 0))
		_part(body, _box(Vector3(1.9, 0.12, 0.22)), accent, shield.position + Vector3(0, -0.78, 0))
		for x in [-0.7, 0.0, 0.7]:
			var s := SphereMesh.new()
			s.radius = 0.07
			s.height = 0.14
			_part(body, s, accent, shield.position + Vector3(x, 0.0, -0.12))


static func _petard(body: Node3D, mat: Material, accent: Material) -> void:
	var band := TorusMesh.new()
	band.inner_radius = 0.38
	band.outer_radius = 0.47
	_part(body, band, accent, Vector3(0, 0.45, 0))
	for side in [-1.0, 1.0]:
		_part(body, _box(Vector3(0.12, 0.22, 0.16)), accent, Vector3(0.2 * side, 0.08, 0.0))


## Soigneur : la silhouette la plus haute et la plus fine (≈ 2,7 m avec le bâton), lisible de loin par la verticale
## du bâton et le point lumineux de la lanterne, au-dessus de la mêlée.
static func _soigneur(body: Node3D, mat: Material, accent: Material) -> void:
	var head := SphereMesh.new()
	head.radius = 0.17
	head.height = 0.34
	_part(body, head, mat, Vector3(0, 1.66, 0))
	_part(body, _cone(0.23, 0.42), accent, Vector3(0, 1.86, 0.03), Vector3(-8, 0, 0))   # capuche pointue
	_part(body, _box(Vector3(0.62, 0.08, 0.26)), accent, Vector3(0, 1.43, 0))           # mantelet
	for side in [-1.0, 1.0]:
		_part(body, _box(Vector3(0.09, 0.62, 0.09)), mat, Vector3(0.27 * side, 1.12, -0.04), Vector3(-10, 0, 6 * side))
	var staff := CylinderMesh.new()
	staff.top_radius = 0.03
	staff.bottom_radius = 0.04
	staff.height = 2.4
	staff.radial_segments = 6
	_part(body, staff, accent, Vector3(0.46, 1.2, -0.18))
	_part(body, _box(Vector3(0.26, 0.05, 0.05)), accent, Vector3(0.46, 2.38, -0.18))     # traverse du porte-lanterne
	var lamp := SphereMesh.new()
	lamp.radius = 0.13
	lamp.height = 0.26
	var lantern := _part(body, lamp, mat, Vector3(0.46, 2.58, -0.18))
	lantern.name = "Lantern"
	lantern.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	for i in 4:
		var a := TAU * i / 4.0 + PI / 4.0
		_part(body, _box(Vector3(0.025, 0.34, 0.025)), accent, Vector3(0.46 + cos(a) * 0.15, 2.58, -0.18 + sin(a) * 0.15))
	_part(body, _cone(0.1, 0.12), accent, Vector3(0.46, 2.8, -0.18))                   # chapeau de la cage
