extends "res://src/gameplay/enemies/enemy_base.gd"
## « Soigneur » : soutien sans attaque, cible prioritaire (demande de Juan David, questionnaire du 2026-12-13 :
## « ennemis = soigneur/volant » ; GDD IA ennemie, § Les types). Grand et fin, bâton surmonté d'une lanterne.
## Comportement :
## - Déplacement (MOVE) : se tient à `retreat_offset` m DERRIÈRE le centre de ses alliés proches (côté opposé au
##   héros) ; seul, il garde `keep_distance` m ; sous `flee_distance` m du héros il fuit (×`flee_speed_mult`), sans
##   quitter le disque de `leash_radius` m autour du centre de l'arène (il longe le bord au lieu de tomber).
## - Toutes les `heal_interval` s, s'il voit au moins un allié blessé à `heal_radius` m : préparation (WINDUP,
##   `windup` s, interruptible) — il s'immobilise, sa lanterne s'allume, une colonne de lumière monte et des filaments
##   relient la lanterne aux alliés qu'il va soigner ; puis l'impulsion (ACTIVE) rend à chaque cible
##   `heal_fraction` × ses PV max (Élite ciblée : × `elite_target_mult`), bornés à ses PV max et au plafond cumulé
##   `heal_cap_fraction` × PV max par cible ; récupération (RECOVER) puis retour au retrait.
## - Jamais de soin sur lui-même ni sur un boss ; un ennemi caché ou intouchable (Fissureur sous terre) est ignoré.
## Contre : plonger sur lui (16 PV), le frapper pendant sa préparation (un coup puissant l'interrompt : aucun soin).
## Autorité : le soin est décidé par l'hôte seul, comme les dégâts ; l'invité reçoit la vie par l'instantané.
## Présentation locale (ADR-0005) : chez l'invité, les filaments visent les alliés que la même règle désigne
## localement. Aucun cercle au sol : colonne, filaments et lueurs montantes sur les corps soignés.
## Hasard : flux `enemy_ai` (premier délai, gigue de cadence) ; choix des cibles entièrement déterministe.
## Toutes les valeurs viennent de `enemies.json > types > soigneur`.

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const SoigneurShape := preload("res://src/gameplay/enemies/soigneur_shape.gd")
## Centre du verre sous l'anneau de la lanterne (m) ; éclat du verre au repos.
const LAMP_CENTER := Vector3(0.0, -0.17, 0.0)
## Filaments : flèche au milieu, en part de la longueur, quand ils apparaissent (ils se tendent ensuite).
const THREAD_SAG := 0.16
const THREAD_SHADER := preload("res://assets/shaders/fx_heal_thread.gdshader")
const BURST_S := 0.16   # temps du front lumineux entre la lanterne et le blessé
const COLUMN_M := 2.6   # colonne de lumière au-dessus de la lanterne
const LANTERN_REST := 1.2

var heal_interval := 4.0
var windup_base := 0.9
var windup_time := 0.9
var active_time := 0.3
var recover_time := 0.7
## Réglages du soin (lus aussi par les fonctions pures, voir `heal_cfg`)
var heal_cfg := {}
## Réglages du déplacement (voir `move_velocity`)
var move_cfg := {}
var heal_color := Color("#E8FFF6")

var _cooldown := 2.0
## Hôte : cibles retenues au début de la préparation (nœuds ennemis)
var heal_targets: Array = []
## Hôte : PV rendus au total par ce Soigneur (journal, tests)
var healed_given := 0.0
var _centroid := Vector3.ZERO
var _has_allies := false

