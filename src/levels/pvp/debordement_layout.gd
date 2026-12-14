extends Node3D
## Géométrie du Débordement (GDD multijoueur-pvp.md D2 R1) posée sur la cour de La Fonderie agrandie : mur central bas
## (on voit l'autre moitié par-dessus, on ne le saute pas), fosse du boss commun au centre, Brèches (passages fermés hors
## des fenêtres d'invasion) et deux Foreuses. Données : `arena_debordement.json > layout`.
##
## Calques : mur et Brèches fermées sur le calque 1 (décor : héros et monstres bloqués, couvert des zones d'effet).
## Une Brèche OUVERTE passe sur le calque 32 (`ENEMY_ONLY_LAYER`), que seuls les monstres du Débordement voient
## (`DebordementDirector` l'ajoute à leur masque) : les héros passent, les monstres restent dans leur moitié.
##
## Exemple : var l := DebordementLayout.new(); arena.add_child(l); l.build(layout, deb, 30.0, mats)
##           l.set_breaches(true)   # toutes les Brèches s'ouvrent

const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const ForeuseScript := preload("res://src/gameplay/pvp/foreuse.gd")

## Calque des Brèches ouvertes : bloque seulement les monstres (bit 6).
const ENEMY_ONLY_LAYER := Rules.ENEMY_ONLY_LAYER

## Foreuses par équipe.
var foreuses := {}
## Passages des Brèches (corps de collision).
var barriers: Array[StaticBody3D] = []
## Centres des passages, au sol (pour l'interface et les bots).
var breach_points: Array[Vector3] = []
var is_open := false

var _curtains: Array[MeshInstance3D] = []
## Herses des Brèches : elles s'enfoncent dans le sol à l'ouverture et remontent à la fermeture.
var _grates: Array[Node3D] = []
var _lights: Array[OmniLight3D] = []
var _grate_drop := 2.6
var _open_k := 0.0
var _bar_mat: Material
var _tip_mat: StandardMaterial3D
var _curtain_mat: StandardMaterial3D
var _frame_mat: Material
var _layout: Dictionary = {}
var _warn := false
var _pulse := 0.0


