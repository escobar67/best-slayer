extends Node3D
## Présentation de la Foreuse du Débordement : « La Remontée », un carottier gothique (direction validée le 2026-12-16).
## Modèle Blender `prp_foreuse_carottier.glb` (tools/blender/pvp/build_foreuse.py), pièces animées ici :
## - la COURONNE tourne (plus vite sous pression), vibre et crache des jets de vapeur au-delà de `vibration_from` ;
## - la CAROTTE monte par crans de `core_min_m` (pression 0) à `core_max_m` (pression ≥ 1 : débordement) : sa hauteur
##   dit le niveau, sans HUD et sans couleur ; ses joints laissent passer la lumière de la Faille, de plus en plus fort ;
## - les PV se lisent sur la COQUE : plaques de cuivre arrachées ou pendantes, fissures qui rougeoient, fumée noire,
##   braises ; à 0 PV la couronne s'incline et la carotte casse.
## Aucune règle ici : la Foreuse (`foreuse.gd`) pousse `set_pressure` et `set_health_ratio`, c'est tout.
## Réglages : `pvp.json > modes > debordement > foreuse_look`. Matières : textures CC0 de `assets/textures/pbr/`.
##
## Exemple :
##   var look := ForeuseLook.new()
##   add_child(look)
##   look.build(cfg)
##   look.set_pressure(0.5)        # la carotte monte à mi-hauteur
##   look.set_health_ratio(0.4)    # plaques arrachées, fumée, braises

const DangerPalette := preload("res://src/core/danger_palette.gd")
const FonderieDecor := preload("res://src/levels/fonderie/fonderie_decor.gd")
const METAL_SHADER := preload("res://assets/shaders/foreuse_metal.gdshader")
const CORE_SHADER := preload("res://assets/shaders/foreuse_carotte.gdshader")
const PvpFurniture := preload("res://src/levels/pvp/pvp_furniture.gd")
const FAILLE_SHADER := preload("res://assets/shaders/foreuse_faille.gdshader")
## Matière de la fonte de la couronne (mêmes réglages que « fonte », chaleur en plus).
const CROWN_IRON := "fonte_couronne"
const DEFAULT_MODEL := "res://assets/models/pvp/prp_foreuse_carottier.glb"
const PBR := "res://assets/textures/pbr/"
## Textures CC0 de chaque matière du modèle (dossier de `assets/textures/pbr/`).
const MATERIAL_TEXTURES := {"fonte": "porte_fer_forge", "cuivre": "porte_fer_rouille", "jauge": "porte_fer_rouille", "acier": "metal_plaques_rouille",
	"pierre": "sol_dalles_chateau", "deblais": "sol_dalles_cour", "roche": "sol_dalles_cour"}

## Réglages (`foreuse_look`).
var cfg: Dictionary = {}
## Pression demandée (monstres vivants / seuil de débordement).
var pressure := 0.0
## PV restants (0 à 1).
var health_ratio := 1.0
## Cran courant de la carotte (0 à `core_notches`).
var notch := 0
## Nombre de plaques arrachées.
var torn := 0
## Vrai une fois la Foreuse tombée.
var collapsed := false
## Plaques de coque, dans l'ordre d'arrachement.
var plates: Array[Node3D] = []
## Tronçons de la carotte, du sommet vers le bas.
var segments: Array[Node3D] = []

var _crown: Node3D
var _core: Node3D
var _static: Node3D
var _mats := {}
var _plate_rest: Array[Transform3D] = []
var _plate_t: Array[float] = []
var _segment_rest: Array[Transform3D] = []
var _core_h := 1.0
var _jolt := 0.0
var _flash := 0.0
var _time := 0.0
var _collapse_t := 0.0
var _faille_light: OmniLight3D
var _pit_light: OmniLight3D
## Pylônes (étriers), leurs flèches et leurs cerclages-jauge (par niveau : 25, 50, 75, 100 %).
var _stirrups: Array[Node3D] = []
var _spires: Array[Node3D] = []
var _stirrup_rest: Array[Transform3D] = []
var _spire_rest: Array[Transform3D] = []
var _spire_t: Array[float] = []
var _lean_t := 0.0
var _gauge_glow: Array[float] = []
var _column: CPUParticles3D
var _plume: CPUParticles3D
var _chips: CPUParticles3D
var _heat_light: OmniLight3D
var _steam: CPUParticles3D
var _pit_glow: CPUParticles3D
var _jets: Array[CPUParticles3D] = []
var _smokes: Array[CPUParticles3D] = []
var _embers: CPUParticles3D
var _burst: CPUParticles3D


# --- Règles d'aspect (pures, testées) -------------------------------------------------------------

## Hauteur (m) du sommet de la carotte au cran `p_notch`. Exemple (1 → 6 m, 10 crans) : cran 5 → 3,5 m.
static func notch_height(p_notch: int, c: Dictionary) -> float:
	var n := maxi(1, int(c.get("core_notches", 10)))
	return lerpf(float(c.get("core_min_m", 1.0)), float(c.get("core_max_m", 6.0)), clampf(float(p_notch) / float(n), 0.0, 1.0))


