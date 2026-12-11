extends Node3D
## Décor de la « Cour des Astres Morts » (chantier « vraie arène » du 2026-11-14), d'après la référence qui fait foi
## `design/art/PNG/Image ChatGPT 11 nov. 2026, 17_21_47.png` : cour gothique en pierre claire usée, galeries à
## arcades sur colonnes, balustrades, escaliers latéraux, bannières et festons rouge sombre, candélabres, grand
## astrolabe de pierre au croissant de lune suspendu au-dessus du vide, flèches de château et îles flottantes dans
## la brume. Présentation seulement : aucune collision (les murs invisibles de la scène bornent l'aire de jeu).
## Le décor statique est fusionné par StaticBatch (un lot par matériau et par bloc) ; l'astrolabe et les îles
## tournent ou flottent lentement (hasard cosmétique uniquement, ADR-0007).

const ArenaMesh := preload("res://src/levels/arena/arena_mesh.gd")
const ArenaMaterials := preload("res://src/levels/arena/arena_materials.gd")
const StaticBatch := preload("res://src/core/static_batch.gd")
const GameData := preload("res://src/core/game_data.gd")
## Porte de forge par où entre le Contremaître (apparition C2, 2026-12-10)
const ForgeDoor := preload("res://src/levels/forge_door.gd")

const WALL := 30.5           # ligne des murs de collision
const GALLERY_IN := 31.2     # nu des colonnes de la galerie
const GALLERY_OUT := 39.0    # mur du fond de la galerie
const GALLERY_FLOOR := 0.8   # sol de la galerie (= terrasse)
const BAY := 6.0             # entraxe des colonnes
const COLUMN_H := 7.2        # hauteur des colonnes (naissance des arcs)
const UPPER := 11.0          # sol de la galerie haute
const CANDLE_LIGHTS := 10    # lumières de bougie (sans ombre, portée courte)
## Braseros du bord de piste (audit AAA 2026-12-09, constat 6) : x le long de chaque galerie, au milieu d'une travée.
## Leur lumière (énergie, couleur, portée) est réglée par arena_look.gd depuis `arena_layout.json > lighting_peint`.
const BRAZIER_GALLERY_X: Array[float] = [-12.0, 12.0]
const BRAZIER_NORTH_X: Array[float] = [-16.0, 16.0]

var mats: ArenaMaterials
var _stone_dark: ShaderMaterial
var _rings: Array[Node3D] = []
var _flames: PackedVector3Array = []
var _lights := 0
var _time := 0.0
## Flammes des braseros (mises à l'échelle à chaque image : flamme vivante) et leur phase
var _brazier_flames: Array[Node3D] = []
## Lumières des braseros ; leur énergie de base est la métadonnée « base_energy » (posée par arena_look.gd)
var _brazier_lights: Array[OmniLight3D] = []


## Construit tout le décor. `materials` : ceux du relief (partagés : un lot par matériau).
func build(materials: ArenaMaterials) -> void:
	mats = materials if materials != null else ArenaMaterials.new()
	_stone_dark = mats.stone(Color(0.42, 0.41, 0.43), GALLERY_FLOOR)
	for side in ["Est", "Ouest", "Sud"]:
		_gallery(side)
	_north()
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		_tower(Vector3(c.x * 42.0, 0.0, c.y * (40.0 if c.y > 0 else 37.0)), 1.0 if c.y > 0 else 0.85)
	_far()
	StaticBatch.merge(self)
	# après la fusion : éléments animés ou en instances multiples
	_boss_door()
	_astrolabe()
	_braziers()
	_flames_multimesh()
	_particles()


# --- Galeries (est, ouest, sud) --------------------------------------------------------------------