## Présentation locale : cibles affichées, filaments, colonne, temps local de la phase, lanterne
var _fx_targets: Array = []
var _healed: Array = []   # corps réellement soignés par la dernière impulsion
var _filaments: Array = []
var _flow := 0.0      # avance des gouttes le long des filaments (tours, 0 à 1)
var _burst := -1.0    # front de l'impulsion (0 lanterne, 1 blessé), < 0 = aucun
var _column: MeshInstance3D
var _fx_t := 0.0
var _fade := 0.0
var _lantern: MeshInstance3D
var _lantern_mat: StandardMaterial3D
## Orgue à vapeur (soigneur_shape.gd) : soufflet qui respire, tuyaux qui crachent la vapeur à l'impulsion.
var _bellows: Node3D
var _pipes: Node3D
## Balancement de la lanterne au bout de sa crosse : angle (rad) et vitesse, entraînés par le déplacement du corps.
var _swing := Vector2.ZERO
var _swing_v := Vector2.ZERO
var _last_v := Vector3.ZERO
var _light: OmniLight3D


func _setup() -> void:
	heal_interval = maxf(float(data.get("heal_interval", 4.0)), 0.5)
	windup_base = float(data.get("windup", 0.9))
	windup_time = windup_base
	active_time = maxf(float(data.get("active", 0.3)), 1.0 / 60.0)
	recover_time = float(data.get("recover", 0.7))
	heal_cfg = {
		"radius": float(data.get("heal_radius", 7.0)) * elite_mod("radius_mult"),
		"fraction": float(data.get("heal_fraction", 0.15)),
		"elite_target_mult": float(data.get("elite_target_mult", 0.5)),
		"cap_fraction": float(data.get("heal_cap_fraction", 0.6)),
		"min_missing": float(data.get("min_missing_fraction", 0.05)),
		"max_targets": int(data.get("max_targets", 3)) + (int(elite_mod("targets_bonus")) if is_elite else 0),
	}
	var c: Array = ai_cfg.get("arena_center", [0.0, 0.0])
	move_cfg = {
		"flee_distance": float(data.get("flee_distance", 5.5)),
		"flee_speed_mult": float(data.get("flee_speed_mult", 1.15)),
		"retreat_offset": float(data.get("retreat_offset", 3.0)),
		"keep_distance": float(data.get("keep_distance", 10.0)),
		"arrive_distance": float(data.get("arrive_distance", 0.8)),
		"leash_radius": float(data.get("leash_radius", 16.0)),
		"center": Vector3(float(c[0]), 0.0, float(c[1])),
	}
	heal_color = Color(str(data.get("heal_color", "#E8FFF6")))
	_lantern = body.find_child("Lantern", true, false) as MeshInstance3D if is_instance_valid(body) else null
	if _lantern != null:
		_lantern_mat = SoigneurShape.glass(heal_color)
		_lantern_mat.emission_energy_multiplier = LANTERN_REST
		_lantern.material_override = _lantern_mat
		# Vraie lumière nacrée (présentation) : le point lumineux qui le signale au-dessus de la mêlée
		_light = OmniLight3D.new()
		_light.light_color = heal_color
		_light.omni_range = 4.0
		_light.light_energy = 0.5
		_light.shadow_enabled = false
		_light.position = LAMP_CENTER
		_lantern.add_child(_light)
		_bellows = body.get_node_or_null("Soufflet") as Node3D
		_pipes = body.get_node_or_null("Tuyaux") as Node3D
	if not Rng.is_authority():
		return   # invité réseau : aucune décision, aucun tirage
	var first: Array = data.get("first_heal_delay", [1.5, 2.5])
	_cooldown = Rng.stream("enemy_ai").range_f(float(first[0]), float(first[1]))


# --- Règles pures --------------------------------------------------------------

## PV rendus à une cible : `fraction` × PV max (× `elite_target_mult` si la cible est un Élite), bornés à ce qui lui
## manque et à ce qui reste sous son plafond cumulé (`cap_fraction` × PV max − déjà reçu). Pure.
##   heal_amount(100, 40, 0, false, {"fraction": 0.15, "cap_fraction": 0.6, ...}) == 15
static func heal_amount(max_hp: float, hp: float, healed_total: float, target_elite: bool, cfg: Dictionary) -> float:
	var raw := max_hp * float(cfg.get("fraction", 0.15))
	if target_elite:
		raw *= float(cfg.get("elite_target_mult", 0.5))
	var cap_room := float(cfg.get("cap_fraction", 0.6)) * max_hp - healed_total
	return maxf(minf(raw, minf(cap_room, max_hp - hp)), 0.0)