## Cran visé pour `p_pressure`, depuis le cran `current` : monte dès qu'un cran est franchi, ne redescend que
## `notch_hysteresis` cran plus bas (pas de va-et-vient quand un monstre meurt et qu'un autre arrive). Pure.
## Exemple (10 crans, hystérésis 0,35) : pression 0,52 depuis 4 → 5 ; pression 0,48 depuis 5 → 5 ; 0,44 depuis 5 → 4.
static func notch_for(p_pressure: float, current: int, c: Dictionary) -> int:
	var n := maxi(1, int(c.get("core_notches", 10)))
	var x := clampf(p_pressure, 0.0, 1.0) * float(n)
	var up := floori(x + 0.0001)
	if up > current:
		return mini(up, n)
	var down := ceili(x + float(c.get("notch_hysteresis", 0.35)) - 0.0001) - 1
	return clampi(down, 0, current) if down < current else current


## Hauteur visée (m) du sommet de la carotte pour une pression, sans hystérésis. Exemple : 0 → 1 m, ≥ 1 → 6 m.
static func core_height(p_pressure: float, c: Dictionary) -> float:
	return notch_height(notch_for(p_pressure, 0, c), c)


## Vitesse de rotation de la couronne (tours par seconde) : `spin_idle_tps` à vide, `spin_max_tps` au débordement.
static func spin_tps(p_pressure: float, c: Dictionary) -> float:
	return lerpf(float(c.get("spin_idle_tps", 0.04)), float(c.get("spin_max_tps", 0.22)), clampf(p_pressure, 0.0, 1.0))


## Usure de la coque (0 = neuve, 1 = à nu) : 0 au-dessus de `wear_start` de PV, 1 sous `wear_full`.
## Exemple (0,9 → 0,15) : 100 % → 0 ; 40 % → 0,67 ; 0 % → 1.
static func wear(p_health_ratio: float, c: Dictionary) -> float:
	var a := float(c.get("wear_start", 0.9))
	var b := float(c.get("wear_full", 0.15))
	return clampf((a - p_health_ratio) / maxf(a - b, 0.001), 0.0, 1.0)


## Nombre de plaques arrachées sur `count` pour ce niveau de PV. Exemple (24 plaques) : 100 % → 0, 40 % → 16, 0 % → 24.
static func torn_plates(p_health_ratio: float, count: int, c: Dictionary) -> int:
	return clampi(roundi(wear(p_health_ratio, c) * float(count)), 0, count)


## Nombre de foyers de fumée noire allumés (seuils de PV `smoke_at`). Exemple ([0,7 ; 0,4 ; 0,2]) : 40 % → 2.
static func smoke_level(p_health_ratio: float, c: Dictionary) -> int:
	var n := 0
	for at: Variant in c.get("smoke_at", [0.7, 0.4, 0.2]):
		if p_health_ratio <= float(at):
			n += 1
	return n


## Nombre de cerclages-jauge allumés sur les pylônes pour une carotte à `core_m` m : un par fraction `gauge_at` de la
## course franchie. Exemple (1 → 6 m ; 25, 50, 75, 100 %) : 3,5 m → 2 ; 6 m → 4.
static func gauge_lit(core_m: float, c: Dictionary) -> int:
	var lo := float(c.get("core_min_m", 1.0))
	var hi := float(c.get("core_max_m", 6.0))
	var n := 0
	for f: Variant in c.get("gauge_at", [0.25, 0.5, 0.75, 1.0]):
		if core_m >= lerpf(lo, hi, float(f)) - 0.01:
			n += 1
	return n


## Vrai quand la moitié déborde (pression ≥ 1) : état distinct du simple « 100 % » (pulsation, panache, éclats).
static func is_overflowing(p_pressure: float) -> bool:
	return p_pressure >= 1.0


## Palier de silhouette pour ce niveau de PV (seuils `silhouette_at`) : 0 intacte, 1 une flèche brisée, 2 deux flèches,
## 3 un pylône tordu en plus. Exemple ([0,75 ; 0,5 ; 0,25]) : 60 % → 1 ; 20 % → 3.
static func silhouette_stage(p_health_ratio: float, c: Dictionary) -> int:
	var n := 0
	for at: Variant in c.get("silhouette_at", [0.75, 0.5, 0.25]):
		if p_health_ratio <= float(at):
			n += 1
	return n


## Énergie de la lumière de la Faille dans les joints : de `faille_energy[0]` (pression 0) à `[1]` (débordement).
static func faille_energy(p_pressure: float, c: Dictionary) -> float:
	var e: Array = c.get("faille_energy", [0.35, 3.0])
	var k := clampf(p_pressure, 0.0, 1.0)
	return lerpf(float(e[0]), float(e[1]), k)


# --- Construction ----------------------------------------------------------------------------------

