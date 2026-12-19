extends Node3D
## Lame boomerang (compétence clic droit). Part tout droit, puis revient vers le lanceur.
## Elle touche à l'aller ET au retour : bien se placer = double dégâts.
## Re-clic droit pendant le vol = rappel immédiat.

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HitRegistry := preload("res://src/gameplay/combat/hit_registry.gd")
const PaintedLook := preload("res://src/core/painted_look.gd")
const GHOST_SHADER := preload("res://assets/shaders/hero_ghost.gdshader")
const SPIN_DISC_SHADER := preload("res://assets/shaders/fx_spin_disc.gdshader")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
## Rayon du disque de vent qui tourne avec la lame (effets refaits le 2026-11-22), en mètres
const SPIN_DISC_RADIUS := 0.8
const BLADES_SCENE := "res://assets/models/characters/chr_fantassin_lames.glb"
const ENERGY := Color(0.25, 0.95, 0.85)
const VISUAL_SCALE := 1.35
static var _cached_mesh: Mesh
## Traînée : un fantôme toutes les TRAIL_STEP s, qui s'éteint en TRAIL_FADE s ; TRAIL_GHOSTS copies suffisent.
const TRAIL_STEP := 0.025
const TRAIL_FADE := 0.18
const TRAIL_GHOSTS := 8

signal caught

var thrower: Node3D
var direction := Vector3.FORWARD
var speed := 22.0
var return_speed := 26.0
var return_damage_mult := 1.0
var max_distance := 13.0
var damage := 12.0
## Dégâts de compétence déjà compris dans `damage` (chaîne de dégâts, CombatMath F1 bis). 1 = aucun.
var chain_extra := 1.0
var hit_radius := 1.4
var knockback := 3.0
## Lame de l'ultime : n'est pas rattrapée et ne remplit pas la jauge
var from_ult := false
## Les lames du Ressac partagent leurs touches pour que leur convergence ne multiplie pas les dégâts.
var convergence_hits: RefCounted

var _returning := false
var _travelled := 0.0
var _life := 5.0
## Secondes de vol depuis le lancer
var flight_time := 0.0
var _hits: RefCounted = HitRegistry.new()
var _spinner: Node3D
var _blade: MeshInstance3D
var _trail_timer := 0.0
var _ghosts: Array[MeshInstance3D] = []
var _ghost_next := 0
## Une gerbe de braises tous les EMBER_EVERY pas de traînée (présentation seulement)
const EMBER_EVERY := 3
var _ember_step := 0


func _ready() -> void:
	# Bible §5 : la lame boomerang EST la croix de lames du dos du Fantassin (métal sombre, fissures turquoise).
	# Lame normale = la vraie croix ; lames de l'ultime = copies en pure énergie turquoise.
	# La lame vole inclinée (comme un glaive lancé) : à plat, elle n'était qu'un trait vu de la caméra de jeu.
	# Présentation seulement : les touches se calculent sur la position du nœud, pas sur ce pivot.
	var bank := Node3D.new()
	add_child(bank)
	var axis := Vector3(direction.x, 0.0, direction.z)
	if FantassinFx.enabled(self) and axis.length() > 0.01:
		bank.basis = Basis(axis.normalized(), FantassinFx.boomerang_bank())
	_spinner = Node3D.new()
	bank.add_child(_spinner)
	var blade := MeshInstance3D.new()
	blade.mesh = _blade_mesh()
	var aabb := blade.mesh.get_aabb()
	blade.rotation_degrees.x = -90.0       # à plat, tourne comme un shuriken
	blade.position = Vector3(-aabb.get_center().x, 0.0, aabb.get_center().y) * VISUAL_SCALE
	blade.scale = Vector3.ONE * VISUAL_SCALE
	blade.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF if from_ult else GeometryInstance3D.SHADOW_CASTING_SETTING_ON
	if from_ult:
		blade.material_override = _energy_material(0.95)
	else:
		PaintedLook.stylize(blade, {"outline": 0.01, "rim": 0.5, "rim_tint": 0.4})
		blade.material_overlay = _energy_material(0.35)
	_spinner.add_child(blade)
	_blade = blade
	if FantassinFx.enabled(self):
		# Style AAA : croissants d'énergie en volume ; sinon l'ancien disque de vent plat (lame normale seulement)
		if FantassinFx.boomerang_spin(_spinner, from_ult) == null and not from_ult:
			_add_spin_disc()
	var light := OmniLight3D.new()
	light.light_color = ENERGY
	light.light_energy = 1.2
	light.omni_range = 3.0
	add_child(light)


