extends Node3D
## Porte de forge (apparition C2 du Contremaître, choix de Juan David du 2026-12-10, mécanisme B « porte enfoncée ») :
## grande porte gothique de fer à deux battants, barrée côté arène, posée dans le décor de chaque arène. Le Contremaître
## la frappe trois fois de l'intérieur (le fer bombe vraiment : clés de forme « bombe1 », « bombe2 » du modèle), la
## barre casse au troisième coup, le battant gauche est arraché et tombe à plat dans l'arène, le droit pend de travers,
## la lumière de la forge inonde la brèche. Modèle : `assets/models/environment/env_porte_forge.glb`
## (`tools/blender/porte_forge.py`), matières CC0 (`assets/textures/pbr/porte_*`, `metal_plaques_rouille`).
##
## Présentation seulement (ADR-0005) : aucune collision, rien ne change la simulation ; la séquence est jouée par
## `src/vfx/boss_door_arrival.gd`. La porte reste enfoncée jusqu'à la fin de la partie (`broken`) ; l'Entraînement la
## répare à chaque invocation (`repair`). Le hasard des éclats est fixe (angle d'or), jamais un flux de jeu.
##
## Repère : origine au pied du seuil, au milieu ; +Z = côté arène (l'avant), −Z = l'intérieur de la forge.
## Exemple : `var d := ForgeDoor.place(parent, Transform3D(Basis(Vector3.UP, PI), pos), look)`

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const GameData := preload("res://src/core/game_data.gd")
const MODEL := "res://assets/models/environment/env_porte_forge.glb"
const TEX := "res://assets/textures/pbr/"
const GROUP := &"boss_door"
const GOLDEN := 2.39996
const HINGE_X := 3.25

## Réglages de rendu (`bosses.json > contremaitre > arrival > door`)
var look := {}
## Vrai une fois la porte enfoncée (jusqu'à la fin de la partie, ou `repair`)
var broken := false
## Profondeur (m) de la voûte de forge derrière la porte quand l'arène n'a pas d'alcôve (0 = aucune)
var vault_depth := 0.0
## Distances propres à l'arène (m, < 0 = celles du boss) : où le boss s'arrête devant la porte, d'où il part derrière
var exit_m := -1.0
var inside_m := -1.0

var _leaf_l: MeshInstance3D
var _leaf_r: MeshInstance3D
var _bar_l: MeshInstance3D
var _bar_r: MeshInstance3D
var _rest := {}
var _glow: OmniLight3D
var _sill: OmniLight3D
var _shaft: SpotLight3D
var _back: MeshInstance3D
var _back_mat: StandardMaterial3D
var _tweens: Array[Tween] = []
var _fx_i := 0


## Pose une porte sous `parent` au repère `xf` (local à `parent`). `cfg` : réglages de rendu, `vault` : profondeur de la
## voûte à construire derrière (0 si l'arène a déjà une alcôve).
static func place(parent: Node3D, xf: Transform3D, cfg: Dictionary, vault := 0.0) -> Node3D:
	var d: Node3D = (load("res://src/levels/forge_door.gd") as GDScript).new()
	d.name = "PorteForge"
	d.set("look", cfg)
	d.set("vault_depth", vault)
	d.transform = xf
	parent.add_child(d)
	return d


## Repère d'une porte lu dans les données d'arène (`boss_door : { pos: [x, z], yaw_deg, scale, vault_m }`). Pur.
##   anchor_transform({"pos": [0, -30], "yaw_deg": 0}) → porte au nord, avant vers +Z
static func anchor_transform(a: Dictionary) -> Transform3D:
	var p: Array = a.get("pos", [0.0, 0.0])
	var s := float(a.get("scale", 1.0))
	var b := Basis(Vector3.UP, deg_to_rad(float(a.get("yaw_deg", 0.0)))).scaled(Vector3.ONE * s)
	return Transform3D(b, Vector3(float(p[0]), float(a.get("y", 0.0)), float(p[1])))


## Réglages de rendu de la porte : bloc `arrival > door` du premier boss qui entre par une porte (`bosses.json`).
static func default_look() -> Dictionary:
	var bosses: Dictionary = GameData.get_domain("bosses")
	for id: String in bosses:
		var b: Variant = bosses[id]
		if b is Dictionary and (b as Dictionary).get("arrival") is Dictionary:
			var a: Dictionary = (b as Dictionary)["arrival"]
			if str(a.get("style", "")) == "door":
				return a.get("door", {})
	return {}