## Charge le modèle et pose matières, lumières et particules. Faux si le modèle manque (rien n'est construit).
func build(p_cfg: Dictionary) -> bool:
	cfg = p_cfg
	name = "Carottier"
	var path := str(cfg.get("model", DEFAULT_MODEL))
	if not ResourceLoader.exists(path):
		push_warning("Foreuse : modèle absent (%s)" % path)
		return false
	var scene := (load(path) as PackedScene).instantiate() as Node3D
	_static = Node3D.new()
	_static.name = "Fixe"
	add_child(_static)
	_crown = Node3D.new()
	_crown.name = "Couronne"
	add_child(_crown)
	_core = Node3D.new()
	_core.name = "Carotte"
	add_child(_core)
	var jets: Array[Vector3] = []
	var plate_nodes := {}
	var segment_nodes := {}
	for child: Node in scene.get_children():
		var n := str(child.name)
		if n.begins_with("jet_"):
			jets.append((child as Node3D).position)
			continue
		var mi := child as MeshInstance3D
		if mi == null:
			continue
		scene.remove_child(mi)
		mi.owner = null
		_dress(mi)
		if n == "couronne":
			_crown.add_child(mi)
		elif n.begins_with("plaque_"):
			_crown.add_child(mi)
			mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			plate_nodes[n] = mi
		elif n.begins_with("carotte_") or n == "faille":
			_core.add_child(mi)
			if n == "faille":
				mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
			else:
				segment_nodes[n] = mi
		else:
			_static.add_child(mi)
	scene.free()
	# Pylônes : la flèche et les cerclages-jauge suivent leur étrier (flèche brisée, pylône tordu)
	for i in 8:
		var st := _static.get_node_or_null("etrier_%d" % i) as Node3D
		if st == null:
			break
		_stirrups.append(st)
		_stirrup_rest.append(st.transform)
		var sp := _static.get_node_or_null("fleche_%d" % i) as Node3D
		if sp != null:
			_reparent(sp, st)
			_spires.append(sp)
			_spire_rest.append(sp.transform)
			_spire_t.append(0.0)
		for level in 4:
			var g := _static.get_node_or_null("jauge_%d_%d" % [i, level]) as Node3D
			if g != null:
				_reparent(g, st)
				if level == 3 and sp != null:
					_reparent(g, sp)
	_gauge_glow.resize(4)
	_gauge_glow.fill(0.0)
	var names := plate_nodes.keys()
	names.sort()
	# Ordre d'arrachement : fixe (même machine pour les deux équipes), bien réparti autour de la couronne
	var order: Array = []
	var step := 7
	for i in names.size():
		order.append(names[(i * step) % names.size()] if names.size() % step != 0 else names[i])
	for n: String in order:
		plates.append(plate_nodes[n])
		_plate_rest.append((plate_nodes[n] as Node3D).transform)
		_plate_t.append(0.0)
	names = segment_nodes.keys()
	names.sort()
	for n: String in names:
		segments.append(segment_nodes[n])
		_segment_rest.append((segment_nodes[n] as Node3D).transform)
	_core_h = notch_height(0, cfg)
	_build_lights()
	_build_particles(jets)
	_apply(0.0)
	return true


static func _reparent(node: Node3D, to: Node3D) -> void:
	var world := node.transform
	node.get_parent().remove_child(node)
	to.add_child(node)
	node.transform = to.transform.affine_inverse() * world


## Pression de la moitié (monstres vivants / seuil) : la carotte suit par crans.
func set_pressure(p_ratio: float) -> void:
	pressure = maxf(p_ratio, 0.0)


## PV restants (0 à 1) : l'usure de la coque suit. `snap` : sans animation (état posé d'un coup, captures et tests).
func set_health_ratio(p_ratio: float, snap := false) -> void:
	health_ratio = clampf(p_ratio, 0.0, 1.0)
	var want := torn_plates(health_ratio, plates.size(), cfg)
	torn = want
	if snap:
		for i in plates.size():
			_plate_t[i] = 1.0 if i < torn else 0.0
		var stage := silhouette_stage(health_ratio, cfg)
		for i in _spire_t.size():
			_spire_t[i] = 1.0 if _spire_broken(i, stage) else 0.0
		_lean_t = 1.0 if stage >= 3 else 0.0


## Vrai si la flèche du pylône `index` est brisée au palier `stage` : la première tombe au palier 1, la deuxième au 2
## (ordre `silhouette_spires`, indices de pylône).
func _spire_broken(index: int, stage: int) -> bool:
	var order: Array = cfg.get("silhouette_spires", [1, 2])
	for k in mini(stage, order.size()):
		if int(order[k]) == index:
			return true
	return false


## Coup d'un héros adverse : gerbe d'étincelles et bouffée de chaleur (jamais un éclat blanc).
func hit() -> void:
	_flash = 1.0
	if _burst != null:
		_burst.restart()
		_burst.emitting = true


## La Foreuse tombe : la couronne s'incline, la carotte casse, la Faille s'éteint. `snap` : pose finale d'un coup.
func collapse(snap := false) -> void:
	if collapsed:
		return
	collapsed = true
	_collapse_t = 1.0 if snap else 0.0
	if snap:
		_spire_t.fill(1.0)


## Hauteur actuelle (m) du sommet de la carotte au-dessus du sol.
func core_top_m() -> float:
	return lerpf(_core_h, minf(_core_h, float(cfg.get("collapse_core_m", 2.3))), _ease(_collapse_t)) if collapsed else _core_h


## Vrai si la plaque `index` (ordre d'arrachement) est arrachée.
func is_plate_torn(index: int) -> bool:
	return index < torn


func _process(delta: float) -> void:
	tick(delta)