## Repère d'une galerie : X le long du mur, +Z vers l'extérieur, origine sur la ligne du mur.
func _gallery(side: String) -> void:
	var g := Node3D.new()
	g.name = side
	add_child(g)
	match side:
		"Est":
			g.rotation.y = PI * 0.5
			g.position = Vector3(0, 0, 0)
		"Ouest":
			g.rotation.y = -PI * 0.5
		"Sud":
			g.rotation.y = 0.0
	var length := 54.0 if side != "Sud" else 66.0
	var half := length * 0.5
	var depth := GALLERY_OUT - GALLERY_IN
	# sol de la galerie et soubassement
	_box(g, Vector3(length + 8.0, GALLERY_FLOOR, depth + 2.0), Vector3(0, GALLERY_FLOOR * 0.5, (GALLERY_IN + GALLERY_OUT) * 0.5), mats.stone_mid)
	# mur du fond, sombre, percé d'arcades aveugles ; ouvert sur la porte de forge s'il y en a une (`boss_door`)
	var door := door_cfg()
	var door_x := NAN
	if str(door.get("gallery", "")) == side:
		door_x = -half + (int(door.get("bay", 0)) + 0.5) * BAY
	if is_nan(door_x):
		_box(g, Vector3(length + 8.0, UPPER + 6.0, 1.2), Vector3(0, (UPPER + 6.0) * 0.5, GALLERY_OUT + 0.6), _stone_dark)
	else:
		var hw := 3.25 * float(door.get("scale", 0.76)) + 0.15
		var top := GALLERY_FLOOR + 11.1 * float(door.get("scale", 0.76))
		var l0 := -half - 4.0
		var r1 := half + 4.0
		_box(g, Vector3(door_x - hw - l0, UPPER + 6.0, 1.2), Vector3((l0 + door_x - hw) * 0.5, (UPPER + 6.0) * 0.5, GALLERY_OUT + 0.6), _stone_dark)
		_box(g, Vector3(r1 - door_x - hw, UPPER + 6.0, 1.2), Vector3((r1 + door_x + hw) * 0.5, (UPPER + 6.0) * 0.5, GALLERY_OUT + 0.6), _stone_dark)
		_box(g, Vector3(hw * 2.0, UPPER + 6.0 - top, 1.2), Vector3(door_x, (UPPER + 6.0 + top) * 0.5, GALLERY_OUT + 0.6), _stone_dark)
	# colonnade avant et arcs en plein cintre
	var n := int(length / BAY)
	for i in n + 1:
		var x := -half + i * BAY
		_column(g, Vector3(x, GALLERY_FLOOR, GALLERY_IN + 0.6), COLUMN_H, 1.3)
		_column(g, Vector3(x, GALLERY_FLOOR, GALLERY_OUT - 0.9), COLUMN_H, 1.0)
	for i in n:
		var x := -half + (i + 0.5) * BAY
		var arc := _mesh(g, ArenaMesh.arch((BAY - 1.3) * 0.5, (BAY - 1.3) * 0.5 + 0.55, 1.4, 14), mats.stone_pale)
		arc.position = Vector3(x, GALLERY_FLOOR + COLUMN_H, GALLERY_IN + 0.6)
		var at_door := not is_nan(door_x) and absf(x - door_x) < 0.1
		if not at_door:
			var back := _mesh(g, ArenaMesh.arch((BAY - 1.0) * 0.5, (BAY - 1.0) * 0.5 + 0.4, 0.4, 12, 0.18), _stone_dark)
			back.position = Vector3(x, GALLERY_FLOOR + COLUMN_H - 1.0, GALLERY_OUT - 0.05)
		# écoinçons au-dessus des arcs, jusqu'au sol de la galerie haute
		_box(g, Vector3(BAY, UPPER - (GALLERY_FLOOR + COLUMN_H + (BAY - 1.3) * 0.5) + 0.2, 1.2),
			Vector3(x, (UPPER + GALLERY_FLOOR + COLUMN_H + (BAY - 1.3) * 0.5) * 0.5, GALLERY_IN + 0.7), mats.stone_pale)
		if at_door:
			pass   # porte de forge : rien ne pend devant la brèche
		elif (i + side.length()) % 3 == 0:
			_banner(g, Vector3(x, UPPER - 0.6, GALLERY_IN + 0.0), 2.2, 5.2)
		elif (i + side.length()) % 3 == 1:
			_swag(g, Vector3(x, GALLERY_FLOOR + COLUMN_H + 0.3, GALLERY_IN - 0.05), BAY - 0.8, 1.6)
		if i % 2 == 0 and not at_door:
			_candelabra(g, Vector3(x, GALLERY_FLOOR, GALLERY_OUT - 2.2), i % 4 == 0)
	# corniche, galerie haute avec balustrade, second niveau d'arcades
	_box(g, Vector3(length + 4.0, 0.5, 2.4), Vector3(0, UPPER, GALLERY_IN + 0.7), mats.stone_pale)
	_box(g, Vector3(length + 4.0, 0.25, 2.0), Vector3(0, UPPER + 0.38, GALLERY_IN + 0.6), mats.stone_pale)
	_balustrade(g, Vector3(-half - 1.5, UPPER + 0.5, GALLERY_IN), Vector3(half + 1.5, UPPER + 0.5, GALLERY_IN), 1.0)
	for i in n + 1:
		var x := -half + i * BAY
		_column(g, Vector3(x, UPPER + 0.5, GALLERY_IN + 1.6), 4.6, 0.9)
		_pinnacle(g, Vector3(x, UPPER + 5.1, GALLERY_IN + 1.6), 0.5, 2.4)
	for i in n:
		var x := -half + (i + 0.5) * BAY
		var arc := _mesh(g, ArenaMesh.arch((BAY - 0.9) * 0.5 - 0.2, (BAY - 0.9) * 0.5 + 0.25, 0.9, 12, 0.22), mats.stone_pale)
		arc.position = Vector3(x, UPPER + 5.1, GALLERY_IN + 1.6)
	_box(g, Vector3(length + 4.0, 1.4, 1.4), Vector3(0, UPPER + 9.6, GALLERY_IN + 1.6), mats.stone_pale)
	for i in int(length / 2.0) + 1:
		_box(g, Vector3(0.8, 0.7, 1.4), Vector3(-half + i * 2.0, UPPER + 10.65, GALLERY_IN + 1.6), mats.stone_pale)
	# grands escaliers latéraux aux deux bouts des galeries est et ouest (référence : escalier vers les balcons)
	if side != "Sud":
		_stair(g, Vector3(-half + 1.0, GALLERY_FLOOR, GALLERY_IN + 2.5), 1.0)
	else:
		# la galerie sud est derrière la caméra au départ : son ombre plongerait la moitié de la cour dans le noir
		for mi in g.find_children("*", "MeshInstance3D", true, false):
			(mi as MeshInstance3D).cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF


