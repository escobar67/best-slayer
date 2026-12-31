extends Node3D
## Butin au sol (GDD Monnaies & matériaux n° 20, règle 3) : un lot d'Or ou un éclat de matériau lâché par un
## ennemi, attiré vers son propriétaire comme les gemmes d'XP (même rayon `pickup_radius`). Le gain n'est
## crédité qu'au ramassage, par `MatchServer.grant` (règle 7). Butin individuel : seul le joueur `slot` l'attire.
## L'Or proche se regroupe en un seul lot (`pickup.merge_radius`, `pickup.max_on_ground` de currencies.json).
## Réglages visuels et sonores : `currencies.json` → `pickup`, `feedback`, couleur de chaque ressource.
##
##   LootPickup.drop_for_kill(parent, server, victim, wave)   # appelé par le directeur de vagues, serveur seul

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const XpGem := preload("res://src/gameplay/progression/xp_gem.gd")
const SCRIPT_PATH := "res://src/gameplay/economy/loot_pickup.gd"
const GROUP := "loot_pickup"
const GOLDEN_ANGLE := 2.399963

## Ressource portée ("gold", "ferrite"…) et quantité créditée au ramassage.
var resource := "gold"
var value := 1
## Emplacement du joueur propriétaire (butin individuel).
var slot := 1
var magnetized := false
var server: Node

var _player: Node3D
var _speed := 0.0
var _time := 0.0
var _mesh: MeshInstance3D
var _collected := false
var _age := 0.0
var _size := 0.13
var _lit := false
var _ground := 0.0     # hauteur de l'estrade sous le lot (m)
var _grown := false   # taille atteinte : plus rien à recalculer
static var _meshes := {}      # formes partagées : pièces par nombre, lingot, prisme rare
static var _materials := {}   # une matière par ressource et par état (au sol, attirée)


## Lâche le butin d'un ennemi tué, pour chaque joueur de la partie (tirage `drops:<slot>` côté serveur).
static func drop_for_kill(parent: Node, match_server: Node, victim: Node3D, wave: int) -> void:
	if parent == null or match_server == null or not is_instance_valid(victim):
		return
	var source := "elite" if bool(victim.get("is_elite")) else "normal"
	var affix := str(victim.get("affix")) if victim.get("affix") != null else ""
	for player_slot in player_slots(match_server):
		spawn(parent, victim.global_position, match_server.call("roll_drops", source, wave, affix, player_slot),
			match_server, player_slot)


## Lâche la récompense d'un boss de mi-parcours ; elle part tout de suite vers les joueurs.
static func drop_for_boss(parent: Node, match_server: Node, boss: Node3D, wave: int) -> void:
	if parent == null or match_server == null:
		return
	var origin := boss.global_position if is_instance_valid(boss) else Vector3.ZERO
	for player_slot in player_slots(match_server):
		spawn(parent, origin, match_server.call("roll_drops", "boss", wave, "", player_slot), match_server,
			player_slot, true)


## Emplacements servis par un butin individuel, dans l'ordre croissant : ceux des héros inscrits (`slot_of_hero`),
## ou [1] sans héros inscrit (solo avant l'inscription, tests). Un emplacement vide (joueur 2 absent) n'est pas servi.
static func player_slots(match_server: Node) -> Array[int]:
	var out: Array[int] = []
	var heroes: Array = match_server.call("heroes")
	for h: Variant in heroes:
		if not is_instance_valid(h):
			continue
		var s := int(match_server.call("slot_of_hero", h)) if match_server.has_method("slot_of_hero") else heroes.find(h) + 1
		if s >= 1 and not out.has(s):
			out.append(s)
	out.sort()
	if out.is_empty():
		out.append(1)
	return out