func _ready() -> void:
	add_to_group(GROUP)
	if look.is_empty():
		look = default_look()
	var scene := load(MODEL) as PackedScene
	if scene == null:
		push_error("Porte de forge : modèle introuvable " + MODEL)
		return
	var m := scene.instantiate() as Node3D
	m.name = "Modele"
	add_child(m)
	_leaf_l = m.get_node_or_null(^"BattantG") as MeshInstance3D
	_leaf_r = m.get_node_or_null(^"BattantD") as MeshInstance3D
	_bar_l = m.get_node_or_null(^"BarreG") as MeshInstance3D
	_bar_r = m.get_node_or_null(^"BarreD") as MeshInstance3D
	for n: Node3D in [_leaf_l, _leaf_r, _bar_l, _bar_r]:
		if n != null:
			_rest[n] = n.transform
	_dress(m)
	_build_light()
	if vault_depth > 0.0:
		_build_vault()


## Matières : tôle (plaques rouillées), ferrures et cadre (fer forgé sombre), en triplanaire local (le fer suit le
## bombement des battants sans glisser).
func _dress(m: Node3D) -> void:
	var plate := _pbr("metal_plaques_rouille", str(look.get("plate_tint", "#6E655C")), float(look.get("plate_metal", 0.55)),
			float(look.get("tex_scale", 0.45)))
	var iron := _pbr("porte_fer_rouille", str(look.get("iron_tint", "#3A3634")), float(look.get("iron_metal", 0.75)),
			float(look.get("tex_scale", 0.45)) * 1.6)
	var frame := _pbr("porte_fer_forge", str(look.get("frame_tint", "#4A4744")), float(look.get("frame_metal", 0.8)),
			float(look.get("tex_scale", 0.45)))
	for mi: Node in m.find_children("*", "MeshInstance3D", true, false):
		var mesh := (mi as MeshInstance3D).mesh
		for i in mesh.get_surface_count():
			var src := mesh.surface_get_material(i)
			var n := src.resource_name if src != null else ""
			var mat: Material = iron
			if n == "porte_fer":
				mat = plate
			elif n == "porte_cadre":
				mat = frame
			(mi as MeshInstance3D).set_surface_override_material(i, mat)


func _pbr(folder: String, tint: String, metal: float, scale: float) -> StandardMaterial3D:
	var mat := StandardMaterial3D.new()
	var dir := TEX + folder + "/"
	mat.albedo_color = Color(tint)
	if ResourceLoader.exists(dir + "albedo.jpg"):
		mat.albedo_texture = load(dir + "albedo.jpg")
	if ResourceLoader.exists(dir + "normal.jpg"):
		mat.normal_enabled = true
		mat.normal_texture = load(dir + "normal.jpg")
		mat.normal_scale = float(look.get("normal_scale", 1.4))
	if ResourceLoader.exists(dir + "rough.jpg"):
		mat.roughness_texture = load(dir + "rough.jpg")
	if ResourceLoader.exists(dir + "metal.jpg"):
		mat.metallic_texture = load(dir + "metal.jpg")
	if ResourceLoader.exists(dir + "ao.jpg"):
		mat.ao_enabled = true
		mat.ao_texture = load(dir + "ao.jpg")
	mat.metallic = metal
	mat.roughness = float(look.get("roughness", 0.85))
	mat.uv1_triplanar = true
	mat.uv1_world_triplanar = false
	mat.uv1_scale = Vector3.ONE * scale
	mat.uv1_triplanar_sharpness = 4.0
	return mat