## Vrai si la candidate `c` peut être soignée : vivante, ni boss, ni le Soigneur lui-même, visible et touchable,
## blessée d'au moins `min_missing` de ses PV max, sous son plafond, à `radius` m au plus (à l'horizontale). Pure.
## `c` : {pos, health, max_health, healed, elite, boss, self, dead, hidden}.
static func is_valid_target(origin: Vector3, c: Dictionary, cfg: Dictionary) -> bool:
	if bool(c.get("dead", false)) or bool(c.get("boss", false)) or bool(c.get("self", false)) \
			or bool(c.get("hidden", false)):
		return false
	var mx := float(c.get("max_health", 0.0))
	if mx <= 0.0:
		return false
	var hp := float(c.get("health", mx))
	if (mx - hp) / mx < float(cfg.get("min_missing", 0.05)) - 0.000001:
		return false
	if heal_amount(mx, hp, float(c.get("healed", 0.0)), bool(c.get("elite", false)), cfg) <= 0.0:
		return false
	var d: Vector3 = (c["pos"] as Vector3) - origin
	d.y = 0.0
	return d.length() <= float(cfg.get("radius", 7.0)) + 0.000001


## Cibles d'une impulsion parmi `candidates` : les valides, les plus blessées d'abord (part de PV manquante), puis
## la plus proche, puis x puis z (ordre total, sans hasard) ; au plus `max_targets`. Renvoie les dictionnaires. Pure.
static func select_targets(origin: Vector3, candidates: Array, cfg: Dictionary) -> Array:
	var out: Array = []
	for c: Dictionary in candidates:
		if is_valid_target(origin, c, cfg):
			var mx := float(c["max_health"])
			var d: Vector3 = (c["pos"] as Vector3) - origin
			d.y = 0.0
			var e := c.duplicate()
			e["_missing"] = (mx - float(c.get("health", mx))) / mx
			e["_dist"] = d.length()
			out.append(e)
	out.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		if not is_equal_approx(float(a["_missing"]), float(b["_missing"])):
			return float(a["_missing"]) > float(b["_missing"])
		if not is_equal_approx(float(a["_dist"]), float(b["_dist"])):
			return float(a["_dist"]) < float(b["_dist"])
		var pa: Vector3 = a["pos"]
		var pb: Vector3 = b["pos"]
		return pa.x < pb.x if not is_equal_approx(pa.x, pb.x) else pa.z < pb.z)
	return out.slice(0, maxi(int(cfg.get("max_targets", 3)), 0))


## Vitesse voulue en déplacement. `hero` : position du héros visé (`has_hero` faux = aucun) ; `centroid` : centre des
## alliés proches (`has_allies`). Fuite sous `flee_distance` ; sinon retrait derrière les alliés ou à
## `keep_distance` du héros ; arrêt à `arrive_distance` du point voulu ; jamais vers l'extérieur au-delà de
## `leash_radius` m du centre `center` (la composante sortante est retirée, il longe le bord). Pure.
static func move_velocity(at: Vector3, hero: Vector3, has_hero: bool, centroid: Vector3, has_allies: bool,
		speed: float, cfg: Dictionary) -> Vector3:
	if not has_hero:
		return Vector3.ZERO
	var flat_at := Vector3(at.x, 0.0, at.z)
	var away := flat_at - Vector3(hero.x, 0.0, hero.z)
	var dist := away.length()
	var away_dir := away / dist if dist > 0.01 else Vector3.BACK
	var v := Vector3.ZERO
	if dist < float(cfg.get("flee_distance", 5.5)):
		v = away_dir * speed * float(cfg.get("flee_speed_mult", 1.15))
	else:
		var goal := flat_at
		if has_allies:
			var c := Vector3(centroid.x, 0.0, centroid.z)
			var back := c - Vector3(hero.x, 0.0, hero.z)
			var back_dir := back.normalized() if back.length() > 0.01 else away_dir
			goal = c + back_dir * float(cfg.get("retreat_offset", 3.0))
		else:
			goal = Vector3(hero.x, 0.0, hero.z) + away_dir * float(cfg.get("keep_distance", 10.0))
		var to_goal := goal - flat_at
		if to_goal.length() <= float(cfg.get("arrive_distance", 0.8)):
			return Vector3.ZERO
		v = to_goal.normalized() * speed
	return leash(flat_at, v, cfg)