## Pose au sol les gains `{ressource: quantité}` autour de `origin`. Un lot voisin de la même ressource (même
## joueur, pas encore attiré) absorbe le gain au lieu de créer un nouvel objet. Renvoie les objets touchés.
static func spawn(parent: Node, origin: Vector3, gains: Dictionary, match_server: Node, player_slot := 1,
		attract := false) -> Array:
	var out: Array = []
	if parent == null or not parent.is_inside_tree():
		return out
	var cfg: Dictionary = GameData.get_domain("currencies")
	var tuning: Dictionary = cfg.get("pickup", {})
	var index := 0
	for id: Variant in cfg.get("order", []):
		var amount := int(gains.get(str(id), 0))
		if amount <= 0:
			continue
		var existing := _mergeable(parent, str(id), player_slot, origin, tuning) if not attract else null
		if existing != null:
			existing.call("add_value", amount)
			out.append(existing)
			continue
		var pickup := (load(SCRIPT_PATH) as GDScript).new() as Node3D
		pickup.set("resource", str(id))
		pickup.set("value", amount)
		pickup.set("slot", player_slot)
		pickup.set("server", match_server)
		pickup.set("magnetized", attract)
		var angle := GOLDEN_ANGLE * (index + 1) + origin.x * 1.7 + origin.z * 2.3
		var radius := float(tuning.get("scatter", 0.9)) if index > 0 or gains.size() > 1 else 0.0
		pickup.position = Vector3(origin.x + cos(angle) * radius, float(tuning.get("height", 0.5)),
			origin.z + sin(angle) * radius)
		parent.add_child(pickup)
		out.append(pickup)
		index += 1
	return out


static func _mergeable(parent: Node, id: String, player_slot: int, origin: Vector3, tuning: Dictionary) -> Node3D:
	var all := parent.get_tree().get_nodes_in_group(GROUP)
	var limit := float(tuning.get("merge_radius", 2.5))
	if all.size() >= int(tuning.get("max_on_ground", 60)):
		limit = INF   # sol saturé : le lot le plus proche absorbe, quelle que soit la distance
	var best: Node3D = null
	var best_distance := limit
	for node: Node in all:
		var other := node as Node3D
		if other == null or other.is_queued_for_deletion() or str(other.get("resource")) != id \
				or int(other.get("slot")) != player_slot or bool(other.get("magnetized")):
			continue
		var d := Vector2(other.global_position.x - origin.x, other.global_position.z - origin.z).length()
		if d <= best_distance:
			best_distance = d
			best = other
	return best


func _ready() -> void:
	add_to_group(GROUP)
	_player = _owner_hero()
	rotation.y = fposmod(position.x * 5.3 + position.z * 2.9, TAU)   # chaque lot posé de travers à sa façon
	_time = fposmod(position.x * 3.1 + position.z * 1.3, TAU)
	_mesh = MeshInstance3D.new()
	_mesh.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	_mesh.material_override = _material(false)
	add_child(_mesh)
	_ground = XpGem.ground_offset(self)
	_shape()
	if server != null and server.has_signal("phase_changed"):
		server.connect("phase_changed", _on_phase_changed)


## Ajoute une quantité à ce lot (regroupement) et ajuste sa taille.
func add_value(amount: int) -> void:
	value += maxi(amount, 0)
	if _mesh != null:
		_shape()


## Taille du lot ou de l'éclat, lue dans `pickup` (l'Or grossit avec la quantité, plafonné).
func display_size() -> float:
	var tuning: Dictionary = GameData.get_domain("currencies").get("pickup", {})
	if resource == "gold":
		return minf(float(tuning.get("gold_size", 0.13)) + float(tuning.get("gold_size_per_10", 0.02)) * value / 10.0,
			float(tuning.get("gold_size_max", 0.3)))
	return float(tuning.get("rare_size", 0.27)) if is_rare() else float(tuning.get("material_size", 0.2))


func is_rare() -> bool:
	return bool(_info().get("rare", false))


