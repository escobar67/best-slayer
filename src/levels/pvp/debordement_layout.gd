extends Node3D
## Géométrie du Débordement (GDD multijoueur-pvp.md D2 R1) posée sur la cour de La Fonderie agrandie : mur central bas
## (on voit l'autre moitié par-dessus, on ne le saute pas), fosse du boss commun au centre, Brèches (passages fermés hors
## des fenêtres d'invasion) et deux Fanaux. Données : `arena_debordement.json > layout`.
##
## Calques : mur et Brèches fermées sur le calque 1 (décor : héros et monstres bloqués, couvert des zones d'effet).
## Une Brèche OUVERTE passe sur le calque 32 (`ENEMY_ONLY_LAYER`), que seuls les monstres du Débordement voient
## (`DebordementDirector` l'ajoute à leur masque) : les héros passent, les monstres restent dans leur moitié.
##
## Exemple : var l := DebordementLayout.new(); arena.add_child(l); l.build(layout, deb, 30.0, mats)
##           l.set_breaches(true)   # toutes les Brèches s'ouvrent

const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const FanalScript := preload("res://src/gameplay/pvp/fanal.gd")
const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")
const Ramparts := preload("res://src/levels/pvp/debordement_ramparts.gd")

## Calque des Brèches ouvertes : bloque seulement les monstres (bit 6).
const ENEMY_ONLY_LAYER := Rules.ENEMY_ONLY_LAYER

## Fanaux par équipe.
var fanaux := {}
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
var _stone_mat: Material
var _glow := {}
var _curtain_alpha := 0.12
## Plaques d'équipe posées : {"node", "team" (équipe montrée), "size"}. Refaites par `set_team_view`.
var _emblem_slots: Array[Dictionary] = []
## Équipe du joueur de ce poste telle que les plaques la montrent (« » : pas encore posée).
var view_team := ""
var _layout: Dictionary = {}
var _warn := false
var _pulse := 0.0


## Construit le mur, la fosse, les Brèches (fermées) et les Fanaux. `mats` : {"steel", "rust"} (matières du décor de la
## Fonderie, ou null pour des matières neutres).
func build(layout: Dictionary, deb: Dictionary, half: float, mats: Dictionary = {}) -> void:
	_layout = layout
	name = "DebordementLayout"
	# Matières du mobilier (lot 4) : textures CC0 désaturées, plus d'aplats (`layout.materials`)
	var mcfg: Dictionary = layout.get("materials", {})
	var steel: Material = PvpFurniture.material("plaque", mcfg)
	var rust: Material = PvpFurniture.material("fer", mcfg)
	_stone_mat = PvpFurniture.material("pierre", mcfg)
	var color := Color(str(layout.get("breach_color", "#9DB2C6")))
	_glow = layout.get("breach_glow", {})
	_curtain_alpha = float(layout.get("curtain_alpha", 0.12))
	_curtain_mat = StandardMaterial3D.new()
	_curtain_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_curtain_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_curtain_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	_curtain_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_curtain_mat.albedo_texture = _haze_texture()
	_curtain_mat.albedo_color = Color(color, _curtain_alpha)
	_bar_mat = rust
	# Filets des Brèches : acier sombre qui luit (ombré, jamais un trait blanc pur ; énergie `breach_glow`)
	_tip_mat = StandardMaterial3D.new()
	_tip_mat.albedo_color = color.darkened(0.7)
	_tip_mat.roughness = 0.6
	_tip_mat.metallic = 0.4
	_tip_mat.emission_enabled = true
	_tip_mat.emission = color
	_tip_mat.emission_energy_multiplier = float(_glow.get("closed", 0.45))
	# Socles et chapiteaux : l'acier peint du décor (la lumière des Brèches ne passe que par les filets, _tip_mat)
	_frame_mat = steel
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
		# Pile de pierre coiffée de fer à un joint sur `pit_pier_every` : le parapet se lit en volume, plus en anneau plat
		if i % maxi(1, int(layout.get("pit_pier_every", 3))) == 0:
			_pier(Vector2(cos(a0), sin(a0)) * pit, a0, steel)
	for team: String in Rules.TEAMS:
		_barrier(Vector3(pit * cos(span) * Rules.side(team), 0.0, 0.0), 2.0 * pit * sin(span) + 0.3, 0.0)
	# Braseros de la fosse (feux de forge de la Fonderie) aux quatre diagonales, hors des passages
	var decor: Node = mats.get("decor")
	if decor != null and decor.has_method("_forge"):
		var fcfg: Dictionary = (decor.call("_forge_cfg") as Dictionary).duplicate(true)
		# Flammes de la fosse moins poussées que celles du bord : vues de près, leur cœur brûlait au blanc (`pit_fire`)
		fcfg.merge(layout.get("pit_fire", {}) as Dictionary, true)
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
	# Fanaux
	for team: String in Rules.TEAMS:
		var f := StaticBody3D.new()
		f.set_script(FanalScript)
		add_child(f)
		f.call("setup", team, layout, deb, steel, rust)
		f.position = Rules.fanal_pos(team, layout)
		fanaux[team] = f
		_standards(team, f.position)
	_centre_line(half)
	# Remparts : contreforts, corbeaux et bannières de chaque moitié (sur le décor de la Fonderie seulement)
	if decor != null:
		var rcfg: Dictionary = _layout.get("ramparts", {})
		var slots := Ramparts.build(self, half, int(decor.get("bays")), decor.get("stone"), rcfg)
		_rampart_banners(slots, float(rcfg.get("banner_size", 1.3)))
	set_team_view(Rules.TEAMS[0], Color("#BCD0E6"), Color("#E8A25A"))
	set_breaches(false)


