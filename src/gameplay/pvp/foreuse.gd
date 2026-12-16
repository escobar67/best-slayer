extends StaticBody3D
## Foreuse d'une équipe du Débordement (GDD multijoueur-pvp.md D2 R1, R3, R5 ; F-P9, F-P10) : la structure à défendre au
## fond de chaque moitié. Elle perd des PV quand sa moitié déborde (le directeur appelle `lose`) et sous les coups des
## héros adverses pendant une Brèche (`on_damage`, via `Combat.apply`) : 1 PV par coup (0,5 si un défenseur est proche),
## au plus 3 coups comptés par seconde et par héros. Ni ses alliés, ni les monstres ne la blessent. À 0 PV : `destroyed`.
##
## Collision : calque 1 (décor : on ne la traverse pas) et 4 (cible des requêtes de coups des héros). Elle n'est pas dans
## le groupe « enemy » : ni l'aide à la visée, ni l'XP, ni le compteur de vague ne la voient.
## Présentation : socle octogonal, quatre jambes, mèche conique qui tourne (plus vite quand la moitié déborde), anneau
## lumineux à la couleur relative de l'équipe (clair = la mienne, rose = l'adverse ; GDD D6 option A).

const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")

signal health_changed(team: String, hp: float, max_hp: float)
signal hit_by_hero(team: String, attacker: Node)
signal destroyed(team: String)

## Équipe propriétaire (« rouge » ou « bleu »).
var pvp_team := ""
var max_health := 1200.0
var health := 1200.0
## Vrai quand la Foreuse est à 0.
var is_dead := false
## Réglages du mode (`pvp.json > modes.debordement`).
var deb: Dictionary = {}
## Horloge de partie (s) fournie par le directeur, pour la coque d'ouverture et le plafond de coups.
var clock: Callable = func() -> float: return 0.0
## Vrai si un défenseur vivant de l'équipe est à moins de `defended_radius` m (fourni par le directeur).
var defended: Callable = func() -> bool: return false
## Vrai si les Brèches sont ouvertes (fourni par le directeur) : seule fenêtre où un héros adverse peut la frapper
## (GDD D2 R5). Sans directeur (essai de la Foreuse seule) : toujours vrai.
var breach_open: Callable = func() -> bool: return true
## Couleur de l'anneau (relative au joueur de ce poste).
var ring_color := Color("#e8f6ff")
## Vitesse de la mèche (tours par seconde) : 0,25 au repos, jusqu'à 1,5 quand la moitié déborde.
var spin := 0.25

var _limiter := Rules.HitLimiter.new()
var _bit: Node3D
var _ring_mat: StandardMaterial3D
var _core_mat: StandardMaterial3D
var _led_on: Material
var _led_off: Material
var _leds: Array[MeshInstance3D] = []
var _pistons: Array[MeshInstance3D] = []
var _light: OmniLight3D
var _dust: CPUParticles3D
var _flash := 0.0
var _time := 0.0


## Prépare la Foreuse de `team` : rayon et hauteur de `layout`, PV de `deb.foreuse.health`.
func setup(team: String, layout: Dictionary, p_deb: Dictionary, steel: Material = null, rust: Material = null) -> void:
	pvp_team = team
	deb = p_deb
	max_health = float((deb.get("foreuse", {}) as Dictionary).get("health", 1200.0))
	health = max_health
	name = "Foreuse_" + team
	collision_layer = 1 | 4
	collision_mask = 0
	add_to_group("pvp_foreuse")
	var radius := float(layout.get("foreuse_radius", 2.0))
	var height := float(layout.get("foreuse_height", 5.5))
	var shape := CollisionShape3D.new()
	var cyl := CylinderShape3D.new()
	cyl.radius = radius
	cyl.height = height
	shape.shape = cyl
	shape.position.y = height * 0.5
	add_child(shape)
	_build_look(radius, height, steel, rust)


## Couleur relative de l'anneau (le directeur la pose selon l'équipe du joueur de ce poste).
func set_ring_color(c: Color) -> void:
	ring_color = c
	if _ring_mat != null:
		_ring_mat.albedo_color = c
		_ring_mat.emission = c
	if _core_mat != null:
		_core_mat.albedo_color = c.darkened(0.6)
		_core_mat.emission = c
	if _led_on is StandardMaterial3D:
		(_led_on as StandardMaterial3D).albedo_color = c
		(_led_on as StandardMaterial3D).emission = c
	if _light != null:
		_light.light_color = c