## Lueur de la forge derrière la porte : un fond incandescent (vu par la fente, puis par la brèche), une lumière qui
## passe par la fente et, à l'ouverture, un faisceau qui inonde l'arène.
func _build_light() -> void:
	var col := Color(str(look.get("glow_color", "#FF7A2A")))
	_back_mat = StandardMaterial3D.new()
	_back_mat.albedo_color = Color.BLACK   # éclairé : l'émission s'ajoute (en mode non éclairé, elle serait ignorée)
	_back_mat.roughness = 1.0
	_back_mat.metallic_specular = 0.0
	_back_mat.emission_enabled = true
	# fond de forge : blanc-jaune au ras du sol (le métal en fusion), rouge sombre sous la voûte
	var grad := Gradient.new()
	grad.set_color(0, col.lerp(Color("#FFE2A8"), float(look.get("core_mix", 0.55))))
	grad.set_color(1, col.darkened(0.75))
	grad.add_point(0.35, col)
	var gt := GradientTexture2D.new()
	gt.gradient = grad
	gt.fill_from = Vector2(0.5, 1.0)
	gt.fill_to = Vector2(0.5, 0.0)
	gt.width = 8
	gt.height = 64
	_back_mat.emission_texture = gt
	_back_mat.emission = Color.WHITE
	# multiplier, pas ajouter : en mode ADD (défaut) le blanc s'ajoute au dégradé et la brèche devient blanche
	_back_mat.emission_operator = BaseMaterial3D.EMISSION_OP_MULTIPLY
	_back_mat.emission_energy_multiplier = float(look.get("back_rest", 0.15))
	_back = MeshInstance3D.new()
	var q := QuadMesh.new()
	q.size = Vector2(6.2, 10.5)
	_back.mesh = q
	_back.material_override = _back_mat
	_back.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_back.set_meta(&"no_merge", true)   # la fusion du décor (Fonderie) perd les UV : fond blanc au lieu du dégradé
	add_child(_back)
	_back.position = Vector3(0.0, 5.25, -float(look.get("back_m", 2.2)))
	_glow = OmniLight3D.new()
	_glow.name = "PorteLueur"
	_glow.light_color = col
	_glow.omni_range = float(look.get("glow_range_m", 14.0))
	_glow.light_energy = float(look.get("glow_rest", 0.0))
	_glow.shadow_enabled = false
	_glow.light_volumetric_fog_energy = float(look.get("glow_fog", 1.0))
	add_child(_glow)
	_glow.position = Vector3(0.0, 3.0, 1.6)
	# lumière qui fuit sous la porte et rase le fer de bas en haut (le relief des rivets se lit même dans le noir)
	_sill = OmniLight3D.new()
	_sill.name = "PorteSeuil"
	_sill.light_color = col
	_sill.omni_range = float(look.get("sill_range_m", 7.0))
	_sill.light_energy = float(look.get("sill_rest", 0.8))
	_sill.shadow_enabled = false
	add_child(_sill)
	_sill.position = Vector3(0.0, 0.35, 0.7)
	_shaft = SpotLight3D.new()
	_shaft.light_color = col
	_shaft.spot_range = float(look.get("shaft_range_m", 26.0))
	_shaft.spot_angle = float(look.get("shaft_angle_deg", 34.0))
	_shaft.light_energy = 0.0
	_shaft.light_volumetric_fog_energy = float(look.get("shaft_fog", 2.0))
	_shaft.shadow_enabled = true
	add_child(_shaft)
	_shaft.position = Vector3(0.0, 7.5, -1.6)
	_shaft.rotation = Vector3(deg_to_rad(-18.0), 0.0, 0.0) + Vector3(0.0, PI, 0.0)


## Voûte de forge derrière la porte (arènes sans alcôve) : trois murs, un plafond, une sole, à l'ombre.
func _build_vault() -> void:
	var stone := StandardMaterial3D.new()
	stone.albedo_color = Color(str(look.get("vault_color", "#26221F")))
	stone.roughness = 1.0
	var d := vault_depth
	for spec: Array in [[Vector3(0.6, 12.4, d), Vector3(-3.95, 6.2, -d * 0.5)],
			[Vector3(0.6, 12.4, d), Vector3(3.95, 6.2, -d * 0.5)],
			[Vector3(8.5, 0.6, d), Vector3(0.0, 12.1, -d * 0.5)],
			[Vector3(8.5, 12.4, 0.6), Vector3(0.0, 6.2, -d - 0.3)],
			[Vector3(8.5, 0.1, d), Vector3(0.0, -0.04, -d * 0.5)]]:
		var b := MeshInstance3D.new()
		var bm := BoxMesh.new()
		bm.size = spec[0]
		b.mesh = bm
		b.material_override = stone
		b.set_meta(&"no_merge", true)
		add_child(b)
		b.position = spec[1]
	_back.position.z = -d + 0.35


# --- Ce que voit la caméra ------------------------------------------------------

## Point où le boss se tient à la fin de sa sortie : `exit_m` m devant le seuil, au sol (global).
func exit_point(exit_m: float) -> Vector3:
	return to_global(Vector3(0.0, 0.0, exit_m / maxf(scale.z, 0.01)))


## Point de départ du boss, derrière la porte (global).
func inside_point(inside_m: float) -> Vector3:
	return to_global(Vector3(0.0, 0.0, -inside_m / maxf(scale.z, 0.01)))


## Point visé par la caméra pendant les coups : le cœur de la porte, sous la barre (global).
func focus_point() -> Vector3:
	return to_global(Vector3(0.0, 4.2, 0.0))


