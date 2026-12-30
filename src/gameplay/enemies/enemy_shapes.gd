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
##   Volant (piqueur ailé, 2026-12-17) : corps compact couché, bec et cornes en arrière, très grandes ailes de cuir
##   sombre tendues sur des baleines de cuivre noirci (« WingL » / « WingR », battues par volant.gd), queue à
##   dard, serres pendantes. Procédural seulement (pas de GLB).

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
const PartsCorpse := preload("res://src/gameplay/enemies/parts_corpse.gd")
const Animator := preload("res://src/gameplay/enemies/enemy_animator.gd")
const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const EnemyVariety := preload("res://src/vfx/enemy_variety.gd")
## Scènes des modèles gardées en mémoire (audit du 2026-11-13) : sans référence, Godot libère le GLB dès qu'il est
## instancié et le relit à chaque apparition (2 à 11 ms par ennemi, une vague en fait apparaître plusieurs à la fois).
static var _scenes := {}
## Cuir des ailes du Volant : au creux de la membrane et le long des baleines.
const WING_DARK := Color(0.075, 0.05, 0.055)
const WING_EDGE := Color(0.16, 0.085, 0.07)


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
			_fall_in_parts(enemy)
		"volant":
			_volant(body, body_mat, accent)
			_fall_in_parts(enemy)
	return []


## Sans squelette, la mort rend les pièces à la physique (parts_corpse.gd) ; étiquette `corpse_part` = pièce séparée.
static func _fall_in_parts(enemy: Node3D) -> void:
	var corpse := PartsCorpse.new()
	enemy.add_child(corpse)
	corpse.setup(enemy)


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


## Range `node` (et ses maillages) dans la pièce `part` de la dépouille (parts_corpse.gd).
static func _tag(node: Node3D, part: String) -> void:
	node.set_meta(PartsCorpse.TAG, part)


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
	_tag(_part(body, head, mat, Vector3(0, 1.66, 0)), "tete")
	_tag(_part(body, _cone(0.23, 0.42), accent, Vector3(0, 1.86, 0.03), Vector3(-8, 0, 0)), "tete")   # capuche pointue
	_part(body, _box(Vector3(0.62, 0.08, 0.26)), accent, Vector3(0, 1.43, 0))           # mantelet
	for side in [-1.0, 1.0]:
		_tag(_part(body, _box(Vector3(0.09, 0.62, 0.09)), mat, Vector3(0.27 * side, 1.12, -0.04), Vector3(-10, 0, 6 * side)),
				"bras_g" if side < 0.0 else "bras_d")
	var staff := CylinderMesh.new()
	staff.top_radius = 0.03
	staff.bottom_radius = 0.04
	staff.height = 2.4
	staff.radial_segments = 6
	_tag(_part(body, staff, accent, Vector3(0.46, 1.2, -0.18)), "baton")
	_tag(_part(body, _box(Vector3(0.26, 0.05, 0.05)), accent, Vector3(0.46, 2.38, -0.18)), "baton")     # traverse du porte-lanterne
	var lamp := SphereMesh.new()
	lamp.radius = 0.13
	lamp.height = 0.26
	var lantern := _part(body, lamp, mat, Vector3(0.46, 2.58, -0.18))
	lantern.name = "Lantern"
	_tag(lantern, "baton")
	lantern.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	for i in 4:
		var a := TAU * i / 4.0 + PI / 4.0
		_tag(_part(body, _box(Vector3(0.025, 0.34, 0.025)), accent, Vector3(0.46 + cos(a) * 0.15, 2.58, -0.18 + sin(a) * 0.15)), "baton")
	_tag(_part(body, _cone(0.1, 0.12), accent, Vector3(0.46, 2.8, -0.18)), "baton")                   # chapeau de la cage