## Interface de combat (`Combat.apply`) : jamais invulnérable tant qu'elle tient ; équipe à part (« structure »).
func combat_profile() -> Dictionary:
	return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": is_dead, "team": "structure"}


## Seuls les coups d'un héros d'une AUTRE équipe de PvP comptent (les monstres et les alliés ne la blessent pas), et
## seulement Brèches ouvertes (GDD D2 R5 : hors Brèche, un coup à distance par-dessus le mur ne compte pas).
func incoming_multiplier(packet: RefCounted) -> float:
	var src := packet.get("source") as Node
	if not bool(breach_open.call()):
		return 0.0
	if src == null or not is_instance_valid(src) or src.get("pvp_team") == null:
		return 0.0
	var team := str(src.get("pvp_team"))
	return 1.0 if team != "" and team != pvp_team else 0.0


## Coup d'un héros adverse (après `incoming_multiplier`) : F-P10, indépendant du build. Le paquet garde comme dégâts
## les PV vraiment retirés (0 si le plafond de coups est atteint).
func on_damage(_amount: int, packet: RefCounted) -> void:
	var src := packet.get("source") as Node
	var t := float(clock.call())
	var per_s := int((deb.get("foreuse", {}) as Dictionary).get("hits_per_s", 3))
	if is_dead or src == null or not _limiter.admit(src.get_instance_id(), t, per_s):
		packet.set("final_damage", 0)
		return
	var before := health
	lose(Rules.hero_hit_loss(bool(defended.call()), deb), t)
	packet.set("final_damage", 1 if before > health else 0)
	_flash = 1.0
	hit_by_hero.emit(pvp_team, src)


## Retire `amount` PV (coque d'ouverture comprise) au temps de partie `t`.
func lose(amount: float, t: float) -> void:
	if is_dead or amount <= 0.0:
		return
	health = Rules.apply_loss(health, amount, max_health, t, deb)
	health_changed.emit(pvp_team, health, max_health)
	if health <= 0.0:
		is_dead = true
		destroyed.emit(pvp_team)


## Répare `ratio` × PV max (récompense du boss commun), dans la limite du maximum.
func repair(ratio: float) -> void:
	if is_dead:
		return
	health = minf(max_health, health + ratio * max_health)
	health_changed.emit(pvp_team, health, max_health)


func ratio() -> float:
	return health / max_health if max_health > 0.0 else 0.0


func _process(delta: float) -> void:
	_time += delta
	if _bit != null:
		_bit.rotate_y(TAU * spin * delta)
	_flash = maxf(0.0, _flash - delta * 4.0)
	var r := ratio()
	# Cœur : il faiblit avec les PV et vacille sous 30 % ; éclat blanc à chaque coup de héros
	var flicker := 1.0 if r > 0.3 else 0.55 + 0.45 * absf(sin(_time * 13.0) * sin(_time * 5.3))
	var core_e := (0.6 + 2.4 * r) * flicker + 5.0 * _flash
	if _core_mat != null:
		_core_mat.emission_energy_multiplier = core_e
	if _ring_mat != null:
		_ring_mat.emission_energy_multiplier = 2.0 + 4.0 * _flash
	if _light != null:
		_light.light_energy = (0.4 + 1.4 * r) * flicker + 2.5 * _flash
	# Jauge : un voyant par dixième de PV
	var lit := ceili(r * float(_leds.size()) - 0.001)
	for i in _leds.size():
		_leds[i].material_override = _led_on if i < lit else _led_off
	if _dust != null:
		_dust.speed_scale = clampf(0.4 + spin, 0.5, 1.9)   # la poussière monte plus vite quand la mèche s'emballe
	if _pistons.size() > 0:
		var k := 0.5 + 0.5 * sin(_time * TAU * maxf(spin, 0.2) * 1.5)
		for i in _pistons.size():
			_pistons[i].position.y = float(_pistons[i].get_meta(&"y0")) + 0.18 * (k if i % 2 == 0 else 1.0 - k)