## Ouvre (héros libres de passer) ou ferme toutes les Brèches. `warn` : annonce (rideau qui pulse) avant l'ouverture.
func set_breaches(open: bool, warn := false) -> void:
	is_open = open
	_warn = warn and not open
	for b in barriers:
		b.collision_layer = ENEMY_ONLY_LAYER if open else 1
	for c in _curtains:
		c.visible = not open
	_tip_mat.emission_energy_multiplier = float(_glow.get("open", 1.1)) if open else float(_glow.get("closed", 0.45))
	_apply_grates(0.0)


func _process(delta: float) -> void:
	# Herses : descente lourde à l'ouverture (≈ 1 s), remontée à la fermeture
	_open_k = move_toward(_open_k, 1.0 if is_open else 0.0, delta * 1.1)
	_apply_grates(delta)
	if _warn:
		_pulse += delta * 6.0
		var k := 0.5 + 0.5 * sin(_pulse)
		_curtain_mat.albedo_color.a = _curtain_alpha * (1.0 + k)
		_tip_mat.emission_energy_multiplier = lerpf(float(_glow.get("closed", 0.45)), float(_glow.get("warn", 1.6)), k)
	elif not is_open:
		_curtain_mat.albedo_color.a = _curtain_alpha


func _apply_grates(_delta: float) -> void:
	var e := ease(_open_k, 2.2)
	var shake := 0.03 * sin(_pulse * 7.0) if _warn else 0.0
	for g in _grates:
		g.position.y = -_grate_drop * e + shake
	for l in _lights:
		l.light_energy = lerpf(float(_glow.get("light_closed", 0.4)), float(_glow.get("light_open", 1.4)), _open_k) * (1.5 if _warn else 1.0)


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
	plinth.material_override = _stone_mat if heavy else steel
	body.add_child(plinth)
	if heavy:
		_part(body, Vector3(length + 0.2, 0.14, thick * 1.9), Vector3(0.0, base_h + 0.07, 0.0), steel)
		_part(body, Vector3(length + 0.14, 0.2, thick * 2.0), Vector3(0.0, 0.1, 0.0), _stone_mat)   # talon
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
		# fût en pierre grise (juge extérieur du 2026-12-18 : le fer lisse virait au rose sous les lumières de la Brèche)
		_part(body, Vector3(0.48, post_h, 0.7), Vector3(px, post_h * 0.5, 0.0), _stone_mat)
		_part(body, Vector3(0.66, 0.26, 0.86), Vector3(px, post_h + 0.13, 0.0), _frame_mat)
		for face: float in [-1.0, 1.0]:
			_part(body, Vector3(0.05, post_h - 1.2, 0.02), Vector3(px - side_s * 0.12, 0.45 + (post_h - 1.2) * 0.5, face * 0.36), _tip_mat)
	_part(body, Vector3(width + 1.1, 0.3, 0.55), Vector3(0.0, post_h + 0.1, 0.0), _bar_mat)
	# Plaque d'équipe sur le linteau des Brèches du mur droit : chaque face annonce la moitié d'en face
	if absf(center.x) < 0.01:
		var esize := float((_layout.get("emblem", {}) as Dictionary).get("gate_size", 0.9))
		var aspect := float((_layout.get("emblem", {}) as Dictionary).get("banner_aspect", 1.8))
		# panneau de fer entre les deux bannières : de chaque moitié, on ne voit que la sienne
		var panel_h := esize * aspect * 0.6
		_part(body, Vector3(esize * 1.2, panel_h, 0.14), Vector3(0.0, post_h + 0.25 + panel_h * 0.5, 0.0), _bar_mat)
		for team: String in Rules.TEAMS:
			# vue de la moitié de `team`, la bannière montre l'autre équipe ; elle pend du haut du panneau
			var slot := Node3D.new()
			slot.position = Vector3(0.0, post_h + 0.25 + panel_h, 0.12 * Rules.side(team))
			slot.rotation.y = PI if Rules.side(team) > 0.0 else 0.0
			body.add_child(slot)
			_emblem_slots.append({"node": slot, "team": Rules.other(team), "size": esize})
	var light := OmniLight3D.new()
	light.light_color = Color(str(_layout.get("breach_color", "#9DB2C6")))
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


