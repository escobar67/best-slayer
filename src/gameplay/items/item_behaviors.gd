extends RefCounted
## Effets de comportement des légendaires génériques (audit AAA 2026-12-09, constat 8 ; GDD Objets & raretés R16) :
## chaque légendaire commun à tous les héros change une règle du combat au lieu d'ajouter un pourcentage.
##
## | Effet           | Objet               | Événement            | Comportement                                        |
## |-----------------|---------------------|----------------------|-----------------------------------------------------|
## | `kill_burst`    | Lame du Carnage     | élimination          | la victime explose (zone, orange)                   |
## | `blade_wave`    | Lame-tempête        | N coups portés       | une onde tranchante file droit devant (rouge)       |
## | `blood_nova`    | Cœur de titan       | PV sous un seuil     | onde qui soigne et repousse, recharge longue        |
## | `thorns`        | Carapace d'épines   | coup reçu au contact | l'attaquant prend une part du coup et est étourdi   |
## | `skill_empower` | Catalyseur          | compétence lancée    | les N attaques suivantes libèrent une explosion     |
## | `dash_through`  | Pas de foudre       | fin du dash          | les ennemis traversés sont frappés et étourdis      |
##
## Lot 2 (épiques de famille, même constat) : un effet plus modeste, sur un autre déclencheur que le légendaire de la
## même famille ; l'objet garde environ la moitié de sa stat.
##
## | Effet           | Objet               | Événement            | Comportement                                        |
## |-----------------|---------------------|----------------------|-----------------------------------------------------|
## | `kill_shards`   | Éclats du bourreau  | élimination          | 2 éclats filent vers les 2 ennemis les plus proches |
## | `whirl_cleave`  | Danse des lames     | N ennemis touchés    | tourbillon tranchant autour du héros (rouge)        |
## | `kill_pulse`    | Sang de la meute    | N éliminations       | onde qui soigne un peu et repousse (ivoire)         |
## | `guard_shock`   | Plaques réactives   | N coups reçus        | onde qui repousse les ennemis proches (acier)       |
## | `skill_nova`    | Résonance           | compétence lancée    | onde autour du héros (turquoise)                    |
## | `dash_landing`  | Arrivée fracassante | fin du dash          | onde au point d'arrivée, étourdit un instant        |
##
## Toutes les valeurs : `loot_items.json > special_params.<effet>`. Les dégâts passent par `Combat.hit` (rien sans
## l'autorité : le serveur décide) avec une étiquette propre ; un dégât d'effet ne relance jamais un effet
## (profondeur ≤ 1, GDD Combat). Aucun tirage aléatoire : même partie, mêmes déclenchements.
## La partie « règle » (compteurs, seuils, recharges) est en fonctions pures, testées sans scène.

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Fx := preload("res://src/core/fx.gd")

## Étiquettes de dégâts des effets : un coup qui porte l'une d'elles ne nourrit aucun effet.
const TAGS := ["kill_burst", "blade_wave", "blood_nova", "thorns", "skill_empower", "dash_through",
	"kill_shards", "whirl_cleave", "kill_pulse", "guard_shock", "skill_nova", "dash_landing"]

var player: Node3D
var hits_for_wave := 0
var empower_charges := 0
var nova_ready_tick := 0
## Compteurs des épiques (lot 2) : ennemis touchés (tourbillon), éliminations (onde), coups reçus (plaques)
var hits_for_whirl := 0
var kills_for_pulse := 0
var blows_for_shock := 0
var _bursting := false


func _init(owner: Node3D) -> void:
	player = owner


static func param(effect: String, key: String, fallback: float) -> float:
	return ItemDB.special_param(effect, key, fallback)


static func color(effect: String, fallback: Color) -> Color:
	var raw: Variant = (ItemDB.data().get("special_params", {}) as Dictionary).get(effect, {}).get("color", "")
	return Color(str(raw)) if str(raw) != "" else fallback


# --- Règles pures ----------------------------------------------------------------------------------------------

## Compteur de l'onde tranchante après `hits` coups : [nouveau compteur, nombre d'ondes à lancer].
static func wave_step(counter: int, hits: int, needed: int) -> Array:
	needed = maxi(needed, 1)
	var total := counter + maxi(hits, 0)
	return [total % needed, total / needed]


