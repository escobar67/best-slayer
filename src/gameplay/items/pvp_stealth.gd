extends RefCounted
## Cape de fumée (objet PvP n° 4, `pvp_items.json > items.cape_fumee`) et règle P-Furtif (GDD multijoueur-pvp.md,
## audit « objets de Rancune » du 2026-12-13, n° 4).
## Règle : un coup qui t'aurait touché arrive pendant ton dash (esquive réussie) → furtif `stealth_s` s, recharge
## `cooldown_s` s. Furtif veut dire, face à un héros ADVERSE : silhouette à `stealth_visible_alpha` d'opacité (jamais
## invisible), losange et barre de vie masqués, aucun ciblage automatique (bots), pleinement visible à moins de
## `reveal_radius_m` m. Les monstres perdent leur cible (`is_targetable_by_monsters`). Une attaque ou une compétence y met
## fin, et un coup porté depuis la furtivité n'a aucun bonus. L'état est décidé par l'hôte et répliqué (drapeau
## `SnapshotCodec.HERO_STEALTH`) ; l'allure est locale (ADR-0005) : chaque écran la calcule pour son propre héros.

const GameData := preload("res://src/core/game_data.gd")
const Rng := preload("res://src/core/rng.gd")
const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const RIM_SHADER := preload("res://assets/shaders/pvp_fumee_contour.gdshader")

const ITEM := "cape_fumee"
## Opacité vue par l'équipe du héros furtif (lui compris) : il se sait furtif sans se perdre de vue.
const ALLY_ALPHA_KEY := "ally_visible_alpha"

var player: Node3D
## Tick de simulation de fin de furtivité (hôte) ; −1 : pas furtif.
var end_tick := -1
## Tick à partir duquel une nouvelle esquive peut redéclencher la cape (hôte).
var ready_tick := 0
## Réplique : état reçu de l'hôte.
var net_active := false
var _meshes: Array = []
var _applied := 1.0
var _rim: ShaderMaterial
var _saved_overlays := {}


func _init(owner: Node3D) -> void:
	player = owner


## Paramètres de l'objet (`pvp_items.json > items.cape_fumee.params`).
static func params() -> Dictionary:
	var items: Dictionary = GameData.get_domain("pvp_items").get("items", {})
	return (items.get(ITEM, {}) as Dictionary).get("params", {})


static func secs(s: float) -> int:
	return roundi(s * Engine.physics_ticks_per_second)


## Esquive réussie qui déclenche la cape : objet porté, héros en dash, coup « dur » (pas une zone douce), recharge finie.
static func can_trigger(has_item: bool, dashing: bool, soft: bool, tick: int, ready: int) -> bool:
	return has_item and dashing and not soft and tick >= ready


## P-Furtif : un héros furtif est caché à `viewer` seulement si celui-ci est d'une autre équipe et à plus de `reveal` m.
static func hidden(stealthed: bool, same_team: bool, distance: float, reveal: float) -> bool:
	return stealthed and not same_team and distance > reveal


## Opacité du héros furtif vue par un écran : `foe_alpha` pour un adversaire hors de portée, `ally_alpha` pour son
## équipe, 1 sinon. Exemple (0,15 ; 0,55) : adversaire à 9 m → 0,15 ; adversaire à 3 m → 1 ; allié → 0,55.
static func view_alpha(stealthed: bool, same_team: bool, distance: float, reveal: float, foe_alpha: float,
		ally_alpha: float) -> float:
	if not stealthed:
		return 1.0
	if same_team:
		return ally_alpha
	return foe_alpha if distance > reveal else 1.0


## Vrai pendant la furtivité (hôte : décompte ; réplique : drapeau reçu).
func is_active() -> bool:
	if bool(player.get("replica")):
		return net_active
	return end_tick >= 0 and int(player.get("_sim_tick")) < end_tick