## Avance l'animation de `delta` s (appelé par `_process` ; direct dans les tests et les captures).
func tick(delta: float) -> void:
	if _crown == null:
		return
	_time += delta
	_flash = maxf(0.0, _flash - delta * 3.0)
	_jolt = maxf(0.0, _jolt - delta / maxf(float(cfg.get("jolt_s", 0.45)), 0.01))
	if collapsed:
		_collapse_t = minf(1.0, _collapse_t + delta / maxf(float(cfg.get("collapse_s", 1.6)), 0.01))
	else:
		var next := notch_for(pressure, notch, cfg)
		if next > notch:
			_jolt = 1.0
		notch = next
		var target := notch_height(notch, cfg)
		var rate := float(cfg.get("core_max_m", 6.0)) - float(cfg.get("core_min_m", 1.0))
		_core_h = move_toward(_core_h, target, delta * rate / maxf(float(cfg.get("notch_rise_s", 0.3)) * float(cfg.get("core_notches", 10)), 0.01))
		_crown.rotate_y(TAU * (spin_tps(pressure, cfg) + 0.25 * _jolt) * float(cfg.get("spin_dir", 1.0)) * delta)
	for i in plates.size():
		var goal := 1.0 if i < torn else 0.0
		_plate_t[i] = move_toward(_plate_t[i], goal, delta / maxf(float(cfg.get("plate_tear_s", 0.7)), 0.01))
	var stage := silhouette_stage(health_ratio, cfg)
	var break_s := maxf(float(cfg.get("silhouette_break_s", 0.8)), 0.01)
	for i in _spire_t.size():
		_spire_t[i] = move_toward(_spire_t[i], 1.0 if (collapsed or _spire_broken(i, stage)) else 0.0, delta / break_s)
	_lean_t = move_toward(_lean_t, 1.0 if stage >= 3 else 0.0, delta / break_s)
	var lit := gauge_lit(_core_h, cfg)
	for level in _gauge_glow.size():
		_gauge_glow[level] = move_toward(_gauge_glow[level], 1.0 if (level < lit and not collapsed) else 0.0, delta * 4.0)
	_apply(delta)


# --- Interne ---------------------------------------------------------------------------------------