## Construit le mur, la fosse, les Brèches (fermées) et les Foreuses. `mats` : {"steel", "rust"} (matières du décor de la
## Fonderie, ou null pour des matières neutres).
func build(layout: Dictionary, deb: Dictionary, half: float, mats: Dictionary = {}) -> void:
	_layout = layout
	name = "DebordementLayout"
	var steel: Material = mats.get("steel")
	var rust: Material = mats.get("rust")
	var color := Color(str(layout.get("breach_color", "#e8f6ff")))
	_curtain_mat = StandardMaterial3D.new()
	_curtain_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_curtain_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_curtain_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	_curtain_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_curtain_mat.albedo_texture = _haze_texture()
	_curtain_mat.albedo_color = Color(color, 0.22)
	_bar_mat = rust if rust != null else StandardMaterial3D.new()
	_tip_mat = StandardMaterial3D.new()
	_tip_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_tip_mat.albedo_color = color
	_tip_mat.emission_enabled = true
	_tip_mat.emission = color
	_tip_mat.emission_energy_multiplier = 0.7
	# Socles et chapiteaux : l'acier peint du décor (la lumière des Brèches ne passe que par les filets, _tip_mat)
	_frame_mat = steel if steel != null else StandardMaterial3D.new()
	var pit := float(layout.get("pit_radius", 8.0))
	var gap := float(layout.get("gap_width", 4.0))
	# Mur droit sur x = 0, de la fosse au muret, coupé aux Brèches
	var cuts: Array[float] = []
	for z: Variant in layout.get("gaps_z", []):
		cuts.append(float(z))
	for dir: float in [1.0, -1.0]:
		var start := pit * dir
		var stops: Array[float] = []
		for c in cuts:
			if signf(c) == dir:
				stops.append(c)
		stops.sort_custom(func(a: float, b: float) -> bool: return absf(a) < absf(b))
		var z0 := start
		for c in stops:
			_wall(Vector2(0.0, z0), Vector2(0.0, c - dir * gap * 0.5), steel, rust)
			_barrier(Vector3(0.0, 0.0, c), gap, 0.0)
			z0 = c + dir * gap * 0.5
		_wall(Vector2(0.0, z0), Vector2(0.0, (half + 1.0) * dir), steel, rust)
	# Fosse : anneau de pans, ouvert face à chaque moitié (angle π côté rouge, 0 côté bleu)
	var n := int(layout.get("ring_segments", 28))
	var pit_gap := float(layout.get("pit_gap_width", 4.0))
	var open_half := asin(clampf(pit_gap * 0.5 / pit, 0.0, 1.0))
	var span := 0.0
	for i in n:
		var a0 := TAU * float(i) / float(n)
		var a1 := TAU * float(i + 1) / float(n)
		var mid := (a0 + a1) * 0.5
		if _angle_near(mid, 0.0, open_half) or _angle_near(mid, PI, open_half):
			span = maxf(span, minf(absf(wrapf(mid, -PI, PI)), absf(wrapf(mid - PI, -PI, PI))) + PI / float(n))
			continue
		_wall(Vector2(cos(a0), sin(a0)) * pit, Vector2(cos(a1), sin(a1)) * pit, steel, rust, true)
	for team: String in Rules.TEAMS:
		_barrier(Vector3(pit * cos(span) * Rules.side(team), 0.0, 0.0), 2.0 * pit * sin(span) + 0.3, 0.0)
	# Braseros de la fosse (feux de forge de la Fonderie) aux quatre diagonales, hors des passages
	var decor: Node = mats.get("decor")
	if decor != null and decor.has_method("_forge"):
		var fcfg: Dictionary = decor.call("_forge_cfg")
		if not fcfg.is_empty():
			var fires := Node3D.new()
			fires.name = "BraserosFosse"
			add_child(fires)
			for k in 4:
				var ang := TAU * (float(k) + 0.5) / 4.0
				var foot := Vector3(cos(ang), 0.0, sin(ang)) * (pit + 1.4)
				decor.call("_forge", fires, foot, fcfg)
				var sb := StaticBody3D.new()
				sb.collision_layer = 1
				sb.collision_mask = 0
				var cs := CollisionShape3D.new()
				var cyl := CylinderShape3D.new()
				cyl.radius = 0.75
				cyl.height = 2.0
				cs.shape = cyl
				cs.position.y = 1.0
				sb.add_child(cs)
				fires.add_child(sb)
				sb.position = foot
			decor.set_process(not Engine.is_editor_hint())
	# Foreuses
	for team: String in Rules.TEAMS:
		var f := StaticBody3D.new()
		f.set_script(ForeuseScript)
		add_child(f)
		f.call("setup", team, layout, deb, steel, rust)
		f.position = Rules.foreuse_pos(team, layout)
		foreuses[team] = f
	set_breaches(false)


## Ouvre (héros libres de passer) ou ferme toutes les Brèches. `warn` : annonce (rideau qui pulse) avant l'ouverture.
func set_breaches(open: bool, warn := false) -> void:
	is_open = open
	_warn = warn and not open
	for b in barriers:
		b.collision_layer = ENEMY_ONLY_LAYER if open else 1
	for c in _curtains:
		c.visible = not open
	_tip_mat.emission_energy_multiplier = 1.6 if open else 0.7
	_apply_grates(0.0)


func _process(delta: float) -> void:
	# Herses : descente lourde à l'ouverture (≈ 1 s), remontée à la fermeture
	_open_k = move_toward(_open_k, 1.0 if is_open else 0.0, delta * 1.1)
	_apply_grates(delta)
	if _warn:
		_pulse += delta * 6.0
		var k := 0.5 + 0.5 * sin(_pulse)
		_curtain_mat.albedo_color.a = 0.22 + 0.25 * k
		_tip_mat.emission_energy_multiplier = 0.7 + 3.0 * k
	elif not is_open:
		_curtain_mat.albedo_color.a = 0.22