## Retire la composante sortante de `v` quand `at` est au-delà de `leash_radius` m du centre. Pure.
static func leash(at: Vector3, v: Vector3, cfg: Dictionary) -> Vector3:
	var center: Vector3 = cfg.get("center", Vector3.ZERO)
	var out := Vector3(at.x - center.x, 0.0, at.z - center.z)
	if out.length() < float(cfg.get("leash_radius", 16.0)) or out.length() < 0.01:
		return v
	var n := out.normalized()
	var radial := v.dot(n)
	if radial <= 0.0:
		return v
	var t := v - n * radial
	if t.length() < 0.05:
		t = n.cross(Vector3.UP) * v.length()   # fuite droit vers le bord : il glisse le long
	return t.normalized() * v.length()


# --- Décisions (hôte) ------------------------------------------------------------

## Candidates : les ennemis de la scène (groupe « enemy »), décrits pour les règles pures.
func _candidates() -> Array:
	var out: Array = []
	if not is_inside_tree():
		return out
	for n: Node in get_tree().get_nodes_in_group("enemy"):
		if not (n is Node3D) or not is_instance_valid(n):
			continue
		var hidden := n.has_method("is_invulnerable_now") and bool(n.call("is_invulnerable_now"))
		out.append({"node": n, "pos": (n as Node3D).global_position, "health": float(n.get("health")),
				"max_health": float(n.get("max_health")), "healed": float(n.get("healed_total")) if "healed_total" in n else 0.0,
				"elite": bool(n.get("is_elite")), "boss": n.is_in_group("boss"), "self": n == self,
				"dead": bool(n.get("is_dead")), "hidden": hidden})
	return out


## Centre des alliés proches (ni boss, ni Soigneur), recalculé aux ticks de décision.
func _refresh_allies() -> void:
	var sum := Vector3.ZERO
	var n := 0
	var r := float(data.get("ally_radius", 12.0))
	for c: Dictionary in _candidates():
		if bool(c["self"]) or bool(c["boss"]) or bool(c["dead"]):
			continue
		if str((c["node"] as Node).get("enemy_id")) == enemy_id:
			continue
		var d: Vector3 = (c["pos"] as Vector3) - global_position
		d.y = 0.0
		if d.length() <= r:
			sum += c["pos"] as Vector3
			n += 1
	_has_allies = n > 0
	_centroid = sum / float(n) if n > 0 else Vector3.ZERO


func _think(delta: float) -> Vector3:
	match ai_phase:
		Phase.MOVE:
			if is_decision_tick():
				_refresh_allies()
			_cooldown -= delta
			if _cooldown <= 0.0 and is_decision_tick():
				var picks := select_targets(global_position, _candidates(), heal_cfg)
				if not picks.is_empty():
					heal_targets = picks.map(func(c: Dictionary) -> Node: return c["node"])
					windup_time = prep_time(windup_base)
					Audio.play_telegraph(enemy_id, global_position)
					set_phase(Phase.WINDUP)
					return Vector3.ZERO
			var hero := global_position + player_offset()
			var v := move_velocity(global_position, hero, has_target(), _centroid, _has_allies, move_speed, move_cfg)
			if v.length() > 0.1:
				face(v, delta)
			return v
		Phase.WINDUP:
			var to_c := _targets_center(heal_targets) - global_position
			to_c.y = 0.0
			face(to_c, delta)
			set_glow(clampf(phase_time / maxf(windup_time, 0.01), 0.0, 1.0) * 2.0)
			if phase_time >= windup_time:
				set_phase(Phase.ACTIVE)
		Phase.ACTIVE:
			if phase_time >= active_time:
				set_phase(Phase.RECOVER)
		Phase.RECOVER:
			if phase_time >= recover_time:
				_cooldown = heal_interval * Rng.stream("enemy_ai").range_f(0.9, 1.1)
				set_phase(Phase.MOVE)
	return Vector3.ZERO