## Vrai si le coup reçu fait passer les PV sous le seuil de l'onde vitale, recharge prête et héros encore debout.
static func nova_triggers(before: float, after: float, max_health: float, threshold: float, tick: int, ready_tick: int) -> bool:
	if after <= 0.0 or max_health <= 0.0 or tick < ready_tick:
		return false
	var line := max_health * threshold
	return after < line and before >= line


## Dégâts renvoyés par la carapace : part du coup reçu (avant armure) + fixe, par exemplaire.
static func thorns_damage(received: float, ratio: float, flat: float, stacks: int) -> float:
	return (maxf(received, 0.0) * ratio + flat) * maxi(stacks, 0)


## Indices des `count` points les plus proches de `from` à `range` m au plus, du plus proche au plus loin (à égalité,
## l'ordre d'origine : aucun tirage). Exemple : de (0, 0), points [(5, 0), (1, 0), (9, 0)], 2, 6 m → [1, 0].
static func nearest(from: Vector3, points: Array, count: int, max_range: float) -> Array[int]:
	var cands: Array = []
	for i in points.size():
		var d := from.distance_to(points[i] as Vector3)
		if d <= max_range:
			cands.append([d, i])
	cands.sort_custom(func(a: Array, b: Array) -> bool: return a[0] < b[0] or (a[0] == b[0] and a[1] < b[1]))
	var out: Array[int] = []
	for c: Array in cands.slice(0, maxi(count, 0)):
		out.append(int(c[1]))
	return out


## Vrai si l'étiquette est celle d'un effet de comportement (pas de chaîne d'effets).
static func is_effect_tag(tag: String) -> bool:
	return TAGS.has(tag)


# --- Branchements ---------------------------------------------------------------------------------------------

## `hits` ennemis touchés par une attaque du héros (mêlée ou tir), `at` : point du premier touché.
func on_hits(hits: int, at: Vector3, tag := "") -> void:
	if hits <= 0 or is_effect_tag(tag):
		return
	var waves: int = player.special_count("blade_wave")
	if waves > 0:
		var step := wave_step(hits_for_wave, hits, int(param("blade_wave", "hits_needed", 6.0)))
		hits_for_wave = int(step[0])
		if int(step[1]) > 0:
			_blade_wave(waves)
	if empower_charges > 0 and player.special_count("skill_empower") > 0:
		empower_charges -= 1
		_empowered_burst(at)
	var whirls: int = player.special_count("whirl_cleave")
	if whirls > 0:
		var turn := wave_step(hits_for_whirl, hits, int(param("whirl_cleave", "hits_needed", 10.0)))
		hits_for_whirl = int(turn[0])
		if int(turn[1]) > 0:
			_whirl(whirls)


func on_skill_used() -> void:
	if player.special_count("skill_empower") > 0:
		empower_charges = int(param("skill_empower", "charges", 3.0))
		Fx.ring(player.get_parent(), player.global_position, 1.2, color("skill_empower", Color(0.3, 0.95, 0.85)), 0.35)
	var novas: int = player.special_count("skill_nova")
	if novas > 0 and player.is_inside_tree():
		var radius := param("skill_nova", "radius", 3.2)
		var at := player.global_position
		_area(at, radius, param("skill_nova", "damage", 20.0) * novas, param("skill_nova", "knockback", 6.0), "skill_nova")
		var tint := color("skill_nova", Color(0.3, 0.95, 0.85))
		Fx.ring(player.get_parent(), at, radius, tint, 0.45)
		Fx.ground_hit(player.get_parent(), at, radius, tint, 0.35)
		Fx.nova(player.get_parent(), at, radius, tint, 8, 0.3)


func on_kill(enemy: Node3D) -> void:
	# Profondeur ≤ 1 : un ennemi tué par un effet d'élimination (explosion, éclats, onde) n'en relance aucun
	if _bursting:
		return
	_bursting = true
	_kill_shards(enemy)
	_kill_pulse()
	_kill_burst(enemy)
	_bursting = false


func _kill_burst(enemy: Node3D) -> void:
	var stacks: int = player.special_count("kill_burst")
	if stacks <= 0 or enemy == null or not is_instance_valid(enemy) or not player.is_inside_tree():
		return
	var at := enemy.global_position
	var radius := param("kill_burst", "radius", 3.0)
	_area(at, radius, param("kill_burst", "damage", 20.0) * stacks, param("kill_burst", "knockback", 6.0), "kill_burst", [enemy])
	var tint := color("kill_burst", Color(1.0, 0.5, 0.12))
	Fx.impact(player.get_parent(), at, radius, tint, 0.4)
	Fx.ground_hit(player.get_parent(), at, radius, tint, 0.35)
	Fx.flame(player.get_parent(), at + Vector3.UP * 0.9, tint, 1.1, 0.4)
	Fx.nova(player.get_parent(), at, radius, tint, 8, 0.3)
	Audio.play("explosion", at)