## Disque de vent : arcs d'énergie qui tournent avec la lame (présentation seulement).
func _add_spin_disc() -> void:
	var disc := MeshInstance3D.new()
	var plane := PlaneMesh.new()
	plane.size = Vector2.ONE * SPIN_DISC_RADIUS * 2.0
	disc.mesh = plane
	disc.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var mat := ShaderMaterial.new()
	mat.shader = SPIN_DISC_SHADER
	mat.set_shader_parameter("opacity", 0.55 if from_ult else 0.85)
	disc.material_override = mat
	_spinner.add_child(disc)


func _process(delta: float) -> void:
	# Traînée : copies figées de la lame qui s'éteignent (présentation seulement). Les copies sont réutilisées en
	# anneau (audit du 2026-11-13) : avant, chaque lame créait un nœud et un matériau toutes les 25 ms.
	_trail_timer -= delta
	if _trail_timer > 0.0 or _blade == null or not is_inside_tree():
		return
	_trail_timer = TRAIL_STEP
	_ember_step += 1
	if not from_ult and _ember_step % EMBER_EVERY == 0 and FantassinFx.enabled(self):
		FantassinFx.blade_embers(get_parent(), global_position)
	# Copies fantômes de la lame (plaques plates pâles, « kitsch » pour Juan David le 2026-12-14) : coupées par
	# `fantassin.json > vfx > boomerang > ghost_trail` ; la lame vole avec ses braises et sa lumière
	if not FantassinFx.boomerang_ghost_trail():
		return
	# Lames de l'ultime : traînée plus discrète (8 lames à la fois saturaient l'image en blanc, 2026-11-22)
	var alpha := 0.55 if not from_ult else 0.22
	var ghost: MeshInstance3D
	var mat: ShaderMaterial
	if _ghosts.size() < TRAIL_GHOSTS:
		ghost = MeshInstance3D.new()
		ghost.mesh = _blade.mesh
		mat = _energy_material(alpha)
		ghost.material_override = mat
		ghost.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		get_parent().add_child(ghost)
		_ghosts.append(ghost)
	else:
		ghost = _ghosts[_ghost_next]
		_ghost_next = (_ghost_next + 1) % TRAIL_GHOSTS
		if not is_instance_valid(ghost):
			return
		mat = ghost.material_override as ShaderMaterial
	ghost.visible = true
	ghost.global_transform = _blade.global_transform
	var old: Tween = ghost.get_meta("fade") if ghost.has_meta("fade") else null
	if old != null and old.is_valid():
		old.kill()
	var tw := ghost.create_tween()
	tw.tween_method(func(a: float) -> void: mat.set_shader_parameter("alpha", a), alpha, 0.0, TRAIL_FADE)
	tw.tween_callback(ghost.hide)
	ghost.set_meta("fade", tw)


func _exit_tree() -> void:
	for ghost in _ghosts:
		if is_instance_valid(ghost):
			ghost.queue_free()
	_ghosts.clear()


## Charge le modèle des lames à l'avance (héros Fantassin en jeu) : sinon le premier lancer le lit en plein combat.
static func prewarm() -> void:
	_blade_mesh()


static func _blade_mesh() -> Mesh:
	if _cached_mesh == null:
		var scene := (load(BLADES_SCENE) as PackedScene).instantiate()
		var mi := scene.find_children("*", "MeshInstance3D", true, false)[0] as MeshInstance3D
		_cached_mesh = mi.mesh
		scene.free()
	return _cached_mesh


static func _energy_material(alpha: float) -> ShaderMaterial:
	var mat := ShaderMaterial.new()
	mat.shader = GHOST_SHADER
	mat.set_shader_parameter("energy", ENERGY)
	mat.set_shader_parameter("alpha", alpha)
	return mat