func _apply(_delta: float) -> void:
	var k := clampf(pressure, 0.0, 1.0)
	var w := wear(health_ratio, cfg)
	var dead := _ease(_collapse_t)
	# Carotte : hauteur, tronçons enterrés masqués, cassure à l'effondrement
	var top_model := float(cfg.get("core_model_top_m", 6.0))
	# effondrement : la carotte retombe dans son puits jusqu'à `collapse_core_m` (son moignon cassé repose sur la couronne)
	var core_top := lerpf(_core_h, minf(_core_h, float(cfg.get("collapse_core_m", 2.3))), dead)
	_core.position.y = core_top - top_model
	for i in segments.size():
		var s := segments[i]
		s.transform = _segment_rest[i]
		s.visible = _core.position.y + _segment_rest[i].origin.y < top_model
		if dead > 0.0 and i < int(cfg.get("collapse_broken_segments", 2)):
			var lean := deg_to_rad(float(cfg.get("collapse_core_lean_deg", 38.0))) * dead * (1.0 + 0.5 * float(i == 0))
			var slide := float(cfg.get("collapse_core_slide_m", 0.3))
			s.transform = Transform3D(Basis(Vector3(0.3, 0, 1).normalized(), lean), Vector3(slide * dead * float(2 - i), -0.25 * dead, 0.0)) * _segment_rest[i]
	var column := _core.get_node_or_null("faille") as Node3D
	if column != null:
		column.visible = not collapsed   # Faille éteinte : sans sa lumière, la colonne intérieure ne se montre pas
	# Couronne : vibration au-delà du seuil, à-coup de cran, inclinaison à l'effondrement
	var vib_from := float(cfg.get("vibration_from", 0.8))
	var vib := clampf((k - vib_from) / maxf(1.0 - vib_from, 0.001), 0.0, 1.0) * float(cfg.get("vibration_m", 0.018)) * (1.0 - dead)
	_crown.position = Vector3(sin(_time * 47.0) * vib, -0.05 * _jolt * sin(_jolt * PI) - float(cfg.get("collapse_sink_m", 0.55)) * dead, cos(_time * 53.0) * vib)
	var tilt := deg_to_rad(float(cfg.get("collapse_tilt_deg", 14.0))) * dead
	var yaw := _crown.rotation.y
	_crown.basis = Basis(Vector3(0, 0, 1), tilt) * Basis(Vector3.UP, yaw)
	# Plaques : charnière haute, la plaque se décolle, pend (une sur trois) ou tombe
	var hang_every := maxi(2, int(cfg.get("plate_hang_every", 3)))
	for i in plates.size():
		var t := _plate_t[i]
		var p := plates[i]
		if t <= 0.0:
			p.transform = _plate_rest[i]
			p.visible = true
			continue
		var hangs := i % hang_every == 0
		var open := deg_to_rad(float(cfg.get("plate_hang_deg", 58.0)) if hangs else 85.0) * _ease(minf(t * 1.6, 1.0))
		var twist := (0.35 if i % 2 == 0 else -0.3) * _ease(t)
		var local := Transform3D(Basis(Vector3(0, 0, 1), open) * Basis(Vector3(0, 1, 0), twist), Vector3.ZERO)
		var xf := _plate_rest[i] * local
		if not hangs:
			var fall := maxf(0.0, t - 0.45) / 0.55
			xf.origin += Vector3(0.0, -2.2 * fall * fall, 0.0) + _plate_rest[i].basis.x * 0.5 * fall
		p.transform = xf
		p.visible = hangs or t < 1.0
	# Silhouette : flèches brisées (elles basculent et pendent au bord du chapeau), pylône tordu vers l'extérieur
	for i in _spires.size():
		var t := _ease(_spire_t[i])
		# la flèche bascule vers l'extérieur, tombe et reste couchée au pied du pylône : le chapeau nu se lit de loin
		var hang := deg_to_rad(float(cfg.get("silhouette_spire_deg", 97.0))) * _ease(minf(_spire_t[i] * 2.0, 1.0))
		var fall := float(cfg.get("silhouette_spire_drop_m", 4.95)) * t * t
		_spires[i].transform = _spire_rest[i] * Transform3D(Basis(Vector3(0, 0, 1), -hang) * Basis(Vector3(1, 0, 0), 0.5 * t),
			Vector3(1.0 * t, -fall, 0.25 * t))
	var lean_i := int(cfg.get("silhouette_lean_stirrup", 1))
	# effondrement : la machine s'ouvre, chaque pylône verse vers l'extérieur (`collapse_splay_deg`, un angle par pylône)
	var splay: Array = cfg.get("collapse_splay_deg", [5.0, 11.0, 7.0])
	for i in _stirrups.size():
		var lean := deg_to_rad(float(cfg.get("silhouette_lean_deg", 9.0))) * _ease(_lean_t) if i == lean_i else 0.0
		if dead > 0.0 and not splay.is_empty():
			lean = maxf(lean, deg_to_rad(float(splay[i % splay.size()])) * dead)
		_stirrups[i].transform = _stirrup_rest[i] * Transform3D(Basis(Vector3(0, 0, 1), -lean) * Basis(Vector3(0, 1, 0), lean * 0.6), Vector3.ZERO)
	# Débordement : la lumière pulse, un panache violet sort du sommet, des éclats tombent
	var over := is_overflowing(pressure) and not collapsed
	var pulse := 1.0 + (float(cfg.get("overflow_pulse", 0.4)) * sin(_time * TAU * float(cfg.get("overflow_pulse_hz", 1.6))) if over else 0.0)
	for level in _gauge_glow.size():
		var gm := _mats.get("jauge%d" % level) as ShaderMaterial
		if gm != null:
			gm.set_shader_parameter("glow", _gauge_glow[level] * float(cfg.get("gauge_glow", 2.2)) * (pulse if over else 1.0))
	if _plume != null:
		_plume.emitting = over
		_plume.position.y = _core_h + 0.2
	if _chips != null:
		_chips.emitting = over
		_chips.position.y = _core_h - 0.3
	# Matières : chaleur des fissures de la fonte, lumière de la Faille
	var heat_from := float(cfg.get("heat_from", 0.25))
	var heat := clampf((w - heat_from) / maxf(1.0 - heat_from, 0.001), 0.0, 1.0)
	var flicker := 0.85 + 0.15 * sin(_time * 9.0) * sin(_time * 3.7)
	if _mats.has(CROWN_IRON):
		(_mats[CROWN_IRON] as ShaderMaterial).set_shader_parameter("heat", clampf(heat * float(cfg.get("heat_max", 0.8)) * (1.0 - 0.5 * dead) + 0.2 * _flash, 0.0, 1.0))
	var fe := faille_energy(pressure, cfg) * (1.0 - dead) * (1.0 + 0.35 * _jolt) * pulse
	for key: String in ["roche", "faille"]:
		if _mats.has(key):
			(_mats[key] as ShaderMaterial).set_shader_parameter("faille_energy", fe)
	if _faille_light != null:
		# la lumière MONTE avec la carotte : elle éclaire le sol à vide, puis les pylônes à mesure que la colonne sort
		var le: Array = cfg.get("light_energy", [0.5, 3.2])
		_faille_light.light_energy = lerpf(float(le[0]), float(le[1]), k) * (1.0 - dead) * (1.0 + 0.3 * _jolt) * pulse
		_faille_light.position = Vector3(0.0, maxf(_core_h - 0.6, 1.4), 0.0)
		_faille_light.visible = _faille_light.light_energy > 0.01
	if _pit_light != null:
		# lueur du puits : présente dès la pression 0 (la Faille est sous la machine), un peu plus forte ensuite
		_pit_light.light_energy = float(cfg.get("pit_light_energy", 2.4)) * (1.0 + 0.4 * k) * (1.0 - dead) * (0.95 + 0.05 * sin(_time * 1.7))
		_pit_light.visible = _pit_light.light_energy > 0.01
	if _pit_glow != null:
		_pit_glow.emitting = not collapsed
		_pit_glow.visible = dead < 1.0   # Faille éteinte : plus aucune brume violette sur l'épave
	if _heat_light != null:
		_heat_light.light_energy = (float(cfg.get("heat_light_energy", 1.6)) * heat * flicker + 1.2 * _flash)
		_heat_light.visible = _heat_light.light_energy > 0.01
	# Particules
	if _steam != null:
		_steam.speed_scale = 0.7 + 0.9 * k
		_steam.emitting = not collapsed
	var jets_on := k >= float(cfg.get("jets_from", 0.8)) and not collapsed
	for j in _jets:
		j.emitting = jets_on
	var lvl := maxi(smoke_level(health_ratio, cfg), _smokes.size() if collapsed else 0)
	for i in _smokes.size():
		_smokes[i].emitting = i < lvl
	if _column != null:
		_column.emitting = lvl > 0
	if _embers != null:
		_embers.emitting = health_ratio <= float(cfg.get("embers_at", 0.5))


static func _ease(t: float) -> float:
	return t * t * (3.0 - 2.0 * t)


## Pose la matière PBR de chaque surface (nom du matériau Blender → `foreuse_look.materials.<nom>`).
func _dress(mi: MeshInstance3D) -> void:
	for s in mi.mesh.get_surface_count():
		var src := mi.mesh.surface_get_material(s)
		var key := str(src.resource_name) if src != null else "fonte"
		if key == "fonte" and str(mi.name) == "couronne":
			key = CROWN_IRON   # seule la coque de la couronne rougeoie avec l'usure
		if key == "jauge":
			key = "jauge%s" % str(mi.name).get_slice("_", 2)   # un matériau par niveau de jauge
		mi.set_surface_override_material(s, _material(key))