## Forme du lot : l'or est un petit tas de pièces couchées (plus il vaut, plus il y en a), la ferrite un
## lingot, la cendre des scories, la sève une goutte, l'os un
## fémur, la poussière de Faille un prisme debout. Mêmes facettes sombres et arêtes claires que les éclats d'XP (fx_xp_gem.gdshader).
func _shape() -> void:
	_size = display_size()
	_grown = false
	if resource == "gold":
		var coins := clampi(2 + value / 6, 2, 7)
		_mesh.mesh = _shared("or%d" % coins, _coins.bind(coins))
	elif resource == "bones":
		_mesh.mesh = _shared("os", _bone)
	elif is_rare():
		_mesh.mesh = _shared("rare", _prism)
	else:
		match resource:
			"ash": _mesh.mesh = _shared("tas", _heap)
			"sap": _mesh.mesh = _shared("goutte", _drop)
			_: _mesh.mesh = _shared("lingot", _ingot)
	var height := float((GameData.get_domain("currencies").get("pickup", {}) as Dictionary).get("height", 0.5))
	_mesh.position.y = _ground + (float(_look().get("rest_y_m", -0.3)) if is_rare() else 0.02 - height)   # au sol
	_show(0.0)


static func _look() -> Dictionary:
	return GameData.get_domain("feedback").get("xp_gem", {})


## Le lot pousse une fois le corps tombé, ou aussitôt s'il est attiré ; attiré, il s'embrase et tourne plus vite.
func _show(delta: float) -> void:
	_age += delta
	if magnetized and not _lit:
		_lit = true
		_grown = false
		_mesh.material_override = _material(true)
	if _grown:
		return
	var look := _look()
	_grown = magnetized or _age > float(look.get("reveal_delay_s", 0.9)) + float(look.get("reveal_s", 0.35))
	var grow := 1.0 if magnetized else XpGem.reveal(_age, float(look.get("reveal_delay_s", 0.9)), float(look.get("reveal_s", 0.35)))
	_mesh.scale = Vector3.ONE * maxf(_size * grow, 0.001)


func _material(lit: bool) -> ShaderMaterial:
	var key := resource + ("+" if lit else "")
	if not _materials.has(key):
		var m := ShaderMaterial.new()
		m.shader = XpGem.SHADER
		m.set_shader_parameter("tint", Color(str(_info().get("color", "#ffffff"))))
		m.set_shader_parameter("lit", 1.0 if lit else 0.0)
		m.set_shader_parameter("gloss", float({"ash": 0.1, "bones": 0.25}.get(resource, 1.0)))
		_materials[key] = m
	return _materials[key]


static func _shared(key: String, make: Callable) -> ArrayMesh:
	if not _meshes.has(key):
		_meshes[key] = make.call()
	return _meshes[key]


## Prisme à facettes franches entre deux polygones horizontaux de mêmes sommets (`low` et `high`), posé par `xf`.
static func _solid(st: SurfaceTool, low: PackedVector3Array, high: PackedVector3Array, xf: Transform3D) -> void:
	var n := low.size()
	for i in n:
		var j := (i + 1) % n
		for v: Vector3 in [low[i], low[j], high[j], low[i], high[j], high[i]]:
			st.add_vertex(xf * v)
	for i in range(1, n - 1):
		for v: Vector3 in [high[0], high[i], high[i + 1], low[0], low[i + 1], low[i]]:
			st.add_vertex(xf * v)


static func _polygon(sides: int, radius: float, y: float) -> PackedVector3Array:
	var out := PackedVector3Array()
	for i in sides:
		out.append(Vector3(cos(TAU * i / sides) * radius, y, sin(TAU * i / sides) * radius))
	return out


static func _begin() -> SurfaceTool:
	var st := SurfaceTool.new()
	st.begin(Mesh.PRIMITIVE_TRIANGLES)
	st.set_smooth_group(-1)
	return st