## Coup reçu : carapace (renvoi à l'attaquant au contact) puis onde vitale (seuil de PV).
func on_damage_taken(received: float, packet: RefCounted, health_before: float) -> void:
	_thorns(received, packet)
	_blood_nova(health_before)
	_guard_shock(packet)


func on_dash_end(from: Vector3, to: Vector3) -> void:
	_dash_landing(to)
	var stacks: int = player.special_count("dash_through")
	if stacks <= 0 or not player.is_inside_tree():
		return
	var radius := param("dash_through", "radius", 1.3)
	var stun := param("dash_through", "stun", 0.6)
	var damage := param("dash_through", "damage", 18.0) * stacks
	var touched := 0
	for node in HitQuery.sweep(player.get_world_3d(), from + Vector3.UP * 0.9, to + Vector3.UP * 0.9, radius, HitQuery.LAYER_ENEMY, [player]):
		if Combat.hit(node, damage, from, 2.0, player._hero_opts({"area": true, "type": "foudre", "tag": "dash_through"})) > 0:
			touched += 1
			Fx.nova(player.get_parent(), node.global_position, 1.2, color("dash_through", Color(0.45, 0.75, 1.0)), 4, 0.3)
			if node.has_method("stun"):
				node.stun(stun)
	var tint := color("dash_through", Color(0.45, 0.75, 1.0))
	Fx.beam(player.get_parent(), from + Vector3.UP * 0.6, to + Vector3.UP * 0.6, tint, 0.4, 1.4)
	Fx.beam(player.get_parent(), from + Vector3.UP * 1.1, to + Vector3.UP * 1.1, tint, 0.35, 1.0)
	Fx.streak(player.get_parent(), from + Vector3.UP * 0.2, to + Vector3.UP * 0.2, tint, 0.3, 0.45)
	if touched > 0:
		Fx.nova(player.get_parent(), to, 2.0, tint, 7, 0.3)


# --- Effets ---------------------------------------------------------------------------------------------------

func _area(center: Vector3, radius: float, damage: float, knockback: float, tag: String, exclude: Array = []) -> int:
	var count := 0
	var skip: Array = [player]
	skip.append_array(exclude)
	for node in HitQuery.disc(player.get_world_3d(), center, radius, HitQuery.LAYER_ENEMY, skip):
		if Combat.hit(node, damage, center, knockback, player._hero_opts({"area": true, "tag": tag})) > 0:
			count += 1
	return count


func _blade_wave(stacks: int) -> void:
	if not player.is_inside_tree():
		return
	var dir: Vector3 = player.get("_attack_dir")
	dir.y = 0.0
	if dir.length() < 0.01:
		dir = -player.global_transform.basis.z
	dir = dir.normalized()
	var length := param("blade_wave", "length", 9.0)
	var origin := player.global_position + dir * 0.6
	var damage := param("blade_wave", "damage", 26.0) * stacks
	for node in HitQuery.box(player.get_world_3d(), origin, dir, length, param("blade_wave", "half_width", 0.9), HitQuery.LAYER_ENEMY, [player]):
		Combat.hit(node, damage, player.global_position, param("blade_wave", "knockback", 4.0), player._hero_opts({"area": true, "tag": "blade_wave"}))
	var tint := color("blade_wave", Color(1.0, 0.25, 0.2))
	var side := dir.cross(Vector3.UP) * 0.5
	var y := Vector3.UP * 0.9
	Fx.streak(player.get_parent(), origin + y, origin + dir * length + y, tint, 0.38, 0.4)
	Fx.streak(player.get_parent(), origin + y + side, origin + dir * length * 0.85 + y + side, tint, 0.14, 0.32)
	Fx.streak(player.get_parent(), origin + y - side, origin + dir * length * 0.85 + y - side, tint, 0.14, 0.32)
	Fx.streak(player.get_parent(), origin + Vector3.UP * 0.15, origin + dir * length + Vector3.UP * 0.15, tint, 0.25, 0.5)
	Fx.impact(player.get_parent(), origin + dir * length, 1.4, tint, 0.35)
	Audio.play("fantassin_blade_throw", player.global_position)