## Pile du parapet de la fosse, au joint d'angle `ang` : fût de pierre, chapeau de fer.
func _pier(at: Vector2, ang: float, cap: Material) -> void:
	var size: Array = _layout.get("pit_pier", [0.7, 1.3, 0.95])
	var holder := Node3D.new()
	holder.position = Vector3(at.x, 0.0, at.y)
	holder.rotation.y = -ang
	add_child(holder)
	var h := float(size[1])
	_part(holder, Vector3(float(size[2]), h, float(size[0])), Vector3(0.0, h * 0.5, 0.0), _stone_mat)
	_part(holder, Vector3(float(size[2]) + 0.14, 0.12, float(size[0]) + 0.14), Vector3(0.0, h + 0.06, 0.0), cap)
	var top := MeshInstance3D.new()
	var cm := CylinderMesh.new()
	cm.top_radius = 0.0
	cm.bottom_radius = float(size[0]) * 0.62
	cm.height = 0.3
	cm.radial_segments = 4
	top.mesh = cm
	top.rotation.y = PI * 0.25
	top.position.y = h + 0.27
	top.material_override = cap
	holder.add_child(top)


## Étendards de fer de part et d'autre du Fanal de `team` (`layout.emblem`) : mât, potence, bannière d'équipe face au
## centre de l'arène. Collision fine sur le calque 1 (on ne traverse pas le mât).
func _standards(team: String, at: Vector3) -> void:
	var cfg: Dictionary = _layout.get("emblem", {})
	var side := Rules.side(team)
	var size := float(cfg.get("size", 1.5))
	var mast_h := float(cfg.get("mast_height", 5.4))
	for zs: float in [-1.0, 1.0]:
		var body := StaticBody3D.new()
		body.name = "Etendard_%s_%s" % [team, "n" if zs < 0.0 else "s"]
		body.collision_layer = 1
		body.collision_mask = 0
		body.add_to_group("pvp_standard")
		add_child(body)
		body.position = Vector3(at.x + side * float(cfg.get("behind_m", 2.4)), 0.0, zs * float(cfg.get("aside_m", 5.6)))
		var cs := CollisionShape3D.new()
		var cyl := CylinderShape3D.new()
		cyl.radius = 0.22
		cyl.height = mast_h
		cs.shape = cyl
		cs.position.y = mast_h * 0.5
		body.add_child(cs)
		_part(body, Vector3(0.7, 0.3, 0.7), Vector3(0.0, 0.15, 0.0), _stone_mat)
		_part(body, Vector3(0.16, mast_h, 0.16), Vector3(0.0, mast_h * 0.5, 0.0), _bar_mat)
		_part(body, Vector3(0.1, 0.1, size * 1.25), Vector3(0.0, mast_h - 0.1, 0.0), _bar_mat)   # potence
		var tip := MeshInstance3D.new()
		var cm := CylinderMesh.new()
		cm.top_radius = 0.0
		cm.bottom_radius = 0.14
		cm.height = 0.5
		cm.radial_segments = 4
		tip.mesh = cm
		tip.position.y = mast_h + 0.25
		tip.material_override = _bar_mat
		body.add_child(tip)
		# bannière pendue sous la potence, face (+Z du drap) vers le centre
		var slot := Node3D.new()
		slot.position = Vector3(0.0, mast_h - 0.16, 0.0)
		slot.rotation.y = -PI * 0.5 * side
		body.add_child(slot)
		_emblem_slots.append({"node": slot, "team": team, "size": size})
	_tower_banners(team, at)