## Avant de la porte (vers l'arène), à plat (global).
func forward() -> Vector3:
	var f := global_basis.z
	f.y = 0.0
	return f.normalized() if f.length() > 0.01 else Vector3.FORWARD


# --- Séquence (appelée par boss_door_arrival.gd) ---------------------------------

## Coup n° `index` (0, 1, 2…) : le fer bombe d'un coup jusqu'à `b1`/`b2` (avec un dépassement qui revient), les battants
## s'entrouvrent de `open_deg` (la barre tient : une fente incandescente apparaît), poussière du linteau, éclats de
## rouille, étincelles aux gonds, la forge s'éclaire derrière.
func strike(index: int, b1: float, b2: float, open_deg: float, glow: float) -> void:
	if broken:
		return
	var punch := float(look.get("overshoot", 1.35))
	_kill_tween()
	for leaf: MeshInstance3D in [_leaf_l, _leaf_r]:
		if leaf == null:
			continue
		var i1 := leaf.find_blend_shape_by_name(&"bombe1")
		var i2 := leaf.find_blend_shape_by_name(&"bombe2")
		if i1 >= 0:
			var set1 := func(v: float) -> void: leaf.set_blend_shape_value(i1, v)
			var t1 := _tw()
			t1.tween_method(set1, leaf.get_blend_shape_value(i1), b1 * punch, 0.06)
			t1.tween_method(set1, b1 * punch, b1, 0.45).set_trans(Tween.TRANS_ELASTIC).set_ease(Tween.EASE_OUT)
		if i2 >= 0 and b2 > leaf.get_blend_shape_value(i2):
			_tw().tween_method(func(v: float) -> void: leaf.set_blend_shape_value(i2, v), leaf.get_blend_shape_value(i2),
					b2, 0.08)
		var side := -1.0 if leaf == _leaf_l else 1.0
		var rest: Transform3D = _rest[leaf]
		var ang := deg_to_rad(open_deg) * side
		var t2 := _tw()
		t2.tween_property(leaf, "transform", Transform3D(rest.basis.rotated(Vector3.UP, ang * 2.2), rest.origin), 0.05)
		t2.tween_property(leaf, "transform", Transform3D(rest.basis.rotated(Vector3.UP, ang), rest.origin), 0.5) \
				.set_trans(Tween.TRANS_ELASTIC).set_ease(Tween.EASE_OUT)
	# la barre plie avec les battants
	for bar: MeshInstance3D in [_bar_l, _bar_r]:
		if bar == null:
			continue
		var rest_b: Transform3D = _rest[bar]
		var bend := deg_to_rad(open_deg * 0.8) * (1.0 if bar == _bar_l else -1.0)
		_tw().tween_property(bar, "transform", Transform3D(rest_b.basis.rotated(Vector3.UP, bend),
				rest_b.origin + Vector3(0.0, 0.0, 0.05 * b1)), 0.08)
	_flare(glow, 0.06, 0.5)
	_dust(index)