func _column(parent: Node3D, foot: Vector3, height: float, width: float) -> void:
	_box(parent, Vector3(width * 1.35, 0.5, width * 1.35), foot + Vector3(0, 0.25, 0), mats.stone_pale)
	_box(parent, Vector3(width * 1.15, 0.25, width * 1.15), foot + Vector3(0, 0.62, 0), mats.stone_pale)
	_box(parent, Vector3(width * 0.8, height - 1.3, width * 0.8), foot + Vector3(0, height * 0.5, 0), mats.stone_pale)
	# colonnettes engagées (faisceau gothique)
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		var shaft := CylinderMesh.new()
		shaft.top_radius = width * 0.14
		shaft.bottom_radius = width * 0.16
		shaft.height = height - 1.4
		shaft.radial_segments = 8
		shaft.rings = 1
		var mi := _mesh(parent, shaft, mats.stone_pale)
		mi.position = foot + Vector3(c.x * width * 0.42, height * 0.5, c.y * width * 0.42)
	_box(parent, Vector3(width * 1.2, 0.3, width * 1.2), foot + Vector3(0, height - 0.55, 0), mats.stone_pale)
	_box(parent, Vector3(width * 1.4, 0.35, width * 1.4), foot + Vector3(0, height - 0.18, 0), mats.stone_pale)


func _pinnacle(parent: Node3D, base: Vector3, r: float, h: float) -> void:
	var cone := CylinderMesh.new()
	cone.top_radius = 0.0
	cone.bottom_radius = r
	cone.height = h
	cone.radial_segments = 4
	cone.rings = 1
	var mi := _mesh(parent, cone, mats.stone_pale)
	mi.position = base + Vector3(0, h * 0.5, 0)
	mi.rotation.y = PI * 0.25


## Balustrade de `a` à `b` (même hauteur) : socle, balustres tournés, main courante, dés tous les 3 m.
func _balustrade(parent: Node3D, a: Vector3, b: Vector3, height: float) -> void:
	var length := a.distance_to(b)
	var dir := (b - a).normalized()
	var holder := Node3D.new()
	parent.add_child(holder)
	holder.position = (a + b) * 0.5
	holder.basis = Basis(dir, Vector3.UP, dir.cross(Vector3.UP))
	_box(holder, Vector3(length, 0.18, 0.5), Vector3(0, 0.09, 0), mats.stone_pale)
	_box(holder, Vector3(length, 0.14, 0.42), Vector3(0, height - 0.07, 0), mats.stone_pale)
	var baluster := ArenaMesh.lathe([Vector2(0.08, 0.0), Vector2(0.08, 0.06), Vector2(0.13, 0.25), Vector2(0.06, 0.48),
		Vector2(0.06, 0.58), Vector2(0.09, height - 0.32), Vector2(0.09, height - 0.14)], 6)
	var count := int(length / 0.34)
	for i in count:
		var x := -length * 0.5 + (i + 0.5) * length / count
		if fposmod(x + length * 0.5, 3.0) < 0.35:
			_box(holder, Vector3(0.36, height - 0.14, 0.4), Vector3(x, (height - 0.14) * 0.5, 0), mats.stone_pale)
			continue
		var mi := _mesh(holder, baluster, mats.stone_pale)
		mi.position = Vector3(x, 0.12, 0)


## Escalier monumental vers un balcon (décor, hors de l'aire de jeu) : le long de X depuis `start`.
func _stair(parent: Node3D, start: Vector3, dir: float) -> void:
	var steps := 14
	var rise := 0.22
	var tread := 0.42
	for k in steps:
		_box(parent, Vector3(tread, rise * (k + 1), 3.0), start + Vector3(dir * (k + 0.5) * tread, rise * (k + 1) * 0.5, 1.6),
			mats.stone_pale)
	var land := start + Vector3(dir * (steps * tread + 1.5), 0, 1.6)
	_box(parent, Vector3(3.0, rise * steps, 3.0), land + Vector3(0, rise * steps * 0.5, 0), mats.stone_pale)
	_balustrade(parent, start + Vector3(0, 0, 0.0), start + Vector3(dir * steps * tread, rise * steps, 0.0), 0.95)


## Bannière suspendue (rouge sombre éteint) : drap ondulé avec pointe en bas.
func _banner(parent: Node3D, top: Vector3, width: float, drop: float) -> void:
	var mesh := ArenaMesh.cloth(_banner_point.bind(width, drop), 6, 8)
	var mi := _mesh(parent, mesh, mats.cloth)
	mi.position = top
	_box(parent, Vector3(width + 0.4, 0.1, 0.1), top + Vector3(0, 0.05, -0.15), mats.iron)


## Feston : drap tendu entre deux colonnes, qui pend en chaînette, avec deux pans qui retombent.
func _swag(parent: Node3D, center: Vector3, span: float, sag: float) -> void:
	var mesh := ArenaMesh.cloth(_swag_point.bind(span, sag), 14, 3)
	var mi := _mesh(parent, mesh, mats.cloth)
	mi.position = center
	for s: float in [-1.0, 1.0]:
		var tail := ArenaMesh.cloth(_tail_point, 3, 6)
		var t := _mesh(parent, tail, mats.cloth)
		t.position = center + Vector3(s * span * 0.5, -0.1, -0.1)


