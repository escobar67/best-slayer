extends RefCounted
## Impact d'un coup du héros sur un ennemi (graphismes du 2026-11-22) : éclat en étoile, entaille en croissant qui
## barre la cible dans le sens du coup, onde de choc et, selon la qualité, une lumière brève qui éclaire la cible et le
## sol. Les trois couches partagent un shader (`assets/shaders/fx_hit_impact.gdshader`). Présentation seulement
## (ADR-0005) : aucune lecture de hasard de jeu, la variété vient d'un compteur global (`_count`), donc l'angle
## d'une entaille peut différer d'une partie à l'autre pour le même coup — sans effet sur la simulation.
## Coût : un ShaderMaterial et un tween par panneau ; au plus `layers_max` panneaux et `lights_max` lumières vivants.
##
## Exemple :
##   HitImpact.spawn(parent, point, sens, Color("#40F2D9"), HitImpact.HEAVY, cfg, 2)

const SHADER := preload("res://assets/shaders/fx_hit_impact.gdshader")

## Force du coup : coup de combo, coup lourd (finisher, critique, compétence), coup de zone (sans entaille).
const LIGHT := 0
const HEAVY := 1
const AREA := 2

static var _quad: QuadMesh
static var _count := 0
static var _lights_alive := 0
static var _layers_alive := 0


## Crée l'impact. `cfg` = feedback.json > impact ; `quality` 0 bas, 1 moyen, 2 haut ; `scale` = budget de lisibilité.
## Renvoie le nombre de couches créées (0 si rien n'est affiché).
static func spawn(parent: Node, pos: Vector3, dir: Vector3, color: Color, strength: int, cfg: Dictionary,
		quality := 2, scale := 1.0) -> int:
	if parent == null or not parent.is_inside_tree() or scale <= 0.0 or cfg.is_empty():
		return 0
	_count += 1
	var heavy := strength == HEAVY
	var k: Dictionary = cfg.get("heavy" if heavy else ("area" if strength == AREA else "light"), {})
	var mult := float(k.get("size", 1.0)) * scale
	var life := float(k.get("life_s", 0.14))
	var layers := 0
	# Plafond de panneaux vivants (coup de zone sur 60 ennemis) : au-delà, seul l'éclat est dessiné
	var crowded := _layers_alive >= int(cfg.get("layers_max", 48))
	var cam := parent.get_viewport().get_camera_3d() if parent.get_viewport() != null else null
	# Éclat en étoile : toujours
	layers += _layer(parent, pos, 0, color, float(cfg.get("star_size", 0.7)) * mult, life, float(_count) * 0.7,
		float(cfg.get("energy", 2.2)), float(cfg.get("star_mix", 0.45)))
	if crowded:
		return layers
	# Entaille : coups directs seulement, orientée dans le plan de l'écran perpendiculairement au coup
	if strength != AREA:
		var spin := _screen_angle(cam, dir) + (0.35 if _count % 2 == 0 else -0.35)
		layers += _layer(parent, pos, 1, color, float(cfg.get("cut_size", 1.0)) * mult, life * float(cfg.get("cut_life_mult", 1.6)),
			spin, float(cfg.get("energy", 2.2)))
	# Onde de choc : qualité moyenne et plus, ou coup lourd
	if (quality >= 1 or heavy) and float(cfg.get("wave_size", 1.1)) > 0.0:
		layers += _layer(parent, pos, 2, color, float(cfg.get("wave_size", 1.1)) * mult, life * float(cfg.get("wave_life_mult", 1.8)),
			0.0, float(cfg.get("energy", 2.2)) * 0.8)
	# Lumière brève : qualité haute (tous les coups) ou moyenne (coups lourds), plafonnée
	if (quality >= 2 or (quality == 1 and heavy)) and _lights_alive < int(cfg.get("lights_max", 4)):
		_flash_light(parent, pos, color, float(k.get("light_energy", 2.0)) * scale, float(cfg.get("light_range", 4.0)),
			float(cfg.get("light_s", 0.12)))
		layers += 1
	return layers


## Nombre de panneaux d'impact vivants (tests et diagnostic).
static func layers_alive() -> int:
	return _layers_alive


## Nombre de lumières d'impact allumées (tests et diagnostic).
static func lights_alive() -> int:
	return _lights_alive


## Angle, dans le plan de l'écran, de la perpendiculaire au sens du coup (l'entaille barre la cible).
static func _screen_angle(cam: Camera3D, dir: Vector3) -> float:
	if cam == null:
		return 0.0
	var side := dir.cross(Vector3.UP)
	if side.length() < 0.01:
		return 0.0
	var b := cam.global_basis
	return atan2(side.dot(b.y) + 0.0001, side.dot(b.x))


static func _layer(parent: Node, pos: Vector3, mode: int, color: Color, size: float, life: float, spin: float,
		energy: float, white_cap := 1.0) -> int:
	if _quad == null:
		_quad = QuadMesh.new()
		_quad.size = Vector2(2.0, 2.0)
	var mi := MeshInstance3D.new()
	mi.mesh = _quad
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	# Le panneau est redimensionné dans le shader : élargir l'AABB pour ne pas être coupé au bord de l'écran
	mi.extra_cull_margin = size * 2.0
	var mat := ShaderMaterial.new()
	mat.shader = SHADER
	mat.set_shader_parameter("color", color)
	mat.set_shader_parameter("mode", mode)
	mat.set_shader_parameter("size", size)
	mat.set_shader_parameter("spin", spin)
	mat.set_shader_parameter("energy", energy)
	mat.set_shader_parameter("seed", float(_count % 13) * 2.3)
	mat.set_shader_parameter("white_cap", white_cap)
	mi.material_override = mat
	parent.add_child(mi)
	mi.global_position = pos
	_layers_alive += 1
	mi.tree_exiting.connect(func() -> void: _layers_alive = maxi(_layers_alive - 1, 0))
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.02))
	tw.tween_callback(mi.queue_free)
	return 1


## Lumière brève partagée par les effets des héros, soumise au même plafond (`cap` lumières vivantes au plus).
## Renvoie vrai si la lumière a été créée.
static func flash_light(parent: Node, pos: Vector3, color: Color, energy: float, light_range: float, life: float,
		cap := 4) -> bool:
	if parent == null or not parent.is_inside_tree() or _lights_alive >= cap:
		return false
	_flash_light(parent, pos, color, energy, light_range, life)
	return true


static func _flash_light(parent: Node, pos: Vector3, color: Color, energy: float, light_range: float, life: float) -> void:
	var light := OmniLight3D.new()
	light.light_color = color.lerp(Color.WHITE, 0.25)
	light.light_energy = energy
	light.omni_range = light_range
	light.omni_attenuation = 1.6
	light.shadow_enabled = false
	light.light_specular = 0.6
	parent.add_child(light)
	light.global_position = pos + Vector3(0.0, 0.4, 0.0)
	_lights_alive += 1
	light.tree_exiting.connect(func() -> void: _lights_alive = maxi(_lights_alive - 1, 0))
	var tw := light.create_tween()
	tw.tween_property(light, "light_energy", 0.0, maxf(life, 0.02)).set_ease(Tween.EASE_IN)
	tw.tween_callback(light.queue_free)