func _material(key: String) -> Material:
	if _mats.has(key):
		return _mats[key]
	var m := ShaderMaterial.new()
	var base := "fonte" if key == CROWN_IRON else ("jauge" if key.begins_with("jauge") else key)
	var p: Dictionary = (cfg.get("materials", {}) as Dictionary).get(base, {})
	var faille_col := DangerPalette.role_color("rift")
	if key == "faille":
		m.shader = FAILLE_SHADER
		m.set_shader_parameter("faille_color", faille_col)
	else:
		m.shader = CORE_SHADER if key == "roche" else METAL_SHADER
		var dir := PBR + str(MATERIAL_TEXTURES.get(base, "porte_fer_forge")) + "/"
		for tex: String in ["albedo", "normal", "rough"]:
			if tex == "rough" and key == "roche":
				continue
			if ResourceLoader.exists(dir + tex + ".jpg"):
				m.set_shader_parameter(tex + "_tex", load(dir + tex + ".jpg"))
		if key == "roche":
			m.set_shader_parameter("faille_color", faille_col)
			# strates centrées sur le gris moyen de la texture (lot 3c : la carotte sortait noire à mi-hauteur)
			var albedo: Variant = m.get_shader_parameter("albedo_tex")
			if albedo is Texture2D:
				m.set_shader_parameter("tex_mid", PvpFurniture.mean_luminance(albedo as Texture2D))
			m.set_shader_parameter("rim_color", Color(str(cfg.get("rim_color", "#D8E4F0"))))
			m.set_shader_parameter("rim_amount", float(cfg.get("core_rim_amount", 0.0)))
			m.set_shader_parameter("faille_full", float((cfg.get("faille_energy", [0.35, 2.4]) as Array)[1]))
		elif cfg.has("rim_color"):
			m.set_shader_parameter("rim_color", Color(str(cfg["rim_color"])))
			m.set_shader_parameter("rim_amount", float(cfg.get("rim_amount", 0.0)))
			m.set_shader_parameter("edge_glow", float(cfg.get("edge_glow", 0.0)))
		for param: String in p:
			if param.begins_with("_"):
				continue
			var v: Variant = p[param]
			m.set_shader_parameter(param, Color(str(v)) if v is String else v)
	_mats[key] = m
	return m


func _build_lights() -> void:
	_faille_light = OmniLight3D.new()
	_faille_light.name = "LueurFaille"
	_faille_light.light_color = DangerPalette.role_color("rift")
	_faille_light.omni_range = float(cfg.get("light_range_m", 9.0))
	_faille_light.omni_attenuation = 1.4
	_faille_light.shadow_enabled = false
	_faille_light.light_specular = 0.0   # pas de reflet isolé sur le sol mouillé
	add_child(_faille_light)
	_pit_light = OmniLight3D.new()
	_pit_light.name = "LueurPuits"
	_pit_light.light_color = DangerPalette.role_color("rift")
	_pit_light.omni_range = float(cfg.get("pit_light_range_m", 6.5))
	_pit_light.omni_attenuation = 1.2
	_pit_light.shadow_enabled = false
	_pit_light.light_specular = 0.0
	_pit_light.position = Vector3(0.0, float(cfg.get("pit_light_height_m", 0.55)), 0.0)
	add_child(_pit_light)
	_heat_light = OmniLight3D.new()
	_heat_light.name = "LueurBraise"
	_heat_light.light_color = Color(str(cfg.get("heat_light_color", "#FF8A3A")))
	_heat_light.omni_range = 6.5
	_heat_light.shadow_enabled = false
	_heat_light.light_specular = 0.0
	_heat_light.position = Vector3(0.0, 1.9, 2.9)
	add_child(_heat_light)


static var _smoke_mat: StandardMaterial3D
static var _spark_mat: StandardMaterial3D


## Volute douce (texture de vapeur du décor de la Fonderie), panneau de particules, fondu au contact du décor.
static func _wisp_material() -> StandardMaterial3D:
	if _smoke_mat == null:
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
		m.vertex_color_use_as_albedo = true
		# couleurs des réglages en sRGB : lues comme linéaires, la suie #0B0A09 sortait beige et la vapeur presque blanche
		m.vertex_color_is_srgb = true
		m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
		m.depth_draw_mode = BaseMaterial3D.DEPTH_DRAW_DISABLED
		m.cull_mode = BaseMaterial3D.CULL_DISABLED
		m.proximity_fade_enabled = true
		m.proximity_fade_distance = 0.6
		m.albedo_texture = ImageTexture.create_from_image(FonderieDecor.steam_wisp_image(96))
		_smoke_mat = m
	return _smoke_mat


static func _ember_material() -> StandardMaterial3D:
	if _spark_mat == null:
		var m := StandardMaterial3D.new()
		m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA   # sans elle, l'alpha de la texture est ignoré : braises carrées
		m.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
		m.vertex_color_use_as_albedo = true
		m.billboard_mode = BaseMaterial3D.BILLBOARD_PARTICLES
		var img := Image.create(32, 32, false, Image.FORMAT_RGBA8)
		for y in 32:
			for x in 32:
				var d := Vector2(x - 15.5, y - 15.5).length() / 15.5
				img.set_pixel(x, y, Color(1, 1, 1, exp(-d * d * 5.0) * clampf(1.0 - d, 0.0, 1.0)))   # disque doux
		m.albedo_texture = ImageTexture.create_from_image(img)
		_spark_mat = m
	return _spark_mat