func _banner_point(u: float, v: float, width: float, drop: float) -> Vector3:
	return Vector3((u - 0.5) * width, -v * drop - (1.0 - absf(u - 0.5) * 2.0) * 0.6 * v * v,
		sin(u * TAU * 1.5 + v * 2.0) * 0.08 - 0.15)


func _swag_point(u: float, v: float, span: float, sag: float) -> Vector3:
	return Vector3((u - 0.5) * span, -sin(u * PI) * sag - v * 0.9, -0.12 * sin(u * PI) - v * 0.1 + 0.05 * sin(u * 23.0))


func _tail_point(u: float, v: float) -> Vector3:
	return Vector3((u - 0.5) * 0.7 + 0.08 * sin(v * 6.0), -v * 2.8, 0.06 * sin(u * 9.0))


## Candélabre de fer à cinq bougies ; une lumière chaude sans ombre pour une partie d'entre eux.
func _candelabra(parent: Node3D, foot: Vector3, lit: bool) -> void:
	var stem := CylinderMesh.new()
	stem.top_radius = 0.045
	stem.bottom_radius = 0.06
	stem.height = 2.0
	stem.radial_segments = 6
	stem.rings = 1
	var s := _mesh(parent, stem, mats.iron)
	s.position = foot + Vector3(0, 1.0, 0)
	_box(parent, Vector3(0.6, 0.08, 0.6), foot + Vector3(0, 0.04, 0), mats.iron)
	_box(parent, Vector3(1.1, 0.05, 0.08), foot + Vector3(0, 1.85, 0), mats.iron)
	for k in 5:
		var x := (k - 2) * 0.26
		var y := 2.0 - absf(k - 2) * 0.12
		var c := CylinderMesh.new()
		c.top_radius = 0.035
		c.bottom_radius = 0.035
		c.height = 0.22
		c.radial_segments = 6
		c.rings = 1
		var cm := _mesh(parent, c, mats.wax)
		cm.position = foot + Vector3(x, y, 0)
		var p := parent.to_global(foot + Vector3(x, y + 0.2, 0)) if parent.is_inside_tree() else _local_to_root(parent, foot + Vector3(x, y + 0.2, 0))
		_flames.append(p)
	if lit and _lights < CANDLE_LIGHTS:
		_lights += 1
		var l := OmniLight3D.new()
		l.light_color = Color(1.0, 0.66, 0.38)
		l.light_energy = 1.6
		l.omni_range = 7.0
		l.omni_attenuation = 1.4
		l.shadow_enabled = false
		l.light_specular = 0.3
		l.name = "Bougies%d" % _lights
		parent.add_child(l)
		l.position = foot + Vector3(0, 2.3, -0.6)


## Position d'un point local à `node` dans le repère de ce décor (hors de l'arbre, avant l'ajout à la scène).
func _local_to_root(node: Node3D, p: Vector3) -> Vector3:
	var xf := Transform3D.IDENTITY
	var cur: Node = node
	while cur != null and cur != self:
		if cur is Node3D:
			xf = (cur as Node3D).transform * xf
		cur = cur.get_parent()
	return xf * p


# --- Bord nord : balustrade sur le vide, ruines d'arcades, falaise ---------------------------------

## Porte de forge de la Cour (`arena_layout.json > boss_door` : galerie, travée, échelle, voûte) ; {} = aucune.
static func door_cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	return GameData.get_domain("arena_layout").get("boss_door", {}) as Dictionary


## Porte de forge au fond d'une galerie, devant une voûte de forge creusée dans le mur (posée après la fusion des
## décors : ses battants bougent).
func _boss_door() -> void:
	var door := door_cfg()
	var side := str(door.get("gallery", ""))
	if side == "" or Engine.is_editor_hint():
		return
	var yaw := {"Est": PI * 0.5, "Ouest": -PI * 0.5, "Sud": 0.0}.get(side, 0.0) as float
	var length := 54.0 if side != "Sud" else 66.0
	var x := -length * 0.5 + (int(door.get("bay", 0)) + 0.5) * BAY
	var sc := float(door.get("scale", 0.76))
	var local := Transform3D(Basis(Vector3.UP, PI).scaled(Vector3.ONE * sc), Vector3(x, GALLERY_FLOOR, GALLERY_OUT - 0.25))
	var xf := Transform3D(Basis(Vector3.UP, yaw), Vector3.ZERO) * local
	var d := ForgeDoor.place(self, xf, {}, float(door.get("vault_m", 5.0)) / sc)
	d.set("exit_m", float(door.get("exit_m", -1.0)))   # la galerie est surélevée, hors du mur de collision
	d.set("inside_m", float(door.get("inside_m", -1.0)))