## Tas de `count` pièces à dix pans : les premières à plat, les suivantes en appui dessus.
static func _coins(count: int) -> ArrayMesh:
	var st := _begin()
	for i in count:
		var level := i / 3
		var a := GOLDEN_ANGLE * i
		var tilt := Basis(Vector3(sin(a), 0.0, -cos(a)), 0.12 + 0.3 * float(i % 3) * 0.5 + 0.12 * level)
		var at := Vector3(cos(a) * (0.62 - 0.22 * level), 0.12 + 0.24 * level, sin(a) * (0.62 - 0.22 * level))
		_solid(st, _polygon(10, 0.68, -0.09), _polygon(10, 0.68, 0.09), Transform3D(tilt, at))
	st.generate_normals()
	return st.commit()


## Lingot coulé : plus étroit en haut, posé de biais.
static func _ingot() -> ArrayMesh:
	var st := _begin()
	var low := PackedVector3Array([Vector3(-1.1, 0.0, -0.55), Vector3(1.1, 0.0, -0.55), Vector3(1.1, 0.0, 0.55), Vector3(-1.1, 0.0, 0.55)])
	var high := PackedVector3Array([Vector3(-0.8, 0.62, -0.3), Vector3(0.8, 0.62, -0.3), Vector3(0.8, 0.62, 0.3), Vector3(-0.8, 0.62, 0.3)])
	_solid(st, low, high, Transform3D(Basis(Vector3.RIGHT, 0.12), Vector3.ZERO))
	st.generate_normals()
	return st.commit()


## Cendre : petit tas de scories, trois blocs irréguliers.
static func _heap() -> ArrayMesh:
	var st := _begin()
	for part: Array in [[0.75, Vector3(-0.3, 0.0, 0.1), 0.3], [0.55, Vector3(0.5, 0.0, 0.3), 1.4], [0.45, Vector3(0.15, 0.0, -0.55), 2.2]]:
		var xf := Transform3D(Basis(Vector3.UP, float(part[2])).scaled(Vector3.ONE * float(part[0])), part[1])
		_solid(st, _polygon(5, 1.0, 0.0), _polygon(5, 0.8, 0.5), xf)
		_solid(st, _polygon(5, 0.8, 0.5), _polygon(5, 0.25, 0.95), xf)
	st.generate_normals()
	return st.commit()


## Sève figée : grosse goutte à huit pans, large au pied, étirée en pointe.
static func _drop() -> ArrayMesh:
	var st := _begin()
	var rings := [[0.45, 0.0], [0.85, 0.3], [0.8, 0.65], [0.45, 1.1], [0.05, 1.75]]
	for i in rings.size() - 1:
		_solid(st, _polygon(8, rings[i][0], rings[i][1]), _polygon(8, rings[i + 1][0], rings[i + 1][1]), Transform3D.IDENTITY)
	st.generate_normals()
	return st.commit()


## Os de rouille : un fémur de machine dressé de biais, deux têtes à chaque bout.
static func _bone() -> ArrayMesh:
	var st := _begin()
	var lean := Basis(Vector3.BACK, 0.55)
	_solid(st, _polygon(6, 0.24, -0.75), _polygon(6, 0.24, 0.75), Transform3D(lean, Vector3.ZERO))
	for end: float in [-1.0, 1.0]:
		for x: float in [-0.24, 0.24]:
			var at := lean * Vector3(x, end * 0.85, 0.0)
			_solid(st, _polygon(6, 0.16, -0.3), _polygon(6, 0.34, 0.0), Transform3D(lean, at))
			_solid(st, _polygon(6, 0.34, 0.0), _polygon(6, 0.16, 0.3), Transform3D(lean, at))
	st.generate_normals()
	return st.commit()