func _empowered_burst(at: Vector3) -> void:
	if not player.is_inside_tree():
		return
	var radius := param("skill_empower", "radius", 2.6)
	var stacks: int = player.special_count("skill_empower")
	_area(at, radius, param("skill_empower", "damage", 24.0) * stacks, param("skill_empower", "knockback", 3.0), "skill_empower")
	var tint := color("skill_empower", Color(0.3, 0.95, 0.85))
	Fx.impact(player.get_parent(), at, radius, tint, 0.4)
	Fx.ground_hit(player.get_parent(), at, radius, tint, 0.35)
	Fx.nova(player.get_parent(), at, radius, tint, 7, 0.3)


func _thorns(received: float, packet: RefCounted) -> void:
	var stacks: int = player.special_count("thorns")
	var attacker: Node = packet.source
	if stacks <= 0 or packet.soft or attacker == null or not is_instance_valid(attacker) or not (attacker is Node3D) \
			or attacker == player or str(packet.team) == "hero":
		return
	var foe := attacker as Node3D
	if foe.global_position.distance_to(player.global_position) > param("thorns", "range", 4.5):
		return   # tirs et frappes lointaines : seule la mêlée se pique sur la carapace
	var damage := thorns_damage(maxf(float(packet.base), received), param("thorns", "ratio", 0.6), param("thorns", "flat", 6.0), stacks)
	if Combat.hit(foe, damage, player.global_position, param("thorns", "knockback", 5.0), player._hero_opts({"tag": "thorns"})) > 0:
		if foe.has_method("stun"):
			foe.stun(param("thorns", "stun", 0.4))
		var tint := color("thorns", Color(0.82, 0.86, 0.92))
		Fx.beam(player.get_parent(), player.global_position + Vector3.UP * 1.0, foe.global_position + Vector3.UP * 0.9, tint, 0.16, 0.6)
		Fx.impact(player.get_parent(), foe.global_position, 0.9, tint, 0.3)


func _blood_nova(health_before: float) -> void:
	var stacks: int = player.special_count("blood_nova")
	if stacks <= 0 or not player.is_inside_tree():
		return
	var tick: int = player.get("_sim_tick")
	var max_hp: float = player.max_health
	if not nova_triggers(health_before, player.health, max_hp, param("blood_nova", "threshold", 0.35), tick, nova_ready_tick):
		return
	nova_ready_tick = tick + roundi(param("blood_nova", "cooldown", 25.0) * Engine.physics_ticks_per_second)
	player.health = minf(player.health + max_hp * param("blood_nova", "heal_ratio", 0.25) * stacks, max_hp)
	player.health_changed.emit(player.health, max_hp)
	var radius := param("blood_nova", "radius", 4.5)
	_area(player.global_position, radius, param("blood_nova", "damage", 20.0) * stacks, param("blood_nova", "knockback", 14.0), "blood_nova")
	var tint := color("blood_nova", Color(0.95, 0.92, 0.82))
	Fx.ground_hit(player.get_parent(), player.global_position, radius, tint, 0.6)
	Fx.ring(player.get_parent(), player.global_position, radius, tint, 0.6)
	Fx.nova(player.get_parent(), player.global_position, radius, tint, 10, 0.4)
	Fx.pillar(player.get_parent(), player.global_position, tint, 1.2, 5.0, 0.7)
	Audio.play("bulwark_pulse", player.global_position)


# --- Épiques de famille (lot 2) -------------------------------------------------------------------------------

## Éclats du bourreau : la victime projette des éclats vers les ennemis vivants les plus proches (sans tirage).
func _kill_shards(enemy: Node3D) -> void:
	var stacks: int = player.special_count("kill_shards")
	if stacks <= 0 or enemy == null or not is_instance_valid(enemy) or not player.is_inside_tree():
		return
	var at := enemy.global_position
	var reach := param("kill_shards", "range", 7.0)
	var foes: Array = []
	var spots: Array = []
	for node in HitQuery.disc(player.get_world_3d(), at, reach, HitQuery.LAYER_ENEMY, [player, enemy]):
		if node is Node3D and node != enemy:
			foes.append(node)
			spots.append((node as Node3D).global_position)
	var tint := color("kill_shards", Color(1.0, 0.3, 0.24))
	var damage := param("kill_shards", "damage", 16.0) * stacks
	for i in nearest(at, spots, int(param("kill_shards", "count", 2.0)), reach):
		var foe := foes[i] as Node3D
		Combat.hit(foe, damage, at, param("kill_shards", "knockback", 2.0), player._hero_opts({"tag": "kill_shards"}))
		Fx.streak(player.get_parent(), at + Vector3.UP * 0.9, foe.global_position + Vector3.UP * 0.9, tint, 0.16, 0.3)
		Fx.impact(player.get_parent(), foe.global_position, 0.8, tint, 0.25)