## Présentation (2026-12-13, rendu AAA) : machine de forage sur quatre jambes, vis sans fin qui s'enfonce dans le sol
## (poussière quand elle tourne), cœur lumineux à la couleur relative de l'équipe entre des cerclages d'acier, voyants de
## PV autour du chapeau, pistons qui pompent au rythme de la mèche. Silhouette haute et lisible depuis l'autre moitié.
func _build_look(radius: float, height: float, steel: Material, rust: Material) -> void:
	var dark := StandardMaterial3D.new()
	dark.albedo_color = Color("#2a2e34")
	dark.roughness = 0.8
	dark.metallic = 0.5
	var steel_m := steel if steel != null else dark
	var rust_m := rust if rust != null else dark
	var black := StandardMaterial3D.new()
	black.albedo_color = Color("#0d0f12")
	black.roughness = 0.9
	# Semelles : quatre patins boulonnés au sol, reliés par un cadre octogonal bas (la vis reste visible au centre)
	for i in 4:
		var a := TAU * (float(i) + 0.5) / 4.0
		var foot := Vector3(cos(a), 0.0, sin(a)) * radius * 0.92
		_mesh(_box_m(Vector3(0.9, 0.35, 0.9)), foot + Vector3(0, 0.175, 0), steel_m, Vector3(0, a, 0))
		for b in 4:
			var ba := TAU * float(b) / 4.0 + PI / 4.0
			_mesh(_cyl_m(0.06, 0.06, 0.12, 6), foot + Vector3(cos(ba) * 0.32, 0.41, sin(ba) * 0.32), black)
		# Jambe inclinée vers le chapeau
		var top := Vector3(cos(a), 0.0, sin(a)) * radius * 0.62 + Vector3(0, height - 0.9, 0)
		var bottom := foot + Vector3(0, 0.35, 0)
		_strut(bottom, top, 0.2, rust_m)
		# Piston le long de la jambe (pompe au rythme de la mèche)
		var pmid := bottom.lerp(top, 0.35) - Vector3(cos(a), 0, sin(a)) * 0.28
		var pist := _strut(pmid, pmid + Vector3(0, 1.1, 0), 0.08, steel_m)
		pist.set_meta(&"y0", pist.position.y)
		_pistons.append(pist)
	for i in 8:
		var a0 := TAU * float(i) / 8.0
		var a1 := TAU * float(i + 1) / 8.0
		_strut(Vector3(cos(a0), 0, sin(a0)) * radius * 0.92 + Vector3(0, 0.55, 0),
			Vector3(cos(a1), 0, sin(a1)) * radius * 0.92 + Vector3(0, 0.55, 0), 0.09, steel_m)
	# Vis sans fin : arbre, filets en hélice et pointe qui s'enfonce sous le sol
	_bit = Node3D.new()
	add_child(_bit)
	var shaft_h := 2.3
	_mesh(_cyl_m(0.16, 0.16, shaft_h + 0.8, 10), Vector3(0, shaft_h * 0.5 - 0.4, 0), steel_m, Vector3.ZERO, _bit)
	var flights := 22
	for i in flights:
		var t := float(i) / float(flights)
		var y := -0.35 + t * shaft_h
		var a := t * TAU * 3.0
		var w := lerpf(0.58, 0.42, t)
		var fl := _mesh(_box_m(Vector3(w, 0.05, 0.3)), Vector3(cos(a) * w * 0.5, y, sin(a) * w * 0.5), rust_m,
			Vector3(0.35, -a, 0), _bit)
		fl.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# Cœur : colonne lumineuse entre trois cerclages, à la couleur relative de l'équipe
	_core_mat = StandardMaterial3D.new()
	_core_mat.albedo_color = Color(ring_color, 1.0).darkened(0.6)
	_core_mat.emission_enabled = true
	_core_mat.emission = ring_color
	_core_mat.emission_energy_multiplier = 3.0
	_core_mat.roughness = 0.25
	var core_y0 := shaft_h + 0.15
	var core_h := height - 1.15 - core_y0
	_mesh(_cyl_m(0.42, 0.42, core_h, 16), Vector3(0, core_y0 + core_h * 0.5, 0), _core_mat)
	for k in 3:
		var y := core_y0 + core_h * (0.08 + 0.42 * float(k))
		_mesh(_cyl_m(0.56, 0.56, 0.16, 12), Vector3(0, y, 0), steel_m)
	# Carter du moteur sous le cœur et chapeau sur le dessus, avec deux cheminées
	_mesh(_cyl_m(radius * 0.62, radius * 0.7, 0.5, 8), Vector3(0, core_y0 - 0.1, 0), steel_m)
	_mesh(_cyl_m(radius * 0.55, radius * 0.85, 0.55, 8), Vector3(0, height - 0.85, 0), steel_m)
	_mesh(_cyl_m(radius * 0.35, radius * 0.55, 0.35, 8), Vector3(0, height - 0.4, 0), rust_m)
	for s in [-1.0, 1.0]:
		_mesh(_cyl_m(0.13, 0.15, 1.1, 8), Vector3(s * radius * 0.4, height - 0.05, radius * 0.18), black)
	# Bandeau à la couleur de l'équipe (anneau d'acier émissif, posé haut : jamais un cercle au sol)
	_ring_mat = StandardMaterial3D.new()
	_ring_mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_ring_mat.emission_enabled = true
	_ring_mat.albedo_color = ring_color
	_ring_mat.emission = ring_color
	_ring_mat.emission_energy_multiplier = 2.0
	var band := _mesh(_cyl_m(radius * 0.87, radius * 0.87, 0.12, 16), Vector3(0, height - 0.62, 0), _ring_mat)
	band.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# Voyants de PV : dix plots autour du chapeau
	_led_on = StandardMaterial3D.new()
	_led_on.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	_led_on.albedo_color = ring_color
	_led_on.emission_enabled = true
	_led_on.emission = ring_color
	_led_on.emission_energy_multiplier = 4.0
	_led_off = black
	for i in 10:
		var a := TAU * float(i) / 10.0
		_leds.append(_mesh(_box_m(Vector3(0.22, 0.14, 0.08)),
			Vector3(cos(a), 0, sin(a)) * radius * 0.9 + Vector3(0, height - 0.95, 0), _led_on, Vector3(0, -a + PI * 0.5, 0)))
	# Lumière du cœur
	_light = OmniLight3D.new()
	_light.light_color = ring_color
	_light.omni_range = 7.0
	_light.light_energy = 1.6
	_light.shadow_enabled = false
	_light.position.y = core_y0 + core_h * 0.5
	add_child(_light)
	# Poussière de forage au pied de la vis
	_dust = CPUParticles3D.new()
	_dust.amount = 18
	_dust.lifetime = 2.2
	_dust.preprocess = 2.0
	_dust.direction = Vector3.UP
	_dust.spread = 70.0
	_dust.initial_velocity_min = 0.4
	_dust.initial_velocity_max = 1.0
	_dust.gravity = Vector3(0, 0.15, 0)
	_dust.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	_dust.emission_sphere_radius = 0.45
	_dust.scale_amount_min = 0.6
	_dust.scale_amount_max = 1.4
	var grad := Gradient.new()
	grad.set_color(0, Color(0.55, 0.52, 0.48, 0.0))
	grad.add_point(0.2, Color(0.5, 0.48, 0.45, 0.35))
	grad.set_color(grad.get_point_count() - 1, Color(0.45, 0.44, 0.42, 0.0))
	_dust.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(0.9, 0.9)
	var dm := StandardMaterial3D.new()
	dm.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	dm.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	dm.vertex_color_use_as_albedo = true
	dm.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
	dm.albedo_texture = _soft_dot()
	q.material = dm
	_dust.mesh = q
	_dust.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_dust.position.y = 0.15
	add_child(_dust)