## Hôte : l'impulsion. Chaque cible retenue est revérifiée (morte, partie, déjà soignée entre-temps) puis soignée.
## Renvoie les PV rendus au total.
func pulse() -> float:
	var total := 0.0
	_healed.clear()
	var by_node := {}
	for c: Dictionary in _candidates():
		by_node[c["node"]] = c
	for n: Variant in heal_targets:
		if not is_instance_valid(n) or not by_node.has(n):
			continue
		var c: Dictionary = by_node[n]
		if not is_valid_target(global_position, c, heal_cfg):
			continue
		var amount := heal_amount(float(c["max_health"]), float(c["health"]), float(c["healed"]), bool(c["elite"]),
				heal_cfg)
		var given := float((n as Node).call("receive_heal", amount))
		total += given
		if given > 0.0:
			_healed.append(n)
	healed_given += total
	return total


func _targets_center(nodes: Array) -> Vector3:
	var sum := Vector3.ZERO
	var k := 0
	for n: Variant in nodes:
		if is_instance_valid(n):
			sum += (n as Node3D).global_position
			k += 1
	return sum / float(k) if k > 0 else global_position + forward()


func _on_phase_entered(p: int) -> void:
	super._on_phase_entered(p)
	_fx_t = 0.0
	match p:
		Phase.WINDUP:
			if Rng.is_authority():
				_fx_targets = heal_targets.duplicate()
			else:
				_fx_targets = select_targets(global_position, _candidates(), heal_cfg).map(
						func(c: Dictionary) -> Node: return c["node"])
			_open_fx()
		Phase.ACTIVE:
			if Rng.is_authority():
				pulse()
			else:   # invité : les cibles encore blessées et à portée au moment de l'impulsion
				var near := _candidates().filter(func(c: Dictionary) -> bool: return is_valid_target(global_position, c, heal_cfg))
				_healed = near.map(func(c: Dictionary) -> Node: return c["node"])
			_pulse_fx()
			on_attack_performed(global_position)
		_:
			heal_targets.clear()
			if _fade <= 0.0:
				_clear_fx()


# --- Présentation locale (ADR-0005) ---------------------------------------------

func _lantern_pos() -> Vector3:
	if _lantern != null and is_instance_valid(_lantern):
		return _lantern.to_global(LAMP_CENTER)
	return global_position + Vector3(0.0, 2.4 * _visual_scale, 0.0)


## Matière des filaments (`column` = 0) ou de la colonne (1) : voir fx_heal_thread.gdshader.
func _beam_mat(column: float) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = THREAD_SHADER
	m.set_shader_parameter("tint", Vector3(heal_color.r, heal_color.g, heal_color.b))
	m.set_shader_parameter("column", column)
	m.set_shader_parameter("sag_m", 0.0)
	return m


## Colonne de lumière au-dessus de la lanterne et un filament par cible annoncée (aucun disque au sol).
func _open_fx() -> void:
	_clear_fx()
	if get_parent() == null:
		return
	var col := CylinderMesh.new()
	col.top_radius = 0.05
	col.bottom_radius = 0.2
	col.height = 1.0   # le shader lit la hauteur de 0 à 1 ; le nœud l'étire à COLUMN_M
	col.radial_segments = 10
	col.cap_top = false
	col.cap_bottom = false
	_column = MeshInstance3D.new()
	_column.mesh = col
	_column.material_override = _beam_mat(1.0)
	_column.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_column.add_to_group(&"fx")
	get_parent().add_child(_column)
	for n: Variant in _fx_targets:
		var f := MeshInstance3D.new()
		var cyl := CylinderMesh.new()
		cyl.top_radius = 0.06
		cyl.bottom_radius = 0.06
		cyl.height = 1.0
		cyl.radial_segments = 8
		cyl.rings = 40
		cyl.cap_top = false
		cyl.cap_bottom = false
		f.mesh = cyl
		f.material_override = _beam_mat(0.0)
		f.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		f.add_to_group(&"fx")
		get_parent().add_child(f)
		_filaments.append({"mesh": f, "target": n})
	_update_fx(0.0)