## Volute de suie : la même, mais sourde au brouillard de l'arène (il éclaircissait la fumée noire en beige).
static var _soot_mat: StandardMaterial3D


static func _soot_material() -> StandardMaterial3D:
	if _soot_mat == null:
		_soot_mat = _wisp_material().duplicate() as StandardMaterial3D
		_soot_mat.disable_fog = true
	return _soot_mat


## Fumée noire d'un foyer : pied brun chauffé par les braises (`smoke_foot_color`), corps de suie dense, fin qui se
## défait. `strength` : part de l'opacité `smoke_alpha`.
func _soot(ps: CPUParticles3D, strength: float) -> void:
	var body := Color(str(cfg.get("smoke_color", "#0B0A09")), clampf(float(cfg.get("smoke_alpha", 0.8)) * strength, 0.0, 1.0))
	var foot := Color(str(cfg.get("smoke_foot_color", "#3A2012")), body.a * 0.9)
	var grad := Gradient.new()
	grad.set_color(0, Color(foot, 0.0))
	grad.add_point(0.12, foot)
	grad.add_point(0.35, body)
	grad.add_point(0.7, Color(body, body.a * 0.75))
	grad.set_color(grad.get_point_count() - 1, Color(body, 0.0))
	ps.color_ramp = grad
	(ps.mesh as QuadMesh).material = _soot_material()