## Rattrapage en dash (audit des héros 2026-12-05) : le lanceur attrape la lame où qu'elle soit, aller ou retour.
## Renvoie faux pour une lame de l'ultime (jamais rattrapée).
func catch_now() -> bool:
	if from_ult or is_queued_for_deletion():
		return false
	caught.emit()
	queue_free()
	return true


func recall() -> bool:
	if _returning:
		return false
	_start_return()
	return true


func _start_return() -> void:
	_returning = true
	if not from_ult and is_inside_tree() and FantassinFx.enabled(self):
		FantassinFx.blade_turn(get_parent(), global_position, direction)
	_hits.reset()  # peut retoucher les mêmes ennemis au retour


func _physics_process(delta: float) -> void:
	_life -= delta
	flight_time += delta
	var prev := global_position
	_spinner.rotation.y += 28.0 * delta
	if not is_instance_valid(thrower) or _life <= 0.0:
		queue_free()
		return
	if not _returning:
		var step := direction * speed * delta
		var query := PhysicsRayQueryParameters3D.create(global_position, global_position + step, 1)
		if not get_world_3d().direct_space_state.intersect_ray(query).is_empty():
			_start_return()
		else:
			global_position += step
			_travelled += step.length()
			if _travelled >= max_distance:
				_start_return()
	else:
		var target := thrower.global_position + Vector3(0.0, 1.1, 0.0)
		var to := target - global_position
		if to.length() < 1.0:
			if not from_ult:
				caught.emit()
			queue_free()
			return
		var next := global_position + to.normalized() * minf(return_speed * delta, to.length())
		if convergence_hits != null:
			var query := PhysicsRayQueryParameters3D.create(global_position, next, 1)
			if not get_world_3d().direct_space_state.intersect_ray(query).is_empty():
				queue_free()
				return
		global_position = next
	_hit_enemies(prev)


func _hit_enemies(prev: Vector3) -> void:
	var world := get_world_3d()
	# La lame renvoie les orbes ennemis qu'elle croise (capsule balayée entre deux ticks)
	for area in HitQuery.sweep(world, prev, global_position, hit_radius, HitQuery.LAYER_PROJECTILE):
		var orb := area.get_parent() as Node3D
		if orb == null or not _hits.try_register(orb):
			continue
		var travel := direction if not _returning else (orb.global_position - thrower.global_position)
		travel.y = 0.0
		orb.call("reflect", travel.normalized(), thrower)
	var stat := float(thrower.call("stat", "damage_mult")) if thrower.has_method("stat") else 1.0
	for enemy in HitQuery.sweep(world, prev, global_position, hit_radius, HitQuery.LAYER_ENEMY, [thrower]):
		if not _hits.try_register(enemy):
			continue
		if convergence_hits != null and not convergence_hits.try_register(enemy):
			continue
		# Les lames du Ressac (convergence) arrachent aussi l'Emprise depuis la refonte du légendaire (audit 2026-12-05)
		var bonus := float(thrower.call("blade_rust", enemy, from_ult)) if thrower.has_method("blade_rust") else 0.0
		# Audit 2026-12-04 point 24 : la lame passe par les options du héros (critique tiré dans le flux `combat`,
		# `crit_damage`, bonus de l'esquive lue) comme ses autres coups (GDD Combat & dégâts F2)
		var tag := "blade_ult" if from_ult else "blade"
		var opts: Dictionary = {"source": thrower, "team": "hero", "damage_stat": stat, "tag": tag}
		if thrower.has_method("_hero_opts"):
			opts = thrower.call("_hero_opts", {"tag": tag, "chain_extra": chain_extra,
				"is_crit": Combat.roll_crit(float(thrower.call("stat", "crit_chance")))})
		var landed := Combat.hit(enemy, damage * (return_damage_mult if _returning else 1.0) + bonus, global_position, knockback,
				opts)
		if landed > 0:
			if thrower.has_method("on_blade_hit"):
				thrower.call("on_blade_hit", from_ult)
			thrower.call("add_shake", 0.15 if not from_ult else 0.05)