## Bannières de `team` sur sa propre tour (juge extérieur du 2026-12-18 : « rien ne dit quelle tour est la mienne ») :
## une sur chaque étrier avant, face au centre (`emblem.tower` : angles du modèle en degrés, rayon, avancée, haut, taille).
func _tower_banners(team: String, at: Vector3) -> void:
	var cfg: Dictionary = (_layout.get("emblem", {}) as Dictionary).get("tower", {})
	if cfg.is_empty():
		return
	var yaw := -PI * 0.5 * Rules.side(team)   # même repère que le Fanal (fanal.gd)
	var angles: Array = cfg.get("angles_deg", [])
	for i in angles.size():
		var ang := deg_to_rad(float(angles[i]))
		var local := Vector3(cos(ang), 0.0, -sin(ang)) * float(cfg.get("radius", 4.0)) \
			+ Vector3(0.0, float(cfg.get("top_m", 5.6)), float(cfg.get("out_m", 0.6)))
		var slot := Node3D.new()
		slot.name = "BanniereTour_%s_%d" % [team, i]
		add_child(slot)
		slot.position = at + local.rotated(Vector3.UP, yaw)
		slot.rotation.y = yaw
		_emblem_slots.append({"node": slot, "team": team, "size": float(cfg.get("size", 1.2))})


## Bannières des remparts : chaque contrefort porte celle de l'équipe de sa moitié (signe de x).
func _rampart_banners(slots: Array[Dictionary], size: float) -> void:
	for i in slots.size():
		var sl: Dictionary = slots[i]
		var pos: Vector3 = sl["pos"]
		var team := Rules.TEAMS[0] if signf(pos.x) == Rules.side(Rules.TEAMS[0]) else Rules.TEAMS[1]
		var slot := Node3D.new()
		slot.name = "BanniereRempart_%s_%d" % [team, i]
		add_child(slot)
		slot.position = pos
		slot.rotation.y = float(sl["yaw"])
		_emblem_slots.append({"node": slot, "team": team, "size": size})


## Ligne médiane au sol (juge extérieur du 2026-12-18) : deux rails de fer affleurants de part et d'autre du mur droit,
## d'un muret à l'autre (coupés par la fosse), qui disent « ici commence l'autre moitié » même quand le mur est caché.
## Réglages : `layout.centre_line` (`offset_m` du mur, `width_m`, `height_m`).
func _centre_line(half: float) -> void:
	var cfg: Dictionary = _layout.get("centre_line", {})
	if cfg.is_empty():
		return
	var pit := float(_layout.get("pit_radius", 11.0))
	var w := float(cfg.get("width_m", 0.3))
	var hgt := float(cfg.get("height_m", 0.02))
	var off := float(cfg.get("offset_m", 1.1))
	var start := sqrt(maxf(pit * pit - off * off, 0.0)) + 0.6
	for sx: float in [-1.0, 1.0]:
		for sz: float in [-1.0, 1.0]:
			var length := half - start
			var mi := _part(self, Vector3(w, hgt, length), Vector3(sx * off, hgt * 0.5, sz * (start + length * 0.5)),
				_frame_mat)
			mi.name = "LigneMediane_%d_%d" % [int(sx), int(sz)]
			mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


## Pose les plaques d'équipe pour le joueur de ce poste : l'équipe `local_team` porte l'écusson à la couleur `ally`,
## l'autre le losange à la couleur `enemy` (couleurs relatives, GDD D6). Appelé par le directeur (`apply_team_colors`).
func set_team_view(local_team: String, ally: Color, enemy: Color) -> void:
	view_team = local_team
	for slot: Dictionary in _emblem_slots:
		var holder: Node3D = slot["node"]
		for c in holder.get_children():
			holder.remove_child(c)
			c.queue_free()
		var mine := str(slot["team"]) == local_team
		holder.add_child(PvpFurniture.emblem(mine, ally if mine else enemy, float(slot["size"]), _layout))


## Plaques d'équipe posées qui montrent `team` (pour les tests) : nœuds « Embleme », méta « ally ».
func emblems_of(team: String) -> Array[Node3D]:
	var out: Array[Node3D] = []
	for slot: Dictionary in _emblem_slots:
		if str(slot["team"]) == team and (slot["node"] as Node3D).get_child_count() > 0:
			out.append((slot["node"] as Node3D).get_child(0) as Node3D)
	return out