## Sang de la meute : toutes les N éliminations, onde qui soigne une part des PV max et repousse.
func _kill_pulse() -> void:
	var stacks: int = player.special_count("kill_pulse")
	if stacks <= 0 or not player.is_inside_tree():
		return
	var step := wave_step(kills_for_pulse, 1, int(param("kill_pulse", "kills_needed", 5.0)))
	kills_for_pulse = int(step[0])
	if int(step[1]) <= 0:
		return
	var max_hp: float = player.max_health
	player.health = minf(player.health + max_hp * param("kill_pulse", "heal_ratio", 0.06) * stacks, max_hp)
	player.health_changed.emit(player.health, max_hp)
	var radius := param("kill_pulse", "radius", 3.0)
	_area(player.global_position, radius, param("kill_pulse", "damage", 8.0) * stacks, param("kill_pulse", "knockback", 10.0), "kill_pulse")
	var tint := color("kill_pulse", Color(0.95, 0.92, 0.82))
	Fx.ring(player.get_parent(), player.global_position, radius, tint, 0.45)
	Fx.nova(player.get_parent(), player.global_position, radius, tint, 7, 0.3)


## Plaques réactives : tous les N coups reçus (pas les dégâts doux), onde qui repousse les ennemis proches.
func _guard_shock(packet: RefCounted) -> void:
	var stacks: int = player.special_count("guard_shock")
	if stacks <= 0 or packet.soft or str(packet.team) == "hero" or not player.is_inside_tree() or player.health <= 0.0:
		return
	var step := wave_step(blows_for_shock, 1, int(param("guard_shock", "blows_needed", 3.0)))
	blows_for_shock = int(step[0])
	if int(step[1]) <= 0:
		return
	var radius := param("guard_shock", "radius", 3.5)
	_area(player.global_position, radius, param("guard_shock", "damage", 12.0) * stacks, param("guard_shock", "knockback", 12.0), "guard_shock")
	var tint := color("guard_shock", Color(0.82, 0.86, 0.92))
	Fx.ground_hit(player.get_parent(), player.global_position, radius, tint, 0.4)
	Fx.ring(player.get_parent(), player.global_position, radius, tint, 0.4)
	Audio.play("bulwark_pulse", player.global_position)


## Arrivée fracassante : onde au point d'arrivée du dash, qui étourdit un instant.
func _dash_landing(to: Vector3) -> void:
	var stacks: int = player.special_count("dash_landing")
	if stacks <= 0 or not player.is_inside_tree():
		return
	var radius := param("dash_landing", "radius", 2.4)
	var stun := param("dash_landing", "stun", 0.3)
	for node in HitQuery.disc(player.get_world_3d(), to, radius, HitQuery.LAYER_ENEMY, [player]):
		if Combat.hit(node, param("dash_landing", "damage", 12.0) * stacks, to, param("dash_landing", "knockback", 4.0),
				player._hero_opts({"area": true, "tag": "dash_landing"})) > 0 and node.has_method("stun"):
			node.stun(stun)
	var tint := color("dash_landing", Color(0.75, 0.9, 1.0))
	Fx.ground_hit(player.get_parent(), to, radius, tint, 0.35)
	Fx.nova(player.get_parent(), to, radius, tint, 6, 0.25)


## Danse des lames : tourbillon tranchant autour du héros.
func _whirl(stacks: int) -> void:
	if not player.is_inside_tree():
		return
	var radius := param("whirl_cleave", "radius", 3.0)
	var at := player.global_position
	_area(at, radius, param("whirl_cleave", "damage", 14.0) * stacks, param("whirl_cleave", "knockback", 5.0), "whirl_cleave")
	var tint := color("whirl_cleave", Color(1.0, 0.25, 0.2))
	Fx.ring(player.get_parent(), at + Vector3.UP * 0.9, radius, tint, 0.3)
	Fx.ring(player.get_parent(), at + Vector3.UP * 0.3, radius * 0.85, tint, 0.35)
	Fx.nova(player.get_parent(), at, radius, tint, 8, 0.25)
	Audio.play("fantassin_blade_throw", at)
