extends Node3D

const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const BossZones := preload("res://src/gameplay/bosses/boss_zones.gd")
const TelegraphDecal := preload("res://src/vfx/telegraph_decal.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")
const FxGroundZone := preload("res://src/vfx/aaa/fx_ground_zone.gd")
## Danger au sol télégraphié : cercle d'avertissement, puis soit une explosion unique (burst_damage > 0),
## soit une zone qui brûle pendant `duration` (dps). Touche seulement les héros.

var radius := 1.5
var warn_time := 0.3
var duration := 3.0
var dps := 6.0
var burst_damage := 0.0
var damage_type := "feu"
var tick_interval := 0.5
var burst_knockback := 8.0
var color := Color(1.0, 0.5, 0.1)
## Opacité de la zone active (flaque, brûlure). Plus bas quand beaucoup de zones se chevauchent.
var active_alpha := 0.65
## Opacité de référence de `active_alpha` : à 0,65, la zone a la force normale d'un télégraphe (TelegraphDecal)
const ACTIVE_ALPHA_REF := 0.65
## Hauteur du disque au-dessus du sol (au-dessus des marques des boss, sous les pieds)
const DISC_HEIGHT := 0.04
var sound := ""

var _t := 0.0
## Télégraphe au sol (audit visuel du 2026-12-03, axe 2) : la jauge se remplit pendant l'avertissement, puis la
## zone reste pleine tant qu'elle brûle
var _mat: ShaderMaterial
var _disc: MeshInstance3D
var _tick := 0.0
## Prochaine relance des planches animées de la zone (s ; visuel local, constat 16)
var _fx_left := 0.0
## Effet en couches de la zone (sol peint, flammes, braises, fumée, lumière ; retour AAA du 2026-12-10). Visuel local,
## nœud frère (il survit à la zone le temps de sa fin animée). null si la couleur ne porte aucun genre connu.
var _ground_fx: Node3D
## Genre de l'effet ("fire", "lightning", "acid" ; `FxGroundZone.kind_of` de la couleur, répliquée chez l'invité)
var _fx_kind := ""


func _ready() -> void:
	add_to_group("hazard")
	_disc = MeshInstance3D.new()
	var disc := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = BossZones.sector_triangles(0.0, TAU, 0.0, radius, 36)
	disc.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	_disc.mesh = disc
	_disc.position.y = DISC_HEIGHT
	_mat = TelegraphDecal.sector(Color(color.r, color.g, color.b, 0.3), 0.0, radius)
	_disc.material_override = _mat
	_disc.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(_disc)
	# Rideau de lumière sur le pourtour (zones AAA du 2026-12-08)
	TelegraphDecal.attach_curtain(_disc)
	_fx_kind = FxGroundZone.kind_of(color, DangerPalette.config())
	tree_exiting.connect(_end_ground_fx)


func _physics_process(delta: float) -> void:
	_t += delta
	if _t < warn_time:
		TelegraphDecal.set_progress(_mat, _t / warn_time)
		# Zone qui explose (foudre de l'Instable) : l'effet naît dès l'avertissement et se charge. Pas dans `_ready` :
		# l'appelant pose la position APRÈS add_child, l'effet naissait au centre de l'arène (arc géant vu le 2026-12-10)
		if _ground_fx == null and burst_damage > 0.0 and _fx_kind == "lightning":
			_spawn_ground_fx()
		if _ground_fx != null and is_instance_valid(_ground_fx):
			_ground_fx.call("set_charge", _t / warn_time)
		return
	if burst_damage > 0.0:
		if sound != "":
			Audio.play(sound, global_position)
		_hurt(burst_damage)
		Fx_ring()
		_zone_flipbook()
		_burst_ground_fx()
		TelegraphDecal.set_progress(_mat, 1.0)
		TelegraphDecal.burn_out(_disc, get_parent())   # la zone flambe puis se consume (visuel local)
		queue_free()
		return
	TelegraphDecal.set_progress(_mat, 1.0)
	TelegraphDecal.set_opacity(_mat, 0.3 * active_alpha / ACTIVE_ALPHA_REF)
	if _ground_fx == null and _fx_kind != "":
		_spawn_ground_fx()
	if _ground_fx == null:
		_fx_left -= delta
		if _fx_left <= 0.0:
			_fx_left = _zone_flipbook()
	_tick -= delta
	if _tick <= 0.0:
		_tick = tick_interval
		_hurt(dps * tick_interval)
	if _t >= warn_time + duration:
		if _ground_fx != null:
			_end_ground_fx()   # la flaque refroidit et se dissout (fin animée de l'effet en couches)
		else:
			TelegraphDecal.burn_out(_disc, get_parent())   # la flaque s'éteint en se consumant
		queue_free()