## Le battant gauche est arraché et tombe à plat dans l'arène, le droit s'ouvre et pend de travers, les demi-barres
## volent, la forge inonde la brèche (faisceau, vapeur, braises). `fall_s` : durée de la chute (le choc au sol est
## joué par l'arrivée à ce moment-là).
func burst(fall_s: float) -> void:
	broken = true
	_kill_tween()
	for leaf: MeshInstance3D in [_leaf_l, _leaf_r]:
		if leaf == null:
			continue
		var i2 := leaf.find_blend_shape_by_name(&"bombe2")
		if i2 >= 0:
			_tw().tween_method(func(v: float) -> void: leaf.set_blend_shape_value(i2, v), leaf.get_blend_shape_value(i2),
					1.0, 0.07)
	if _leaf_l != null:
		var tl := _tw()
		tl.tween_property(_leaf_l, "transform", _torn_pose(fall_s, 0.25), fall_s * 0.25).set_ease(Tween.EASE_OUT)
		tl.tween_property(_leaf_l, "transform", _torn_pose(fall_s, 1.0), fall_s * 0.75) \
				.set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	if _leaf_r != null:
		var rest: Transform3D = _rest[_leaf_r]
		var swing := deg_to_rad(float(look.get("hang_deg", 68.0)))
		var hang := Transform3D(rest.basis.rotated(Vector3.UP, swing).rotated(Vector3.FORWARD, deg_to_rad(-4.0)),
				rest.origin + Vector3(0.0, -0.35, 0.0))
		_tw().tween_property(_leaf_r, "transform", hang, 0.55).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	for bar: MeshInstance3D in [_bar_l, _bar_r]:
		if bar == null:
			continue
		var s := -1.0 if bar == _bar_l else 1.0
		var rest_b: Transform3D = _rest[bar]
		var flung := Transform3D(rest_b.basis.rotated(Vector3.FORWARD, s * 2.4).rotated(Vector3.UP, s * 0.6),
				rest_b.origin + Vector3(s * 2.8, -3.1, 3.2 + s * 0.6))
		_tw().tween_property(bar, "transform", flung, fall_s * 0.7).set_trans(Tween.TRANS_QUAD).set_ease(Tween.EASE_IN)
	_flare(float(look.get("burst_glow", 9.0)), 0.05, 0.0)
	_tw().tween_property(_shaft, "light_energy", float(look.get("shaft_energy", 6.0)), 0.25)
	var parent := get_parent()
	var at := to_global(Vector3(0.0, 3.0, 0.6))
	var fwd := forward()
	FxBursts.emit(parent, FxBursts.SCRAP, at, (fwd + Vector3.UP * 0.5).normalized(), Color("#5A524A"), 14, 1.5, 1.6, 1.2)
	FxBursts.emit(parent, FxBursts.SPARKS, to_global(Vector3(0.0, 3.3, 0.4)), fwd, Color("#FFB45A"), 28, 1.4, 1.3, 1.2)
	var steam := Color(str(look.get("steam_color", "#C9C4BC")))
	for k in 3:
		FxBursts.emit(parent, FxBursts.SMOKE, to_global(Vector3((k - 1) * 1.8, 1.2 + k * 1.6, 0.4)),
				(fwd + Vector3.UP * 0.25).normalized(), steam, 10, 2.2, 2.4, 2.0, 40.0)
	FxBursts.emit(parent, FxBursts.EMBERS, to_global(Vector3(0.0, 4.0, 0.5)), fwd,
			Color(str(look.get("glow_color", "#FF7A2A"))), 20, 2.0, 1.4, 1.8, 70.0)


## Pose du battant arraché à la part `k` de sa chute : il part en avant, bascule et finit à plat sur la dalle.
func _torn_pose(_fall_s: float, k: float) -> Transform3D:
	var rest: Transform3D = _rest[_leaf_l]
	var land := float(look.get("leaf_land_m", 2.2))
	var tilt := lerpf(0.0, PI * 0.5, k) if k >= 1.0 else lerpf(0.0, 0.35, k / 0.25)
	var b := rest.basis.rotated(Vector3.RIGHT, tilt).rotated(Vector3.UP, deg_to_rad(-9.0) * k)
	var o := rest.origin + Vector3(0.6 * k, (0.25 if k < 1.0 else 0.18), (land if k >= 1.0 else 0.9 * k / 0.25))
	return Transform3D(b, o)


## Choc du battant à plat sur la dalle : poussière et éclats sur toute sa longueur (global : appelé par l'arrivée).
func leaf_landed() -> void:
	if _leaf_l == null:
		return
	var parent := get_parent()
	var dust := Color(str(look.get("dust_color", "#7C766C")))
	for k in 5:
		var p := _leaf_l.to_global(Vector3(1.6, 0.0, 0.0)).lerp(_leaf_l.to_global(Vector3(1.6, 9.5, 0.0)), k / 4.0)
		p.y = global_position.y + 0.1
		var out := Vector3(cos(k * GOLDEN), 0.0, sin(k * GOLDEN))
		FxBursts.emit(parent, FxBursts.SMOKE, p, (out + Vector3.UP * 0.4).normalized(), dust, 8, 1.8, 2.0, 1.4, 70.0)
		FxBursts.emit(parent, FxBursts.DEBRIS, p, (Vector3.UP + out * 0.5).normalized(), Color("#8E887E"), 10, 1.0, 1.3)


## Pose « enfoncée » d'emblée (deuxième venue du Contremaître dans la partie) : battant au sol, l'autre qui pend.
func show_broken() -> void:
	broken = true
	_kill_tween()
	if _leaf_l != null:
		_leaf_l.transform = _torn_pose(1.0, 1.0)
	if _leaf_r != null:
		var rest: Transform3D = _rest[_leaf_r]
		_leaf_r.transform = Transform3D(rest.basis.rotated(Vector3.UP, deg_to_rad(float(look.get("hang_deg", 68.0))))
				.rotated(Vector3.FORWARD, deg_to_rad(-4.0)), rest.origin + Vector3(0.0, -0.35, 0.0))
	for bar: MeshInstance3D in [_bar_l, _bar_r]:
		if bar != null:
			bar.visible = false
	_back_mat.emission_energy_multiplier = float(look.get("back_open", 2.5))


