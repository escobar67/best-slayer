extends Node
## Lame qui monte en puissance (2026-12-30, idée 2 des réels, demandée par Juan David) : à chaque coup du combo, la
## surface de l'épée du Fantassin luit un peu plus ; le troisième coup libère tout (éclat bref, braises), puis la lame
## retombe à son repos. Les dégâts ne changent pas : c'est une lecture du combo, rien d'autre (ADR-0005).
##
## Règle de la lumière (2026-12-08 / 2026-12-10, `hero_light.gd`) respectée : seule la MATIÈRE de la lame change
## (émission et voile d'énergie). Aucune lampe n'est créée ni renforcée, la lueur portée sur le héros reste fixe.
## Réglages : `fantassin.json > vfx > blade_heat`.
##   var heat := BladeHeat.new(); hit_present.add_child(heat); heat.setup(blade, emission_mat, aura_mat, 3.0, cfg)
##   heat.strike(0, false)      # premier coup ; strike(2, true) = finisher

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const ENERGY := Color(0.25, 0.95, 0.85)

## Chaleur affichée, 0 (repos) à 1 (pleine, juste avant le dernier coup).
var heat := 0.0

var _blade: MeshInstance3D
var _mat: StandardMaterial3D
var _auras: Array[ShaderMaterial] = []
var _rest := 1.0
var _tint := Color.WHITE   # couleur d'émission d'origine
var _cfg := {}
var _goal := 0.0
var _hold := 0.0          # temps avant que la lame refroidisse (s)
var _half := 0.2          # demi-vie du refroidissement en cours (s)
var _flash := 0.0         # éclat bref du coup, par-dessus la chaleur
var _embers_left := 0
var _ember_in := 0.0


## Lame, sa matière émissive (repos `rest`), le voile d'énergie et les réglages.
func setup(blade: MeshInstance3D, mat: StandardMaterial3D, aura: ShaderMaterial, rest: float, cfg: Dictionary) -> void:
	_blade = blade
	_mat = mat
	_tint = mat.emission if mat != null else Color.WHITE
	_rest = rest
	_cfg = cfg
	if aura != null:
		_auras.append(aura)
	set_process(false)
	_apply()


## Ajoute un voile qui suit la même chaleur (rallonge d'énergie).
func add_aura(aura: ShaderMaterial) -> void:
	if aura != null and not aura in _auras:
		_auras.append(aura)


## Chaleur visée par le coup `step` (0 = premier) d'un combo. Pure.
##   BladeHeat.level([0.35, 0.7, 1.0], 1)   # → 0.7
static func level(levels: Array, step: int) -> float:
	return 0.0 if levels.is_empty() else float(levels[clampi(step, 0, levels.size() - 1)])


## Un coup part : la lame chauffe d'un cran ; `release` (finisher) : elle éclate puis retombe.
func strike(step: int, release: bool) -> void:
	_goal = level(_cfg.get("levels", [0.35, 0.7, 1.0]), step)
	heat = maxf(heat, _goal)
	_flash = float(_cfg.get("release_flash" if release else "strike_flash", 0.3))
	if release:
		_hold = float(_cfg.get("release_hold_s", 0.08))
		_half = float(_cfg.get("release_half_s", 0.24))
		_goal = 0.0
		_embers_left = int(_cfg.get("release_embers", 4))
		_ember_in = 0.05
	else:
		_hold = float(_cfg.get("hold_s", 0.7))
		_half = float(_cfg.get("cool_half_s", 0.18))
	_take_over()


## Éclat bref par-dessus la chaleur en cours (coup spécial, compétence).
func flash(amount: float) -> void:
	_flash = maxf(_flash, amount)
	_take_over()


## La chaleur devient seule à écrire la matière : un éclat d'aura (`WeaponAura.pulse`) encore en cours s'arrête.
func _take_over() -> void:
	for aura in _auras:
		var running: Tween = aura.get_meta("tween") if aura.has_meta("tween") else null
		if running != null and running.is_valid():
			running.kill()
	set_process(true)


## Charge continue vers `amount` en `seconds` (énergie aspirée avant l'ultime), puis retour au repos.
func charge(amount: float, seconds: float) -> void:
	_goal = amount
	_hold = seconds + 0.05
	_half = float(_cfg.get("release_half_s", 0.24))
	var tw := create_tween()
	tw.tween_property(self, "heat", maxf(heat, amount), seconds).set_ease(Tween.EASE_IN).set_trans(Tween.TRANS_QUAD)
	_take_over()


func _process(delta: float) -> void:
	if _blade == null or not is_instance_valid(_blade) or not _blade.is_inside_tree():
		set_process(false)
		return
	_hold -= delta
	if _hold <= 0.0:
		heat *= pow(0.5, delta / maxf(_half, 0.01))
	_flash *= pow(0.5, delta / maxf(float(_cfg.get("flash_half_s", 0.05)), 0.005))
	if _embers_left > 0:
		_ember_in -= delta
		if _ember_in <= 0.0:
			_ember_in = float(_cfg.get("release_ember_gap_s", 0.09))
			_embers_left -= 1
			_shed_embers()
	# `_hold` : une charge lancée à froid part de 0 et ne doit pas être prise pour une lame déjà refroidie
	if _hold <= 0.0 and heat < 0.004 and _flash < 0.004 and _embers_left <= 0:
		heat = 0.0
		_flash = 0.0
		set_process(false)
	_apply()


func _apply() -> void:
	var k := heat + _flash
	if _mat != null:
		_mat.emission_energy_multiplier = _rest + float(_cfg.get("emission_add", 2.5)) * k
		# Froide, la lame est turquoise franc ; le blanc n'arrive qu'avec le dernier coup
		_mat.emission = Color(str(_cfg.get("cool_tint", "#FFFFFF"))).lerp(Color.WHITE, smoothstep(0.55, 1.0, heat)) * _tint
	for aura in _auras:
		var rest := float(aura.get_meta("rest", 1.0))
		aura.set_shader_parameter("intensity", rest * (1.0 + float(_cfg.get("aura_add", 1.4)) * k))
		if not aura.has_meta(&"rest_width"):
			var w: Variant = aura.get_shader_parameter("width")
			aura.set_meta(&"rest_width", float(w) if w != null else 0.0)
		var width := float(aura.get_meta(&"rest_width"))
		if width > 0.0:   # le voile épaissit : la montée se voit même quand le cœur de la lame est déjà blanc
			aura.set_shader_parameter("width", width * (1.0 + float(_cfg.get("aura_width_add", 0.0)) * k))


## Braises qui quittent la lame pendant qu'elle refroidit.
func _shed_embers() -> void:
	var host := owner_scene()
	if host == null:
		return
	var box := _blade.mesh.get_aabb()
	var t := 0.45 + 0.13 * float(_embers_left)
	var at := _blade.global_transform * Vector3(box.get_center().x, lerpf(box.position.y, box.end.y, minf(t, 0.95)), 0.0)
	FxBursts.emit(host, FxBursts.EMBERS, at, Vector3.UP, ENERGY, 3, 0.7, 0.8, 0.8)


## Scène qui porte le héros : les braises restent en place quand il bouge.
func owner_scene() -> Node:
	var n := _blade.get_parent()
	while n != null and not n.is_in_group("player"):
		n = n.get_parent()
	return n.get_parent() if n != null else null