## Impulsion : filaments et colonne éclatent puis s'éteignent ; lueurs qui montent sur chaque corps soigné.
func _pulse_fx() -> void:
	_fade = active_time + 0.45
	_burst = 0.0
	if get_parent() == null:
		return
	FxBursts.emit(get_parent(), FxBursts.EMBERS, _lantern_pos(), Vector3.UP, heal_color, 10, 1.0, 1.0, 1.0)
	FxBursts.emit(get_parent(), FxBursts.FLARE, _lantern_pos(), Vector3.UP, heal_color, 1, 1.0, 1.4, 2.0)
	for f: Dictionary in _filaments:
		var t: Variant = f["target"]
		if is_instance_valid(t) and _healed.has(t):   # mort, parti ou au plafond : rien ne s'allume
			var at := (t as Node3D).global_position + Vector3(0.0, 0.9, 0.0)
			var rim: Variant = t.get("_rim")
			if rim is RefCounted:   # le corps soigné s'éclaire de nacre
				(rim as RefCounted).call("pulse", heal_color, 0.5, 0.5)
			FxBursts.emit(get_parent(), FxBursts.EMBERS, at, Vector3.UP, heal_color, 16, 1.2, 1.3, 1.2, 30.0)
			FxBursts.emit(get_parent(), FxBursts.FLARE, at, Vector3.UP, heal_color, 1, 1.0, 1.2, 2.0)
	_steam()
	Audio.play("soigneur_soin", global_position)


## Pose la colonne et les filaments : `k` = intensité (0 à 1).
func _update_fx(k: float) -> void:
	var top := _lantern_pos()
	if _column != null and is_instance_valid(_column):
		_column.global_transform = Transform3D(Basis.from_scale(Vector3(1.0, COLUMN_M, 1.0)), top + Vector3(0.0, COLUMN_M * 0.5 + 0.1, 0.0))
		(_column.material_override as ShaderMaterial).set_shader_parameter("power", k)
	for f: Dictionary in _filaments:
		var m := f["mesh"] as MeshInstance3D
		if not is_instance_valid(m):
			continue
		var t: Variant = f["target"]
		if not is_instance_valid(t):
			m.visible = false
			continue
		var end := (t as Node3D).global_position + Vector3(0.0, 0.9, 0.0)
		var seg := end - top
		var length := seg.length()
		if length < 0.05:
			m.visible = false
			continue
		m.visible = true
		var y := seg / length
		var x := y.cross(Vector3.UP)
		if x.length() < 0.01:
			x = Vector3.RIGHT
		x = x.normalized()
		var z := x.cross(y).normalized()
		m.global_transform = Transform3D(Basis(x, y * length, z), top + seg * 0.5)
		var mat := m.material_override as ShaderMaterial
		mat.set_shader_parameter("power", k)
		mat.set_shader_parameter("flow", _flow)
		mat.set_shader_parameter("burst", _burst)
		mat.set_shader_parameter("span_m", length)
		mat.set_shader_parameter("sag_m", length * THREAD_SAG * (1.0 - 0.75 * k))