func _apply_grates(_delta: float) -> void:
	var e := ease(_open_k, 2.2)
	var shake := 0.03 * sin(_pulse * 7.0) if _warn else 0.0
	for g in _grates:
		g.position.y = -_grate_drop * e + shake
	for l in _lights:
		l.light_energy = (0.5 + 1.5 * _open_k) * (1.6 if _warn else 1.0)


## Brume de la Brèche : bandes verticales douces qui s'effacent vers le haut (texture générée une fois).
static var _haze: ImageTexture


static func _haze_texture() -> ImageTexture:
	if _haze != null:
		return _haze
	var img := Image.create(64, 64, false, Image.FORMAT_RGBA8)
	for y in 64:
		var v := float(y) / 63.0   # 0 en haut
		for x in 64:
			var bands := 0.55 + 0.45 * cos(float(x) / 64.0 * TAU * 8.0)
			img.set_pixel(x, y, Color(1, 1, 1, bands * pow(v, 1.6)))
	_haze = ImageTexture.create_from_image(img)
	return _haze


static func _angle_near(a: float, target: float, tol: float) -> bool:
	return absf(wrapf(a - target, -PI, PI)) <= tol


## Pan de mur entre deux points au sol : collision haute (on ne le saute pas), grille visible basse.
func _wall(a: Vector2, b: Vector2, steel: Material, rust: Material, heavy := false) -> void:
	var length := a.distance_to(b)
	if length < 0.05:
		return
	var thick := float(_layout.get("wall_thickness", 0.5))
	var col_h := float(_layout.get("collision_height", 6.0))
	var vis_h := float(_layout.get("visible_height", 1.4))
	var body := StaticBody3D.new()
	body.collision_layer = 1
	body.collision_mask = 0
	body.add_to_group("pvp_wall")
	add_child(body)
	var mid := (a + b) * 0.5
	body.position = Vector3(mid.x, 0.0, mid.y)
	body.rotation.y = atan2(-(b - a).y, (b - a).x)
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(length, col_h, thick)
	shape.shape = box
	shape.position.y = col_h * 0.5
	body.add_child(shape)
	# Socle plein bas, deux lisses et des montants : la grille de la Fonderie
	# Parapet de la fosse : plus haut et plus épais, couronné d'une pierre d'appui (l'arène du boss se lit de loin)
	var base_h := 0.85 if heavy else 0.45
	var plinth := MeshInstance3D.new()
	var pm := BoxMesh.new()
	pm.size = Vector3(length + (0.12 if heavy else 0.0), base_h, thick * (1.6 if heavy else 1.0))
	plinth.mesh = pm
	plinth.position.y = base_h * 0.5
	plinth.material_override = steel
	body.add_child(plinth)
	if heavy:
		_part(body, Vector3(length + 0.2, 0.12, thick * 1.9), Vector3(0.0, base_h + 0.06, 0.0), rust)
		return
	for y: float in [vis_h * 0.62, vis_h]:
		var rail := MeshInstance3D.new()
		var rm := BoxMesh.new()
		rm.size = Vector3(length, 0.09, 0.12)
		rail.mesh = rm
		rail.position.y = y
		rail.material_override = rust
		body.add_child(rail)
	var posts := maxi(1, int(length / 1.1))
	for i in posts + 1:
		var post := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = Vector3(0.07, vis_h - 0.45, 0.07)
		post.mesh = bm
		post.position = Vector3(-length * 0.5 + length * float(i) / float(posts), 0.45 + (vis_h - 0.45) * 0.5, 0.0)
		post.material_override = rust
		body.add_child(post)