## Volant : la seule silhouette horizontale et large (≈ 3,3 m d'envergure pour un corps de 0,8 m), lisible de loin par
## ses ailes en éventail ; matières sombres (fer, cuir, cuivre noirci), seuls les yeux et les veines des ailes
## rougeoient (rouge = corps à corps : il attaque en piqué). Les pièces vivent sous « Frame » (cabrage et piqué).
static func _volant(body: Node3D, mat: Material, accent: Material) -> void:
	var frame := Node3D.new()
	frame.name = "Frame"
	body.add_child(frame)
	var c := 0.45   # hauteur du centre du corps (même valeur que enemies.json > volant > center_offset)
	var copper := StandardMaterial3D.new()
	copper.albedo_color = Color(0.34, 0.2, 0.12)
	copper.metallic = 0.75
	copper.roughness = 0.42
	PaintedLook.stylize_material(copper, {"outline": 0.012, "rim": 0.3})
	var bone := StandardMaterial3D.new()
	bone.albedo_color = Color(0.2, 0.16, 0.13)   # corne sombre : aucune pièce pâle (Soigneur jugé « figurine grise »)
	bone.metallic = 0.2
	bone.roughness = 0.45
	PaintedLook.stylize_material(bone, {"outline": 0.01, "rim": 0.25})
	var eye_mat := StandardMaterial3D.new()
	eye_mat.albedo_color = Color(0.9, 0.25, 0.12)
	eye_mat.emission_enabled = true
	eye_mat.emission = Color("#E0331F")
	eye_mat.emission_energy_multiplier = 1.0
	eye_mat.set_meta(PartsCorpse.LIGHT, true)
	# Carapace : plaques de fer sur le dos, quille ventrale, col
	_part(frame, _box(Vector3(0.42, 0.1, 0.62)), accent, Vector3(0, c + 0.2, 0.02), Vector3(-6, 0, 0))
	_part(frame, _box(Vector3(0.3, 0.08, 0.36)), accent, Vector3(0, c + 0.17, 0.38), Vector3(10, 0, 0))
	_part(frame, _box(Vector3(0.16, 0.14, 0.6)), copper, Vector3(0, c - 0.2, -0.02), Vector3(6, 0, 0))
	var neck := SphereMesh.new()
	neck.radius = 0.16
	neck.height = 0.3
	_part(frame, neck, mat, Vector3(0, c + 0.06, -0.42), Vector3(0, 0, 0), Vector3(1.0, 0.9, 1.3))
	# Tête : crâne, bec long et crochu, mâchoire, cornes rejetées en arrière, yeux braise
	var skull := SphereMesh.new()
	skull.radius = 0.15
	skull.height = 0.28
	_part(frame, skull, mat, Vector3(0, c + 0.14, -0.62), Vector3(0, 0, 0), Vector3(0.95, 0.85, 1.15))
	_part(frame, _box(Vector3(0.2, 0.05, 0.26)), accent, Vector3(0, c + 0.24, -0.62), Vector3(-8, 0, 0))
	_part(frame, _cone(0.075, 0.46), bone, Vector3(0, c + 0.1, -0.92), Vector3(-96, 0, 0))
	_part(frame, _cone(0.05, 0.26), bone, Vector3(0, c + 0.02, -0.8), Vector3(-80, 0, 0))
	for side in [-1.0, 1.0]:
		_part(frame, _cone(0.045, 0.42), bone, Vector3(0.08 * side, c + 0.3, -0.52), Vector3(62, 0, -14 * side))
		_part(frame, _cone(0.03, 0.24), bone, Vector3(0.13 * side, c + 0.22, -0.5), Vector3(70, 0, -40 * side))
		var e := SphereMesh.new()
		e.radius = 0.035
		e.height = 0.07
		var eye := _part(frame, e, eye_mat, Vector3(0.085 * side, c + 0.17, -0.74))
		eye.name = "EyeL" if side < 0.0 else "EyeR"
		eye.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# Crête dorsale
	for i in 4:
		_part(frame, _cone(0.045, 0.2 - i * 0.025), bone, Vector3(0, c + 0.26, -0.2 + i * 0.16), Vector3(48, 0, 0))
	# Queue articulée à dard
	var tail := Node3D.new()
	tail.name = "Tail"
	_tag(tail, "queue")
	tail.position = Vector3(0, c - 0.02, 0.42)
	frame.add_child(tail)
	for i in 3:
		var w := 0.16 - i * 0.04
		_part(tail, _box(Vector3(w, w * 0.8, 0.3)), accent if i % 2 == 0 else mat, Vector3(0, -0.05 - i * 0.07, 0.12 + i * 0.27),
				Vector3(14 + i * 6, 0, 0))
	var barb := PrismMesh.new()
	barb.size = Vector3(0.26, 0.3, 0.05)
	_part(tail, barb, copper, Vector3(0, -0.28, 0.98), Vector3(-80, 0, 0))
	# Serres pendantes : elles disent où il est au-dessus du sol
	for side in [-1.0, 1.0]:
		var thigh := CylinderMesh.new()
		thigh.top_radius = 0.05
		thigh.bottom_radius = 0.03
		thigh.height = 0.36
		thigh.radial_segments = 6
		_part(frame, thigh, mat, Vector3(0.13 * side, c - 0.3, 0.12), Vector3(18, 0, 6 * side))
		for k in 3:
			_part(frame, _cone(0.024, 0.16), bone, Vector3(0.13 * side + (k - 1) * 0.035, c - 0.5, 0.06 - (k % 2) * 0.03),
					Vector3(-130, (k - 1) * 20.0, 0))
	# Ailes : baleines de cuivre et membrane de cuir en éventail (veines rouges allumées pendant la préparation)
	var membrane := StandardMaterial3D.new()
	membrane.vertex_color_use_as_albedo = true
	membrane.set_meta(PartsCorpse.MEAN, WING_DARK.lerp(WING_EDGE, 0.5))
	membrane.albedo_color = Color(1, 1, 1)
	membrane.cull_mode = BaseMaterial3D.CULL_DISABLED
	membrane.roughness = 0.85
	membrane.emission_enabled = true
	membrane.emission = Color("#E0331F")
	membrane.emission_energy_multiplier = 0.0
	membrane.emission_texture = _vein_texture()
	membrane.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY   # seules les veines rougeoient (ADD remplit l'aile)
	membrane.albedo_texture = _vein_texture(true)   # veines plus sombres dans le cuir : une matière, pas un aplat
	PaintedLook.stylize_material(membrane, {"outline": 0.0, "rim": 0.35, "rim_tint": 0.3})
	membrane.cull_mode = BaseMaterial3D.CULL_DISABLED
	for side in [-1.0, 1.0]:
		var pivot := Node3D.new()
		pivot.name = "WingL" if side < 0.0 else "WingR"
		_tag(pivot, "aile_g" if side < 0.0 else "aile_d")
		pivot.position = Vector3(0.2 * side, c + 0.12, -0.12)
		frame.add_child(pivot)
		# Aile de gargouille : bras levé vers l'extérieur, doigts en éventail vers le bas, membrane presque verticale
		# (légèrement rejetée en arrière) : de face comme de trois quarts, la caméra de jeu la voit à plat, jamais par
		# la tranche (v1 : membranes horizontales invisibles depuis la caméra)
		var elbow := Vector3(0.5 * side, 0.36, 0.04)
		var wrist := Vector3(1.0 * side, 0.58, 0.1)
		var tips: Array[Vector3] = [Vector3(1.78 * side, 0.22, 0.16), Vector3(1.56 * side, -0.38, 0.22),
				Vector3(1.06 * side, -0.72, 0.26)]
		var root_back := Vector3(0.12 * side, -0.34, 0.16)
		_strut(pivot, Vector3.ZERO, elbow, 0.05, copper)
		_strut(pivot, elbow, wrist, 0.04, copper)
		for t: Vector3 in tips:
			_strut(pivot, wrist, t, 0.022, copper)
		_part(pivot, _cone(0.04, 0.22), bone, wrist + Vector3(0.05 * side, 0.08, -0.06), Vector3(-30, 0, -50 * side))
		var mi := MeshInstance3D.new()
		mi.name = "Membrane"
		mi.mesh = _membrane_mesh(side, [Vector3.ZERO, elbow, wrist] + tips + [root_back])
		mi.material_override = membrane
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_DOUBLE_SIDED
		pivot.add_child(mi)