## Coup évité pendant l'invulnérabilité (relais de `Player.on_hit_evaded`, hôte seulement).
func on_hit_evaded(packet: RefCounted) -> void:
	if bool(player.get("replica")) or not Rng.is_authority() or bool(player.get("_dead")):
		return
	var has_item := int(player.call("special_count", ITEM)) > 0
	var tick := int(player.get("_sim_tick"))
	if not can_trigger(has_item, bool(player.get("is_dashing")), bool(packet.get("soft")), tick, ready_tick):
		return
	var p := params()
	end_tick = tick + secs(float(p.get("stealth_s", 1.0)))
	ready_tick = tick + secs(float(p.get("cooldown_s", 8.0)))
	_puff(p)


## Fin immédiate (attaque, compétence, ultime, mort).
func break_now() -> void:
	end_tick = -1


## Un tick du héros (relais de `HeroTick`) : une attaque lancée rompt la furtivité (hôte).
func tick() -> void:
	if end_tick < 0 or bool(player.get("replica")):
		return
	if bool(player.get("is_attacking")) or bool(player.get("_dead")) or int(player.get("_sim_tick")) >= end_tick:
		end_tick = -1


## P-Furtif vu depuis `viewer` (héros) : vrai si ce héros doit lui être caché (losange, barre, ciblage des bots).
func hidden_from(viewer: Node) -> bool:
	if viewer == null or viewer == player or not is_active():
		return false
	var same := str(viewer.get("pvp_team")) == str(player.get("pvp_team"))
	var d := (viewer as Node3D).global_position.distance_to(player.global_position)
	return hidden(true, same, d, float(params().get("reveal_radius_m", 4.0)))


## Allure locale (chaque image) : opacité de la silhouette pour le héros local `viewer` (null : aucun écran, rien).
func update_look(viewer: Node) -> void:
	var target := 1.0
	if viewer != null and is_instance_valid(viewer) and is_active():
		var p := params()
		var same := viewer == player or str(viewer.get("pvp_team")) == str(player.get("pvp_team"))
		var d := (viewer as Node3D).global_position.distance_to(player.global_position)
		target = view_alpha(true, same, d, float(p.get("reveal_radius_m", 4.0)),
			float(p.get("stealth_visible_alpha", 0.15)), float(p.get(ALLY_ALPHA_KEY, 0.55)))
	if is_equal_approx(target, _applied):
		return
	_applied = target
	if _meshes.is_empty():
		var root: Node = player.get("body") if player.get("body") != null else player
		for n: Node in root.find_children("*", "GeometryInstance3D", true, false):
			_meshes.append(n)
	if _rim == null:
		_rim = ShaderMaterial.new()
		_rim.shader = RIM_SHADER
		var p := params()
		_rim.set_shader_parameter("smoke", Color(str(p.get("smoke_color", "#9aa0a6"))))
		_rim.set_shader_parameter("strength", float(p.get("rim_strength", 0.8)))
	for m: Variant in _meshes:
		if not is_instance_valid(m):
			continue
		var g := m as GeometryInstance3D
		g.transparency = 1.0 - target
		# contour de fumée : la silhouette d'un furtif se lit toujours (P-Furtif), le corps s'efface
		if g is MeshInstance3D:
			var mi := g as MeshInstance3D
			if target < 1.0:
				if mi.material_overlay != _rim:
					_saved_overlays[mi] = mi.material_overlay   # contour d'un autre effet, rendu à la sortie
					mi.material_overlay = _rim
			elif _saved_overlays.has(mi):
				mi.material_overlay = _saved_overlays[mi]
				_saved_overlays.erase(mi)


## Bouffée de fumée grise au départ de la furtivité (présentation, hôte ; la réplique voit la silhouette s'effacer).
func _puff(p: Dictionary) -> void:
	if not player.is_inside_tree() or player.get_parent() == null:
		return
	var color := Color(str(p.get("smoke_color", "#9aa0a6")))
	var at := player.global_position + Vector3(0.0, 1.0, 0.0)
	for dir: Vector3 in [Vector3(1, 0.5, 0), Vector3(-1, 0.5, 0), Vector3(0, 0.5, 1), Vector3(0, 0.5, -1)]:
		ImpactSparks.spawn(player.get_parent(), at, dir, color, 6, 3.0, 0.5, 1.6)