func _process(delta: float) -> void:
	_fx_t += delta
	if not _filaments.is_empty():
		_flow = fposmod(_flow + delta * (2.2 + 2.0 * float(ai_phase == Phase.WINDUP) * clampf(_fx_t / maxf(windup_time, 0.01), 0.0, 1.0)), 1.0)
	if _burst >= 0.0:
		_burst += delta / BURST_S
	# Mort, la lanterne appartient à la dépouille (parts_corpse.gd), qui l'éteint
	if not is_dead and _lantern != null and is_instance_valid(_lantern):
		_animate_organ(delta)
	var glow := LANTERN_REST
	match ai_phase:
		Phase.WINDUP:
			var k := clampf(_fx_t / maxf(windup_time, 0.01), 0.0, 1.0)
			glow = 1.2 + 4.0 * k
			_update_fx(k * (0.85 + 0.15 * sin(_fx_t * 18.0)))
	if _fade > 0.0:
		_fade -= delta
		var kf := clampf(_fade / (active_time + 0.45), 0.0, 1.0)
		glow = 1.2 + 6.0 * kf
		_update_fx(maxf(kf, 0.75) if _burst < 1.2 else kf)   # le filament tient jusqu'au passage du front
		if _fade <= 0.0:
			_clear_fx()
	if is_dead:
		return
	if _lantern_mat != null:
		_lantern_mat.emission_energy_multiplier = glow
	if _light != null:
		_light.light_energy = 0.25 + 0.4 * (glow - 1.2)


## Le soufflet respire au repos, se gonfle pendant la préparation et se vide à l'impulsion ; la lanterne se balance
## au bout de la crosse, en retard sur le corps ; les tuyaux vibrent quand la pression monte.
func _animate_organ(delta: float) -> void:
	var full := 0.0
	if ai_phase == Phase.WINDUP:
		full = clampf(_fx_t / maxf(windup_time, 0.01), 0.0, 1.0)
	elif _fade > 0.0:
		full = -0.5 * clampf(_fade / (active_time + 0.45), 0.0, 1.0)
	if _bellows != null and is_instance_valid(_bellows):
		var puff := 1.0 + 0.045 * sin(_fx_t * 2.4) + 0.3 * full
		_bellows.scale = _bellows.scale.lerp(Vector3(puff, 1.0, puff), 1.0 - exp(-14.0 * delta))
	if _pipes != null and is_instance_valid(_pipes):
		_pipes.position.x = 0.006 * maxf(full, 0.0) * sin(_fx_t * 95.0)
	var v := velocity
	var push := (v - _last_v).limit_length(6.0)
	_last_v = v
	push = _lantern.get_parent_node_3d().global_basis.orthonormalized().inverse() * push
	var step := minf(delta, 0.05)
	_swing_v += Vector2(push.z, -push.x) * 0.55
	_swing_v += (-_swing * 26.0 - _swing_v * 2.2) * step
	_swing = (_swing + _swing_v * step).limit_length(0.7)
	var idle := Vector2(sin(_fx_t * 1.7) * 0.05, sin(_fx_t * 1.1 + 1.0) * 0.035)
	_lantern.rotation = Vector3(_swing.x + idle.x, 0.0, _swing.y + idle.y)


## Jets de vapeur aux trois plus grands tuyaux (la réserve d'effets est commune à toute la scène).
func _steam() -> void:
	if _pipes == null or not is_instance_valid(_pipes):
		return
	var tops: PackedVector3Array = _pipes.get_meta(SoigneurShape.TOPS, PackedVector3Array())
	for i in mini(tops.size(), 3):
		FxBursts.emit(get_parent(), FxBursts.SMOKE, _pipes.to_global(tops[i]), Vector3.UP, Color(0.75, 0.8, 0.8), 5, 2.6, 0.6, 1.6, 9.0)


func _clear_fx() -> void:
	_fade = 0.0
	_burst = -1.0
	if _column != null and is_instance_valid(_column):
		_column.queue_free()
	_column = null
	for f: Dictionary in _filaments:
		if is_instance_valid(f["mesh"]):
			(f["mesh"] as Node).queue_free()
	_filaments.clear()


func _on_death(_killed_by_hero: bool) -> void:
	_clear_fx()


func _exit_tree() -> void:
	_clear_fx()