func _north() -> void:
	var n := Node3D.new()
	n.name = "Nord"
	add_child(n)
	# rebord et balustrade au-dessus du vide
	_box(n, Vector3(66.0, 0.5, 2.6), Vector3(0, -0.25, -WALL - 1.0), mats.stone_mid)
	_box(n, Vector3(66.0, 0.35, 0.9), Vector3(0, 0.17, -WALL - 0.35), mats.stone_pale)
	_balustrade(n, Vector3(-27.0, 0.35, -WALL - 0.35), Vector3(27.0, 0.35, -WALL - 0.35), 1.05)
	# falaise sous le rebord
	_box(n, Vector3(80.0, 40.0, 4.0), Vector3(0, -20.5, -WALL - 4.0), _stone_dark)
	for i in 9:
		var x := -36.0 + i * 9.0
		var h := 14.0 + float((i * 7) % 5) * 3.0
		_box(n, Vector3(5.0 + float(i % 3), h, 3.0), Vector3(x, -0.5 - h * 0.5, -WALL - 6.0 - float(i % 2) * 1.5), _stone_dark)
	# deux grandes piles d'arcade en ruine qui encadrent l'astrolabe, festons rouges
	for s: float in [-1.0, 1.0]:
		var base := Vector3(s * 16.0, 0.0, -WALL - 2.2)
		for k: float in [-1.0, 1.0]:
			_column(n, base + Vector3(k * 3.2, 0.35, 0), 10.5, 1.5)
			_pinnacle(n, base + Vector3(k * 3.2, 10.85, 0), 0.6, 2.8)
		var arc := _mesh(n, ArenaMesh.arch(2.5, 3.3, 1.6, 14, 0.2), mats.stone_pale)
		arc.position = base + Vector3(0, 10.85, 0)
		_swag(n, base + Vector3(0, 10.4, 0.85), 5.2, 1.4)
		_candelabra(n, base + Vector3(s * -4.6, 0.35, 1.2), true)
	# massifs d'angle nord (vers les galeries)
	for s: float in [-1.0, 1.0]:
		var c := Vector3(s * 32.0, 0.0, -WALL - 1.5)
		_column(n, c, 12.5, 2.6)
		for k: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
			_pinnacle(n, c + Vector3(k.x * 1.3, 12.5, k.y * 1.3), 0.35, 2.2)
		_pinnacle(n, c + Vector3(0, 12.5, 0), 1.2, 6.0)
		_banner(n, c + Vector3(-s * 1.4, 10.5, 0.0) , 1.8, 5.5)


## Tour d'angle : fût carré, contreforts, flèche pointue et clochetons.
func _tower(p: Vector3, scale_f: float) -> void:
	var t := Node3D.new()
	t.name = "Tour"
	add_child(t)
	t.position = p
	var h := 22.0 * scale_f
	_box(t, Vector3(7.0, h, 7.0), Vector3(0, h * 0.5, 0), mats.stone_pale)
	for c: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(-1, 1), Vector2(1, 1)]:
		_box(t, Vector3(1.6, h * 0.8, 1.6), Vector3(c.x * 3.6, h * 0.4, c.y * 3.6), mats.stone_pale)
		_pinnacle(t, Vector3(c.x * 3.6, h * 0.8, c.y * 3.6), 0.9, 4.0)
	_box(t, Vector3(7.8, 0.8, 7.8), Vector3(0, h + 0.4, 0), mats.stone_pale)
	for k in 4:
		var a := k * PI * 0.5
		var w := _mesh(t, ArenaMesh.arch(0.9, 1.25, 0.3, 10, 0.3), _stone_dark)
		w.position = Vector3(sin(a) * 3.52, h * 0.72, cos(a) * 3.52)
		w.rotation.y = a
	_pinnacle(t, Vector3(0, h + 0.8, 0), 3.6, 12.0 * scale_f)


# --- Lointain : îles flottantes, flèches de château ------------------------------------------------

func _far() -> void:
	var far := Node3D.new()
	far.name = "Loin"
	add_child(far)
	var spots := [Vector3(-70, 4, -95), Vector3(58, 10, -110), Vector3(-30, -8, -140), Vector3(95, -2, -60),
		Vector3(-105, 6, -40), Vector3(20, 18, -170), Vector3(-120, -6, 30), Vector3(110, 8, 40)]
	for i in spots.size():
		var s: Vector3 = spots[i]
		var r := 9.0 + float((i * 5) % 7)
		var island := Node3D.new()
		island.name = "Ile%d" % i
		far.add_child(island)
		island.position = s
		var rock := ArenaMesh.lathe([Vector2(0.4, -r * 1.6), Vector2(r * 0.45, -r * 0.9), Vector2(r * 0.9, -r * 0.25),
			Vector2(r, 0.0)], 7)
		_mesh(island, rock, mats.stone_far)
		var towers := 1 + i % 3
		for k in towers:
			var off := Vector3((k - towers * 0.5) * r * 0.5, 0, float(k % 2) * r * 0.3)
			var th := r * (1.2 + 0.5 * float((i + k) % 3))
			_box(island, Vector3(r * 0.32, th, r * 0.32), off + Vector3(0, th * 0.5, 0), mats.stone_far)
			var cone := CylinderMesh.new()
			cone.top_radius = 0.0
			cone.bottom_radius = r * 0.26
			cone.height = r * 0.9
			cone.radial_segments = 4
			cone.rings = 1
			var c := _mesh(island, cone, mats.stone_far)
			c.position = off + Vector3(0, th + r * 0.45, 0)
			c.rotation.y = PI * 0.25
		_box(island, Vector3(r * 1.1, r * 0.35, r * 0.3), Vector3(0, r * 0.17, r * 0.2), mats.stone_far)
	# chaîne de flèches au loin derrière les galeries
	for i in 14:
		var a := -PI * 0.92 + i * (PI * 1.84 / 13.0)
		var d := 150.0 + float((i * 37) % 40)
		var pos := Vector3(cos(a) * d, -22.0, sin(a) * d)
		if pos.z > 40.0:
			continue
		var h := 30.0 + float((i * 13) % 18)
		_box(far, Vector3(9, h, 9), pos + Vector3(0, h * 0.5, 0), mats.stone_far)
		_box(far, Vector3(22, h * 0.55, 6), pos + Vector3(10, h * 0.27, 2), mats.stone_far)   # courtine
		var cone := CylinderMesh.new()
		cone.top_radius = 0.0
		cone.bottom_radius = 6.0
		cone.height = 16.0
		cone.radial_segments = 4
		cone.rings = 1
		var c := _mesh(far, cone, mats.stone_far)
		c.position = pos + Vector3(0, h + 8.0, 0)
		c.rotation.y = PI * 0.25