func _hurt(amount: float) -> void:
	for hero in HitQuery.disc(get_world_3d(), global_position, radius, HitQuery.LAYER_HERO):
		Combat.hit(hero, amount, global_position, 0.0 if burst_damage <= 0.0 else burst_knockback,
				{"type": damage_type, "team": "enemy", "area": true, "soft": burst_damage <= 0.0, "tag": "hazard"})


func Fx_ring() -> void:
	var fx := preload("res://src/core/fx.gd")
	var shown := preload("res://src/core/danger_palette.gd").adapt(color)   # mode daltonien (audit point 37)
	fx.ring(get_parent(), global_position, radius, Color(shown.r, shown.g, shown.b, 0.9))


## Planches animées de la zone (audit AAA 2026-12-09, constat 16) : arcs bleus d'une zone de foudre, langues de flamme
## d'une flaque de feu, choisis par la couleur de la zone (`flipbooks > zone_effects`, répliquée chez l'invité) et
## teintés au mode daltonien. Visuel local seulement. Renvoie le délai avant la relance (`flipbooks > zone_refresh_s`).
func _zone_flipbook() -> float:
	var effect := FxFlipbooks.zone_effect(color, DangerPalette.config())
	if effect != "" and get_parent() != null:
		var shown := DangerPalette.adapt(color)
		preload("res://src/core/fx.gd").flipbook(get_parent(), effect, global_position, Vector3.UP,
			Color(shown.r, shown.g, shown.b, 1.0), FxFlipbooks.zone_size(radius))
	return maxf(float(FxFlipbooks.cfg().get("zone_refresh_s", 0.6)), 0.1)


## Pose l'effet en couches de la zone (`FxGroundZone`) à côté d'elle, à la qualité et au mode photosensible des options.
## Le disque de télégraphe s'efface (`zones > hide_telegraph_when_active`) : le bord qui brûle marque le danger.
func _spawn_ground_fx() -> void:
	if get_parent() == null or not is_inside_tree():
		return
	var fb := get_tree().root.get_node_or_null(^"Feedback")
	var q := int(fb.call("fx_quality")) if fb != null and fb.has_method("fx_quality") else 2
	var photo := bool(fb.get("photosensitive")) if fb != null else false
	_ground_fx = FxGroundZone.create(get_parent(), global_position, radius, color, _fx_kind, q, photo)
	if _ground_fx == null:
		_fx_kind = ""
		return
	_ground_fx.call("set_body_scale", active_alpha / ACTIVE_ALPHA_REF)
	if burst_damage <= 0.0 and bool(FxGroundZone.cfg().get("hide_telegraph_when_active", true)):
		_disc.visible = false


## Éclat de l'effet d'une zone qui explose : créé s'il manque (impact d'acide), puis brûlure qui reste `after_s` s.
func _burst_ground_fx() -> void:
	if _ground_fx == null and _fx_kind != "":
		_spawn_ground_fx()
	if _ground_fx == null or not is_instance_valid(_ground_fx):
		return
	_ground_fx.call("burst")
	_ground_fx.call("end_after", float(FxGroundZone.kind_cfg(_fx_kind).get("after_s", 1.0)))
	_ground_fx = null


func _end_ground_fx() -> void:
	if _ground_fx != null and is_instance_valid(_ground_fx):
		_ground_fx.call("end")
	_ground_fx = null