## Passage de Brèche centré en `center`, de largeur `width` m, orienté le long de z (angle `yaw`).
func _barrier(center: Vector3, width: float, yaw: float) -> void:
	var thick := float(_layout.get("wall_thickness", 0.5))
	var col_h := float(_layout.get("collision_height", 6.0))
	var vis_h := float(_layout.get("visible_height", 1.4))
	var body := StaticBody3D.new()
	body.collision_mask = 0
	body.add_to_group("pvp_breach")
	add_child(body)
	body.position = center
	body.rotation.y = yaw + PI * 0.5
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(width, col_h, thick)
	shape.shape = box
	shape.position.y = col_h * 0.5
	body.add_child(shape)
	var curtain := MeshInstance3D.new()
	var qm := QuadMesh.new()
	qm.size = Vector2(width, vis_h + 1.0)
	curtain.mesh = qm
	curtain.position.y = (vis_h + 1.0) * 0.5
	curtain.material_override = _curtain_mat
	curtain.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	body.add_child(curtain)
	_curtains.append(curtain)
	# Herse de fer : barreaux, deux traverses et pointes lumineuses (couleur des Brèches)
	var gate_h := vis_h + 1.1
	_grate_drop = gate_h + 0.2
	var grate := Node3D.new()
	body.add_child(grate)
	var bars := maxi(3, int(width / 0.34))
	for i in bars + 1:
		var x := -width * 0.5 + 0.12 + (width - 0.24) * float(i) / float(bars)
		_part(grate, Vector3(0.12, gate_h, 0.12), Vector3(x, gate_h * 0.5, 0.0), _bar_mat)
		var spike := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.0
		cm.bottom_radius = 0.1
		cm.height = 0.3
		cm.radial_segments = 4
		spike.mesh = cm
		spike.position = Vector3(x, gate_h + 0.15, 0.0)
		spike.material_override = _bar_mat
		grate.add_child(spike)
	for y: float in [gate_h * 0.3, gate_h * 0.78]:
		_part(grate, Vector3(width - 0.1, 0.16, 0.18), Vector3(0.0, y, 0.0), _bar_mat)
	# Filet lumineux au pied de la herse : la seule touche claire, qui pulse à l'annonce
	_part(grate, Vector3(width - 0.2, 0.05, 0.2), Vector3(0.0, 0.06, 0.0), _tip_mat)
	_grates.append(grate)
	# Montants : socle, fût et chapiteau d'acier, filet lumineux de chaque côté ; linteau qui encadre le passage
	var post_h := vis_h + 1.6
	for side_s: float in [-1.0, 1.0]:
		var px := side_s * (width * 0.5 + 0.28)
		_part(body, Vector3(0.75, 0.4, 0.95), Vector3(px, 0.2, 0.0), _frame_mat)
		_part(body, Vector3(0.48, post_h, 0.7), Vector3(px, post_h * 0.5, 0.0), _bar_mat)
		_part(body, Vector3(0.66, 0.26, 0.86), Vector3(px, post_h + 0.13, 0.0), _frame_mat)
		for face: float in [-1.0, 1.0]:
			_part(body, Vector3(0.05, post_h - 1.2, 0.02), Vector3(px - side_s * 0.12, 0.45 + (post_h - 1.2) * 0.5, face * 0.36), _tip_mat)
	_part(body, Vector3(width + 1.1, 0.3, 0.55), Vector3(0.0, post_h + 0.1, 0.0), _bar_mat)
	var light := OmniLight3D.new()
	light.light_color = Color(str(_layout.get("breach_color", "#e8f6ff")))
	light.omni_range = 5.5
	light.light_energy = 0.5
	light.shadow_enabled = false
	light.position = Vector3(0.0, post_h - 0.2, 0.0)
	body.add_child(light)
	_lights.append(light)
	barriers.append(body)
	breach_points.append(center)


func _part(parent: Node3D, size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = size
	mi.mesh = bm
	mi.position = pos
	mi.material_override = mat
	parent.add_child(mi)
	return mi