# --- Astrolabe (animé, hors fusion) ------------------------------------------------------------

## Grand astrolabe de pierre suspendu au-dessus du vide, au nord : trois anneaux brisés inclinés, sphères de
## bronze aux articulations, axe et croissant de lune au centre. Les anneaux tournent très lentement.
func _astrolabe() -> void:
	var root := Node3D.new()
	root.name = "Astrolabe"
	add_child(root)
	root.position = Vector3(0, 15.0, -58.0)
	# Lueur magique au cœur de l'astrolabe (constat 6 de l'audit AAA) : point focal qui guide l'œil vers le nord ;
	# couleur, énergie et portée réglées par arena_look.gd (`lighting_peint > focal_*`)
	var glow := OmniLight3D.new()
	glow.name = "LueurAstrolabe"
	glow.light_color = Color(0.66, 0.9, 1.0)
	glow.light_energy = 6.0
	glow.omni_range = 34.0
	glow.omni_attenuation = 0.8
	glow.shadow_enabled = false
	glow.light_specular = 0.0
	root.add_child(glow)
	var specs := [[19.0, 2.8, 1.5, Vector3(62, -12, 18), 0.4, 5.6], [14.5, 2.2, 1.2, Vector3(-48, 20, -16), 1.9, 5.9],
		[10.5, 1.7, 1.0, Vector3(75, 34, 6), 3.3, 5.8]]
	for spec: Array in specs:
		var pivot := Node3D.new()
		root.add_child(pivot)
		pivot.rotation_degrees = spec[3]
		var ring := Node3D.new()
		pivot.add_child(ring)
		_rings.append(ring)
		var r := float(spec[0])
		var a0 := float(spec[4])
		var a1 := a0 + float(spec[5])
		_mesh(ring, ArenaMesh.ring(r, float(spec[1]), float(spec[2]), a0, a1, 72), mats.stone_pale)
		# filet de bronze sur la tranche intérieure
		_mesh(ring, ArenaMesh.ring(r - float(spec[1]) * 0.5 - 0.06, 0.12, float(spec[2]) * 0.4, a0, a1, 72), mats.bronze)
		for k in 4:
			var a := a0 + (a1 - a0) * (0.1 + 0.8 * k / 3.0)
			var sphere := SphereMesh.new()
			sphere.radius = float(spec[1]) * 0.55
			sphere.height = float(spec[1]) * 1.1
			sphere.radial_segments = 12
			sphere.rings = 6
			var sm := _mesh(ring, sphere, mats.bronze)
			sm.position = Vector3(cos(a), 0, sin(a)) * r
	# axe vertical et barre horizontale en bronze
	for basis_v: Vector3 in [Vector3.ZERO, Vector3(0, 0, 90)]:
		var rod := CylinderMesh.new()
		rod.top_radius = 0.12
		rod.bottom_radius = 0.12
		rod.height = 21.0
		rod.radial_segments = 6
		rod.rings = 1
		var rm := _mesh(root, rod, mats.bronze)
		rm.rotation_degrees = basis_v
	# croissant de lune : partie du disque A (rayon 5,2) hors du disque B (rayon 4,6, décalé de 2,6 m), extrudée
	var big_r := 5.2
	var small_r := 4.6
	var off := 2.6
	var ix := (off * off + big_r * big_r - small_r * small_r) / (2.0 * off)
	var iy := sqrt(big_r * big_r - ix * ix)
	var a_top := atan2(iy, ix)
	var b_top := atan2(iy, ix - off)
	var outline := PackedVector2Array()
	var seg := 24
	for k in seg + 1:
		var a := lerpf(a_top, TAU - a_top, float(k) / seg)
		outline.append(Vector2(cos(a), sin(a)) * big_r)
	for k in range(1, seg):
		var a := lerpf(TAU - b_top, b_top, float(k) / seg)
		outline.append(Vector2(off, 0) + Vector2(cos(a), sin(a)) * small_r)
	var moon := Node3D.new()
	root.add_child(moon)
	moon.rotation_degrees = Vector3(90, 0, 180)
	var mm := _mesh(moon, _crescent(outline, 1.3), mats.stone_pale)
	mm.position.y = -0.65
	for s: float in [-1.0, 1.0]:
		var ball := SphereMesh.new()
		ball.radius = 0.7
		ball.height = 1.4
		ball.radial_segments = 12
		ball.rings = 6
		var b := _mesh(root, ball, mats.bronze)
		b.position = Vector3(0, s * 10.5, 0)