## Nuage de volutes : `tint` (couleur et opacité au plus fort), taille du panneau `size` m.
func _wisps(amount: int, life: float, size: float, tint: Color, speed: Vector2, spread: float) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.amount = amount
	ps.lifetime = life
	ps.preprocess = life
	ps.direction = Vector3.UP
	ps.spread = spread
	ps.initial_velocity_min = speed.x
	ps.initial_velocity_max = speed.y
	ps.gravity = Vector3(0, 0.25, 0)
	ps.damping_min = 0.05
	ps.damping_max = 0.2
	ps.angle_min = 0.0
	ps.angle_max = 360.0
	ps.angular_velocity_min = -16.0
	ps.angular_velocity_max = 16.0
	ps.scale_amount_min = 0.7
	ps.scale_amount_max = 1.3
	var curve := Curve.new()
	curve.add_point(Vector2(0, 0.3))
	curve.add_point(Vector2(0.5, 1.0))
	curve.add_point(Vector2(1, 1.7))
	ps.scale_amount_curve = curve
	var grad := Gradient.new()
	grad.set_color(0, Color(tint, 0.0))
	grad.add_point(0.2, tint)
	grad.add_point(0.6, Color(tint, tint.a * 0.5))
	grad.set_color(grad.get_point_count() - 1, Color(tint, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(size, size)
	q.material = _wisp_material()
	ps.mesh = q
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ps)
	return ps


func _sparks(amount: int, life: float, speed: Vector2, spread: float, one_shot: bool) -> CPUParticles3D:
	var ps := CPUParticles3D.new()
	ps.amount = amount
	ps.lifetime = life
	ps.one_shot = one_shot
	ps.explosiveness = 0.9 if one_shot else 0.0
	ps.emitting = not one_shot
	ps.direction = Vector3.UP
	ps.spread = spread
	ps.initial_velocity_min = speed.x
	ps.initial_velocity_max = speed.y
	ps.gravity = Vector3(0, -2.5 if one_shot else 0.5, 0)
	ps.damping_min = 0.3
	ps.damping_max = 0.8
	ps.scale_amount_min = 0.5
	ps.scale_amount_max = 1.0
	var grad := Gradient.new()
	grad.set_color(0, Color(1.5, 1.0, 0.5, 0.9))
	grad.set_color(1, Color(1.1, 0.55, 0.15, 0.0))
	ps.color_ramp = grad
	var q := QuadMesh.new()
	q.size = Vector2(0.16, 0.16)
	q.material = _ember_material()
	ps.mesh = q
	ps.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(ps)
	return ps


func _build_particles(jets: Array[Vector3]) -> void:
	var steam_tint := Color(str(cfg.get("steam_color", "#9AA4AE")), float(cfg.get("steam_alpha", 0.2)))
	# Vapeur du puits : monte entre la couronne et les dalles soulevées
	_steam = _wisps(int(cfg.get("steam_amount", 16)), 4.0, 2.4, steam_tint, Vector2(0.5, 1.0), 16.0)
	_steam.name = "VapeurPuits"
	_steam.emission_shape = CPUParticles3D.EMISSION_SHAPE_RING
	_steam.emission_ring_axis = Vector3.UP
	_steam.emission_ring_radius = 2.7
	_steam.emission_ring_inner_radius = 2.35
	_steam.emission_ring_height = 0.2
	_steam.position.y = 0.3
	# Lueur du puits : brume violette de la Faille qui sourd entre la couronne et les dalles, dès la pression 0
	var rift_low := DangerPalette.role_color("rift")
	var pg: Dictionary = cfg.get("pit_glow", {})
	_pit_glow = _wisps(int(pg.get("amount", 18)), float(pg.get("life_s", 3.2)), float(pg.get("size_m", 1.5)),
		Color(rift_low.r, rift_low.g, rift_low.b, float(pg.get("alpha", 0.3))), Vector2(0.15, 0.45), 30.0)
	_pit_glow.name = "LueurPuitsBrume"
	_pit_glow.emission_shape = CPUParticles3D.EMISSION_SHAPE_RING
	_pit_glow.emission_ring_axis = Vector3.UP
	_pit_glow.emission_ring_radius = float(pg.get("radius_m", 2.9))
	_pit_glow.emission_ring_inner_radius = float(pg.get("radius_m", 2.9)) - 0.5
	_pit_glow.emission_ring_height = 0.2
	_pit_glow.position.y = float(pg.get("height_m", 0.35))
	var glow_mat := _wisp_material().duplicate() as StandardMaterial3D
	glow_mat.blend_mode = BaseMaterial3D.BLEND_MODE_ADD
	glow_mat.disable_fog = true
	(_pit_glow.mesh as QuadMesh).material = glow_mat
	# Jets des étriers (au-delà de `jets_from`)
	for p in jets:
		# Bouffées, pas un trait (lot 3c) : la vapeur sort par à-coups, s'ouvre, freine et monte (`foreuse_look.jet`)
		var jc: Dictionary = cfg.get("jet", {})
		var j := _wisps(int(jc.get("amount", 22)), float(jc.get("life_s", 1.5)), float(jc.get("size_m", 1.0)),
			Color(steam_tint, steam_tint.a * float(jc.get("alpha_mult", 0.7))),
			Vector2(float(jc.get("speed_min", 1.4)), float(jc.get("speed_max", 2.8))), float(jc.get("spread_deg", 18.0)))
		j.name = "JetVapeur%d" % _jets.size()
		j.position = p
		j.direction = Vector3(p.x, 0.0, p.z).normalized() * 0.7 + Vector3.UP * 0.7
		j.preprocess = 0.0
		j.explosiveness = float(jc.get("burst", 0.45))
		j.randomness = 0.6
		j.damping_min = float(jc.get("damping_min", 1.2))
		j.damping_max = float(jc.get("damping_max", 2.2))
		j.gravity = Vector3(0, float(jc.get("rise", 0.9)), 0)
		j.emitting = false
		_jets.append(j)
	# Fumée noire de la coque (foyers allumés par les seuils de PV), braises, gerbe d'un coup
	var smoke_tint := Color(str(cfg.get("smoke_color", "#141210")), float(cfg.get("smoke_alpha", 0.5)))
	for i in (cfg.get("smoke_at", [0.7, 0.4, 0.2]) as Array).size():
		var a := TAU * (0.21 + 0.37 * float(i))
		var s := _wisps(int(cfg.get("smoke_amount", 12)), 3.6, 2.6, smoke_tint, Vector2(0.9, 1.6), 12.0)
		s.name = "FumeeCoque%d" % i
		_soot(s, 0.85)
		s.position = Vector3(cos(a) * 2.1, 2.5 - 0.9 * float(i % 2), sin(a) * 2.1)
		s.emitting = false
		_smokes.append(s)
	# Colonne de fumée noire, haute (visible de partout dès le premier seuil de PV)
	_column = _wisps(int(cfg.get("column_amount", 34)), float(cfg.get("column_life_s", 5.5)), 3.4, Color(smoke_tint, smoke_tint.a * 1.2),
		Vector2(1.3, 1.7), 5.0)
	_column.name = "ColonneFumee"
	_soot(_column, 1.0)
	_column.position = Vector3(0.9, 2.6, -0.6)
	_column.emitting = false
	# Débordement : panache violet au sommet de la carotte, éclats de roche qui tombent
	var rift := DangerPalette.role_color("rift")
	_plume = _wisps(int(cfg.get("plume_amount", 30)), 1.6, 1.1, Color(rift.r, rift.g, rift.b, 0.2), Vector2(1.8, 3.2), 22.0)
	_plume.name = "PanacheFaille"
	_plume.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	_plume.emission_sphere_radius = 1.0
	_plume.emitting = false
	_chips = CPUParticles3D.new()
	_chips.name = "Eclats"
	_chips.amount = int(cfg.get("chips_amount", 12))
	_chips.lifetime = 1.3
	_chips.direction = Vector3.UP
	_chips.spread = 80.0
	_chips.initial_velocity_min = 1.0
	_chips.initial_velocity_max = 2.6
	_chips.gravity = Vector3(0, -9.0, 0)
	_chips.emission_shape = CPUParticles3D.EMISSION_SHAPE_SPHERE
	_chips.emission_sphere_radius = 1.5
	_chips.angle_max = 360.0
	_chips.angular_velocity_max = 400.0
	_chips.scale_amount_min = 0.5
	_chips.scale_amount_max = 1.5
	var chip := BoxMesh.new()
	chip.size = Vector3(0.14, 0.09, 0.11)
	var chip_mat := StandardMaterial3D.new()
	chip_mat.albedo_color = Color(str(cfg.get("chips_color", "#2A2826")))
	chip_mat.roughness = 1.0
	chip.material = chip_mat
	_chips.mesh = chip
	_chips.emitting = false
	add_child(_chips)
	_embers = _sparks(int(cfg.get("embers_amount", 22)), 2.4, Vector2(0.8, 2.0), 30.0, false)
	_embers.name = "Braises"
	_embers.emission_shape = CPUParticles3D.EMISSION_SHAPE_RING
	_embers.emission_ring_axis = Vector3.UP
	_embers.emission_ring_radius = 2.4
	_embers.emission_ring_inner_radius = 2.0
	_embers.emission_ring_height = 2.6
	_embers.position.y = 2.0
	_embers.emitting = false
	_burst = _sparks(14, 0.7, Vector2(2.5, 5.0), 75.0, true)
	_burst.name = "GerbeCoup"
	_burst.position = Vector3(0.0, 1.6, 2.4)