## Baleine d'aile : cylindre fin de `a` à `b` (repère du parent).
static func _strut(parent: Node3D, a: Vector3, b: Vector3, r: float, mat: Material) -> MeshInstance3D:
	var cyl := CylinderMesh.new()
	cyl.top_radius = r * 0.7
	cyl.bottom_radius = r
	cyl.height = maxf(a.distance_to(b), 0.01)
	cyl.radial_segments = 6
	var mi := _part(parent, cyl, mat, (a + b) * 0.5)
	var y := (b - a).normalized()
	var x := y.cross(Vector3.FORWARD if absf(y.z) < 0.9 else Vector3.UP).normalized()
	var z := x.cross(y).normalized()
	mi.basis = Basis(x, y, z)
	return mi


## Membrane d'aile : éventail autour d'un point intérieur, bord de fuite festonné (creux entre les baleines),
## plus sombre au centre qu'aux bords. `pts` = épaule, coude, poignet, 3 bouts de doigts, attache arrière.
static func _membrane_mesh(side: float, pts: Array) -> ArrayMesh:
	var ring: Array[Vector3] = []
	for i in pts.size():
		ring.append(pts[i])
		# Festons entre deux bouts de doigts et entre le dernier et l'attache : creusés vers l'intérieur
		if i >= 3 and i < pts.size() - 1:
			var a: Vector3 = pts[i]
			var b: Vector3 = pts[i + 1]
			var mid := (a + b) * 0.5
			ring.append(mid.lerp(pts[2], 0.28))
	var center := Vector3(0.86 * side, 0.02, 0.16)
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var dark := WING_DARK
	var edge := WING_EDGE
	for i in ring.size():
		var a := ring[i]
		var b := ring[(i + 1) % ring.size()]
		for p: Vector3 in [center, a, b]:
			st.set_color(dark if p == center else edge)
			st.set_normal(Vector3.UP)
			st.set_uv(Vector2(0.5 + p.x * 0.3 * side, 0.5 - p.y * 0.6))
			st.add_vertex(p)
	return st.commit()


## Veines des ailes : bandes claires sur fond noir, servies d'émission (la membrane ne rougeoie que par elles) ;
## `as_albedo` : la même figure en creux (cuir clair, veines sombres) multipliée à la couleur de la membrane.
static var _veins := {}
static func _vein_texture(as_albedo := false) -> Texture2D:
	if _veins.has(as_albedo):
		return _veins[as_albedo]
	var img := Image.create(64, 64, false, Image.FORMAT_RGB8)
	for y in 64:
		for x in 64:
			var v := 0.0
			for k in 4:
				var cx := 8.0 + k * 15.0 + sin(float(y) * 0.21 + k) * 3.0
				v = maxf(v, clampf(1.0 - absf(float(x) - cx) / 1.6, 0.0, 1.0))
			var grain := 0.06 * sin(float(x) * 1.7 + float(y) * 0.9) * sin(float(y) * 2.3)
			var c := 1.0 - 0.45 * v + grain if as_albedo else v
			img.set_pixel(x, y, Color(c, c, c))
	_veins[as_albedo] = ImageTexture.create_from_image(img)
	return _veins[as_albedo]