## Croissant extrudé (contour non convexe) : triangulation du contour, dessus, dessous et flancs. Chaque triangle est
## émis dans les deux sens (sens de la triangulation inconnu) : les copies tournées vers l'intérieur sont cachées.
func _crescent(outline: PackedVector2Array, thickness: float) -> ArrayMesh:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	var idx := Geometry2D.triangulate_polygon(outline)
	var tris: Array = []
	for t in range(0, idx.size(), 3):
		var p0 := outline[idx[t]]
		var p1 := outline[idx[t + 1]]
		var p2 := outline[idx[t + 2]]
		for y: float in [0.0, thickness]:
			tris.append([Vector3(p0.x, y, p0.y), Vector3(p1.x, y, p1.y), Vector3(p2.x, y, p2.y)])
	for i in outline.size():
		var a := outline[i]
		var b := outline[(i + 1) % outline.size()]
		tris.append([Vector3(a.x, 0, a.y), Vector3(b.x, 0, b.y), Vector3(b.x, thickness, b.y)])
		tris.append([Vector3(a.x, 0, a.y), Vector3(b.x, thickness, b.y), Vector3(a.x, thickness, a.y)])
	for tri: Array in tris:
		for order: Array in [[0, 1, 2], [0, 2, 1]]:
			var a: Vector3 = tri[order[0]]
			var b: Vector3 = tri[order[1]]
			var c: Vector3 = tri[order[2]]
			var n := (c - a).cross(b - a)
			if n.length_squared() < 1e-12:
				continue
			n = n.normalized()
			for v: Vector3 in [a, b, c]:
				st.set_normal(n)
				st.set_uv(Vector2.ZERO)
				st.add_vertex(v)
	return st.commit()


# --- Flammes et particules -------------------------------------------------------------------------

## Toutes les flammes de bougie en un seul appel de dessin (MultiMesh de quads tournés vers la caméra).
func _flames_multimesh() -> void:
	if _flames.is_empty():
		return
	var q := QuadMesh.new()
	q.size = Vector2(0.09, 0.2)
	var tex := GradientTexture2D.new()
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.65)
	tex.fill_to = Vector2(0.5, 0.0)
	var g := Gradient.new()
	g.set_color(0, Color(1, 0.95, 0.8, 1))
	g.set_color(1, Color(1, 0.6, 0.2, 0))
	tex.gradient = g
	var m := mats.flame.duplicate() as StandardMaterial3D
	m.albedo_texture = tex
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.emission_texture = tex
	q.material = m
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.mesh = q
	mm.instance_count = _flames.size()
	for i in _flames.size():
		mm.set_instance_transform(i, Transform3D(Basis.IDENTITY, _flames[i]))
	var mmi := MultiMeshInstance3D.new()
	mmi.name = "Flammes"
	mmi.multimesh = mm
	mmi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(mmi)


## Poussière en suspension dans la cour et voiles de brume au bord du vide (hasard cosmétique).
func _particles() -> void:
	var dust := _particle_system(140, 14.0, Vector3(30, 5, 30), Vector3(0, 4, 0), 0.05,
		Color(0.75, 0.8, 0.9, 0.35), Vector3(0.08, 0.02, -0.05))
	dust.name = "Poussiere"
	var mist := _particle_system(18, 20.0, Vector3(45, 3, 6), Vector3(0, -3, -40), 14.0,
		Color(0.55, 0.6, 0.72, 0.10), Vector3(0.4, 0.05, 0))
	mist.name = "Brume"
	var embers := _particle_system(28, 6.0, Vector3(36, 1, 36), Vector3(0, 2.5, 0), 0.04,
		Color(1.0, 0.7, 0.45, 0.5), Vector3(0, 0.25, 0))
	embers.name = "Escarbilles"
	embers.emission_shape = CPUParticles3D.EMISSION_SHAPE_POINTS
	var pts := PackedVector3Array()
	for p in _flames:
		pts.append(p)
	embers.emission_points = pts
	embers.position = Vector3.ZERO


func _particle_system(amount: int, lifetime: float, extents: Vector3, at: Vector3, size: float, color: Color,
		drift: Vector3) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.amount = amount
	ps.lifetime = lifetime
	ps.preprocess = lifetime
	ps.emission_shape = CPUParticles3D.EMISSION_SHAPE_BOX
	ps.emission_box_extents = extents
	ps.direction = drift.normalized() if drift.length() > 0.0 else Vector3.UP
	ps.spread = 60.0
	ps.initial_velocity_min = drift.length() * 0.5
	ps.initial_velocity_max = drift.length() * 1.5
	ps.gravity = Vector3.ZERO
	ps.scale_amount_min = 0.6
	ps.scale_amount_max = 1.4
	var grad := Gradient.new()
	grad.set_color(0, Color(color, 0.0))
	grad.add_point(0.3, color)
	grad.add_point(0.7, color)
	grad.set_color(grad.get_point_count() - 1, Color(color, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(size, size)
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.vertex_color_use_as_albedo = true
	m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	m.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
	var tex := GradientTexture2D.new()
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.5)
	tex.fill_to = Vector2(1.0, 0.5)
	var g2 := Gradient.new()
	g2.set_color(0, Color(1, 1, 1, 1))
	g2.set_color(1, Color(1, 1, 1, 0))
	tex.gradient = g2
	m.albedo_texture = tex
	q.material = m
	ps.mesh = q
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ps)
	ps.position = at
	return ps