## Matériau rare : prisme à cinq pans taillé en pointe, avec un éclat plus petit au pied.
static func _prism() -> ArrayMesh:
	var st := _begin()
	for part: Array in [[1.0, Vector3.ZERO, 0.12], [0.55, Vector3(0.55, -0.35, 0.2), -0.5]]:
		var s: float = part[0]
		var xf := Transform3D(Basis(Vector3.BACK, float(part[2])).scaled(Vector3.ONE * s), part[1])
		_solid(st, _polygon(5, 0.42, -0.8), _polygon(5, 0.5, 0.55), xf)
		_solid(st, _polygon(5, 0.5, 0.55), _polygon(5, 0.04, 1.15), xf)
	st.generate_normals()
	return st.commit()


func _on_phase_changed(new_phase: int) -> void:
	# Fin de vague ou boss vaincu : tout le butin vient au joueur, comme l'XP
	if new_phase == MatchServerScript.Phase.BREAK:
		magnetized = true


func _physics_process(delta: float) -> void:
	_time += delta
	rotation.y += (7.0 if magnetized else (0.9 if is_rare() else 0.0)) * delta
	_show(delta)
	if not is_instance_valid(_player):
		_player = _owner_hero()
		return
	if bool(_player.get("_dead")):
		return   # mort pendant le ramassage : le butin attend la réapparition (GDD, cas limites)
	var tuning: Dictionary = GameData.get_domain("currencies").get("pickup", {})
	var target := _player.global_position + Vector3(0.0, 0.9, 0.0)
	if not magnetized and global_position.distance_to(target) < float(_player.call("get_pickup_radius")):
		magnetized = true
	if magnetized:
		_mesh.position.y = lerpf(_mesh.position.y, 0.0, 1.0 - exp(-12.0 * delta))
		_speed = minf(_speed + float(tuning.get("magnet_accel", 45.0)) * delta, float(tuning.get("max_speed", 32.0)))
		global_position = global_position.move_toward(target, _speed * delta)
		if global_position.distance_to(target) < float(tuning.get("collect_distance", 0.6)):
			collect()
	else:
		# Le tas d'or et le lingot reposent au sol ; seul un matériau rare flotte
		if is_rare():
			_mesh.position.y = _ground + float(_look().get("rest_y_m", -0.3)) + sin(_time * 2.2) * float(_look().get("bob_m", 0.05))


## Ramassage : crédite le propriétaire via le serveur (une seule fois), joue le son, puis disparaît.
## Hors serveur, l'objet disparaît sans rien créditer : le solde vient du serveur.
func collect() -> void:
	if _collected:
		return
	_collected = true
	var sounds: Dictionary = GameData.get_domain("currencies").get("feedback", {})
	var event := str(sounds.get("sound_gold", "")) if resource == "gold" else \
		str(sounds.get("sound_rare" if is_rare() else "sound_material", ""))
	if event != "":
		Audio.play(event)
	if server != null and Rng.is_authority():
		server.call("grant", slot, {resource: value})
	queue_free()


## Héros propriétaire : celui qui occupe l'emplacement `slot` (propriété `slot` stable, plan multijoueur E02b/E03c, et
## non plus la position dans la liste des héros). Emplacement vide en partie (joueur absent ou parti) : null, le lot
## reste au sol. Sans serveur ou sans héros inscrit (tests, solo avant l'inscription) : le héros local.
## Le résultat est gardé dans `_player` et recalculé seulement quand ce héros n'est plus valide.
func _owner_hero() -> Node3D:
	if server != null and server.has_method("heroes") and not (server.call("heroes") as Array).is_empty():
		if server.has_method("hero_in_slot"):
			var owner_hero: Variant = server.call("hero_in_slot", slot)
			return owner_hero as Node3D if is_instance_valid(owner_hero) else null
		var heroes: Array = server.call("heroes")
		if slot >= 1 and slot <= heroes.size() and is_instance_valid(heroes[slot - 1]):
			return heroes[slot - 1] as Node3D
		return null
	return Feedback.local_hero_near(self)


func _info() -> Dictionary:
	return (GameData.get_domain("currencies").get("resources", {}) as Dictionary).get(resource, {})