func _mesh(m: Mesh, pos: Vector3, mat: Material, rot := Vector3.ZERO, parent: Node3D = null) -> MeshInstance3D:
	var mi := MeshInstance3D.new()
	mi.mesh = m
	mi.position = pos
	mi.rotation = rot
	mi.material_override = mat
	(parent if parent != null else self).add_child(mi)
	return mi


static func _box_m(size: Vector3) -> BoxMesh:
	var b := BoxMesh.new()
	b.size = size
	return b


static func _cyl_m(top: float, bottom: float, h: float, segs: int) -> CylinderMesh:
	var c := CylinderMesh.new()
	c.top_radius = top
	c.bottom_radius = bottom
	c.height = h
	c.radial_segments = segs
	c.rings = 1
	return c


## Poutre ronde de `a` à `b` (rayon `r`).
func _strut(a: Vector3, b: Vector3, r: float, mat: Material) -> MeshInstance3D:
	var mi := _mesh(_cyl_m(r, r, a.distance_to(b), 8), (a + b) * 0.5, mat)
	var dir := (b - a).normalized()
	if absf(dir.dot(Vector3.UP)) < 0.999:
		mi.basis = Basis(Quaternion(Vector3.UP, dir))
	return mi


static var _dot_tex: ImageTexture


static func _soft_dot() -> ImageTexture:
	if _dot_tex != null:
		return _dot_tex
	var img := Image.create(32, 32, false, Image.FORMAT_RGBA8)
	for y in 32:
		for x in 32:
			var d := Vector2(x - 15.5, y - 15.5).length() / 15.5
			img.set_pixel(x, y, Color(1, 1, 1, clampf(1.0 - d, 0.0, 1.0) ** 2))
	_dot_tex = ImageTexture.create_from_image(img)
	return _dot_tex