func _process(delta: float) -> void:
	_time += delta
	for i in _rings.size():
		_rings[i].rotation.y += delta * (0.012 + 0.006 * i) * (1.0 if i % 2 == 0 else -1.0)
	for i in _brazier_flames.size():
		var f := _brazier_flames[i]
		var k := brazier_flicker(_time, i)
		f.scale = Vector3(1.0 + (k - 1.0) * 0.5, k, 1.0 + (k - 1.0) * 0.5)
		var l := _brazier_lights[i]
		l.light_energy = float(l.get_meta(&"base_energy", 3.0)) * (1.0 + (k - 1.0) * 0.6)


## Vacillement d'une flamme de brasero (facteur autour de 1, entre 0,85 et 1,15), décalé par brasero.
## Exemple : `brazier_flicker(0.0, 0)` vaut 1,0.
static func brazier_flicker(t: float, index: int) -> float:
	var p := float(index) * 1.7
	return 1.0 + 0.09 * sin(t * 9.0 + p) + 0.06 * sin(t * 23.0 + p * 2.3)


# --- Braseros du bord de piste (constat 6 de l'audit AAA) ----------------------------------------

## Huit braseros en bord de piste : deux par galerie (est, ouest, sud) au pied des colonnades, deux sur le rebord
## nord devant les piles en ruine. Ils posent des flaques de lumière chaude sur les bords et les murs ; le centre
## reste sombre pour les télégraphes (art bible § 0 et § 6). Hors des murs de collision : rien ne gêne le jeu.
func _braziers() -> void:
	var root := Node3D.new()
	root.name = "Braseros"
	add_child(root)
	for side in ["Est", "Ouest", "Sud"]:
		var g := Node3D.new()
		g.name = "Braseros" + side
		match side:
			"Est":
				g.rotation.y = PI * 0.5
			"Ouest":
				g.rotation.y = -PI * 0.5
		root.add_child(g)
		for x in BRAZIER_GALLERY_X:
			_brazier(g, Vector3(x, GALLERY_FLOOR, GALLERY_IN - 0.4))
	for x in BRAZIER_NORTH_X:
		_brazier(root, Vector3(x, 0.0, -WALL - 1.4))


func _brazier(parent: Node3D, foot: Vector3) -> void:
	_box(parent, Vector3(0.7, 0.1, 0.7), foot + Vector3(0, 0.05, 0), mats.iron)
	var stem := CylinderMesh.new()
	stem.top_radius = 0.09
	stem.bottom_radius = 0.14
	stem.height = 1.5
	stem.radial_segments = 8
	stem.rings = 1
	_mesh(parent, stem, mats.iron).position = foot + Vector3(0, 0.85, 0)
	var bowl := CylinderMesh.new()
	bowl.top_radius = 0.55
	bowl.bottom_radius = 0.22
	bowl.height = 0.38
	bowl.radial_segments = 12
	bowl.rings = 1
	_mesh(parent, bowl, mats.iron).position = foot + Vector3(0, 1.75, 0)
	# braises et flamme : émissives, sans ombre (elles nourrissent la lueur de l'image)
	var embers := CylinderMesh.new()
	embers.top_radius = 0.46
	embers.bottom_radius = 0.46
	embers.height = 0.04
	embers.radial_segments = 12
	embers.rings = 1
	var em := _mesh(parent, embers, _brazier_fire_mat(Color(1.0, 0.42, 0.12), 3.0))
	em.position = foot + Vector3(0, 1.93, 0)
	em.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.position = foot + Vector3(0, 1.94, 0)
	for k in 2:
		var tongue := SphereMesh.new()
		tongue.radius = 0.42 - k * 0.14
		tongue.height = 1.6 - k * 0.5
		tongue.radial_segments = 10
		tongue.rings = 6
		var t := _mesh(pivot, tongue, _brazier_fire_mat(Color(1.0, 0.62, 0.26) if k == 0 else Color(1.0, 0.88, 0.6),
			4.0 + k * 2.0))
		t.position = Vector3(0, tongue.height * 0.42, 0)
		t.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_brazier_flames.append(pivot)
	var l := OmniLight3D.new()
	l.name = "Brasero%d" % _brazier_flames.size()
	l.light_color = Color(1.0, 0.6, 0.3)
	l.light_energy = 3.0
	l.omni_range = 11.0
	l.omni_attenuation = 0.9
	l.shadow_enabled = false
	l.light_specular = 0.2
	l.set_meta(&"base_energy", l.light_energy)
	_brazier_lights.append(l)
	parent.add_child(l)
	l.position = foot + Vector3(0, 2.6, 0)


func _brazier_fire_mat(color: Color, energy: float) -> StandardMaterial3D:
	var m := StandardMaterial3D.new()
	m.albedo_color = Color.BLACK
	m.emission_enabled = true
	m.emission = color
	m.emission_energy_multiplier = energy
	return m


# --- primitives ----------------------------------------------------------------------------------

func _mesh(parent: Node3D, mesh: Mesh, mat: Material) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = mesh
	mi.material_override = mat
	parent.add_child(mi)
	return mi


func _box(parent: Node3D, size: Vector3, pos: Vector3, mat: Material) -> MeshInstance3D:
	var b := BoxMesh.new()
	b.size = size
	var mi := _mesh(parent, b, mat)
	mi.position = pos
	return mi