## Remet la porte intacte (Entraînement : chaque invocation rejoue l'entrée complète).
func repair() -> void:
	broken = false
	_kill_tween()
	for n: Node3D in _rest:
		n.transform = _rest[n]
		n.visible = true
	for leaf: MeshInstance3D in [_leaf_l, _leaf_r]:
		if leaf == null:
			continue
		for i in leaf.get_blend_shape_count():
			leaf.set_blend_shape_value(i, 0.0)
	_back_mat.emission_energy_multiplier = float(look.get("back_rest", 0.15))
	_glow.light_energy = float(look.get("glow_rest", 0.0))
	_sill.light_energy = float(look.get("sill_rest", 0.8))
	_shaft.light_energy = 0.0


## La lumière retombe après l'entrée (faisceau éteint, fond qui reste rouge sombre).
func settle(seconds: float) -> void:
	var tw := create_tween().set_parallel(true)
	tw.tween_property(_shaft, "light_energy", float(look.get("shaft_rest", 1.2)), seconds)
	tw.tween_property(_glow, "light_energy", float(look.get("glow_open_rest", 2.0)), seconds)


func _flare(energy: float, rise_s: float, settle_k: float) -> void:
	var back_peak := float(look.get("back_peak", 4.0)) * clampf(energy / 6.0, 0.3, 1.5)
	var tg := _tw()
	tg.tween_property(_glow, "light_energy", energy, rise_s)
	var ts := _tw()
	ts.tween_property(_sill, "light_energy", energy * float(look.get("sill_k", 0.9)), rise_s)
	ts.tween_property(_sill, "light_energy", maxf(energy * 0.35, float(look.get("sill_rest", 0.8))), 0.7)
	var tb := _tw()
	tb.tween_property(_back_mat, "emission_energy_multiplier", back_peak, rise_s)
	if settle_k > 0.0:
		tg.tween_property(_glow, "light_energy", energy * settle_k, 0.6)
		tb.tween_property(_back_mat, "emission_energy_multiplier", back_peak * settle_k, 0.6)
	else:
		tb.tween_property(_back_mat, "emission_energy_multiplier", float(look.get("back_open", 2.5)), 0.8)


## Poussière qui tombe du linteau, éclats de rouille, étincelles aux gonds (plus forts à chaque coup).
func _dust(index: int) -> void:
	var parent := get_parent()
	var k := 1.0 + 0.45 * index
	var dust := Color(str(look.get("dust_color", "#7C766C")))
	var fwd := forward()
	for j in 3:
		var a := float(_fx_i) * GOLDEN
		_fx_i += 1
		var x := sin(a) * 2.4
		if j == 0:
			FxBursts.emit(parent, FxBursts.SMOKE, to_global(Vector3(x, 9.5, 0.6)), (Vector3.DOWN + fwd * 0.4).normalized(),
					dust.darkened(0.35), roundi(2 * k), 0.5, 2.2, 1.8, 30.0)
		FxBursts.emit(parent, FxBursts.DEBRIS, to_global(Vector3(x * 0.8, 8.0 + cos(a) * 1.5, 0.4)),
				(fwd + Vector3.DOWN * 0.3).normalized(), Color("#8E887E"), roundi(6 * k), 0.6, 1.0)
	FxBursts.emit(parent, FxBursts.SCRAP, to_global(Vector3(0.0, 3.6, 0.4)), (fwd + Vector3.UP * 0.3).normalized(),
			Color("#6B4A33"), roundi(6 * k), 0.8, 1.2)
	for s: float in [-1.0, 1.0]:
		for z: float in [1.4, 5.0]:
			FxBursts.emit(parent, FxBursts.SPARKS, to_global(Vector3(HINGE_X * s * 0.98, z, 0.3)), (fwd - Vector3(s, 0, 0)).normalized(),
					Color("#FFB45A"), roundi(4 * k), 0.7, 1.0)


func _kill_tween() -> void:
	for t in _tweens:
		if t.is_valid():
			t.kill()
	_tweens.clear()


## Nouvelle piste d'animation (une par pièce : elles jouent en même temps, chacune enchaîne ses étapes).
func _tw() -> Tween:
	var t := create_tween()
	_tweens.append(t)
	return t
