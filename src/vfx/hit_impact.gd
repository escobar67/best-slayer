extends RefCounted
## Impact d'un coup du héros sur un ennemi (graphismes du 2026-11-22) : éclat en étoile, entaille en croissant qui
## barre la cible dans le sens du coup, onde de choc et, selon la qualité, une lumière brève qui éclaire la cible et le
## sol. Les trois couches partagent un shader (`assets/shaders/fx_hit_impact.gdshader`). Présentation seulement
## (ADR-0005) : aucune lecture de hasard de jeu, la variété vient d'un compteur global (`_count`), donc l'angle
## d'une entaille peut différer d'une partie à l'autre pour le même coup — sans effet sur la simulation.
## Coût : un seul ShaderMaterial partagé (paramètres par instance, audit point 48) et un tween par panneau ; au plus `layers_max` panneaux et `lights_max` lumières vivants.
##
## Exemple :
##   HitImpact.spawn(parent, point, sens, Color("#40F2D9"), HitImpact.HEAVY, cfg, 2)

const SHADER := preload("res://assets/shaders/fx_hit_impact.gdshader")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")
const GameData := preload("res://src/core/game_data.gd")

## Force du coup : coup de combo, coup lourd (finisher, critique, compétence), coup de zone (sans entaille).
const LIGHT := 0
const HEAVY := 1
const AREA := 2

static var _quad: QuadMesh
## Matériau unique de tous les panneaux : couleur, mode, taille… sont des `instance uniform` (audit point 48)
static var _mat: ShaderMaterial
static var _count := 0
static var _lights_alive := 0
static var _layers_alive := 0
# Points où une gerbe GPU d'étincelles est partie pendant l'image en cours (secours CPU de feedback_service._sparks)
static var _sparks_frame := -1
static var _sparks_points: Array[Vector3] = []


## Couleur de l'éclat en étoile AAA : couleur du coup éclaircie de `flare_white` (clé du palier `a`, sinon `aaa`) et
## opacité `flare_alpha` (palier, sinon `aaa`, sinon 1). Le critique est adouci (audit du 2026-12-04, point 36 : son
## éclat effaçait la cible et le héros). Mélange additif : l'opacité module directement la lumière ajoutée.
##   HitImpact.flare_color(aaa, aaa["crit"], Color.CYAN).a == aaa["crit"]["flare_alpha"]
static func flare_color(aaa: Dictionary, a: Dictionary, color: Color) -> Color:
	var c := color.lerp(Color.WHITE, float(a.get("flare_white", aaa.get("flare_white", 0.3))))
	c.a = clampf(float(a.get("flare_alpha", aaa.get("flare_alpha", 1.0))), 0.0, 1.0)
	return c


## Crée l'impact. `cfg` = feedback.json > impact ; `quality` 0 bas, 1 moyen, 2 haut ; `scale` = budget de lisibilité.
## `tier` « crit » ou « finisher » (coups directs) prend la gerbe `aaa > <tier>` : éclat plus gros, entaille plus marquée,
## plus d'étincelles. `photo` (mode photosensible, lu sur FlashGate) : `photosensitive > flare_mult` sur l'éclat et
## aucune lumière si `photosensitive > lights` est faux. Toujours au plus UNE lumière par coup.
## Renvoie le nombre de couches créées (0 si rien n'est affiché).
##   HitImpact.spawn(parent, point, sens, couleur, HitImpact.HEAVY, cfg, 2, 1.0, "crit", false)
static func spawn(parent: Node, pos: Vector3, dir: Vector3, color: Color, strength: int, cfg: Dictionary,
		quality := 2, scale := 1.0, tier := "", photo := false) -> int:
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
	var ps: Dictionary = cfg.get("photosensitive", {}) if photo and cfg.get("photosensitive") is Dictionary else {}
	var flare_k := float(ps.get("flare_mult", 1.0))
	# Impact AAA (2026-11-23, `impact > aaa`) : éclat en étoile animé et gerbe d'étincelles GPU étirées dans le sens
	# du coup ; braises et fumée sur les coups lourds. Les émetteurs sont réutilisés (fx_bursts.gd).
	var aaa: Dictionary = cfg.get("aaa", {})
	var tier_cut := -1.0
	if not aaa.is_empty():
		var a: Dictionary = aaa.get("heavy" if heavy else ("area" if strength == AREA else "light"), {})
		if tier != "" and strength != AREA and aaa.get(tier) is Dictionary:
			a = aaa[tier]
		tier_cut = float(a.get("cut", -1.0))
		var flat := Vector3(dir.x, 0.0, dir.z)
		flat = flat.normalized() if flat.length() > 0.01 else Vector3.UP
		# Planches animées (audit AAA 2026-12-09, constat 16) : éclat, gerbe et fumée animés, dissous par érosion ;
		# l'éclat fixe (fx_flare) n'est plus lancé quand la planche l'a remplacé (flipbooks > replace_flare)
		var fb := FxFlipbooks.play(parent, flipbook_effect(strength, tier), pos, flat, color, scale, quality, photo)
		if fb > 0:
			layers += 1
		if not (fb > 0 and bool(FxFlipbooks.cfg().get("replace_flare", false))) and FxBursts.emit(parent, FxBursts.FLARE,
				pos, Vector3.UP, flare_color(aaa, a, color), 1, 1.0, float(a.get("flare", 1.0)) * scale * flare_k):
			layers += 1
		var sparks := roundi(float(a.get("sparks", 10)) * scale)
		# Gerbe nette et directionnelle (2026-12-03) : cône étroit (spread_deg) et vie courte (life_s), lus du JSON
		var spreads: Dictionary = aaa.get("spread_deg", {}) if aaa.get("spread_deg") is Dictionary else {}
		var spread := float(spreads.get("heavy" if heavy else "light", -1.0))
		var spark_life := float(aaa.get("life_s", 0.0)) / float(FxBursts.PRESETS[FxBursts.SPARKS]["life"])
		if sparks > 0 and FxBursts.emit(parent, FxBursts.SPARKS, pos, (flat + Vector3.UP * 0.45).normalized(), color,
				sparks, float(a.get("spark_speed", 1.0)), 1.0, spark_life if spark_life > 0.0 else 1.0, spread):
			layers += 1
			_note_sparks(pos)
		if quality >= 1 and int(a.get("embers", 0)) > 0:
			FxBursts.emit(parent, FxBursts.EMBERS, pos, Vector3.UP, color, int(a.get("embers", 0)))
		if quality >= 1 and int(a.get("smoke", 0)) > 0:
			FxBursts.emit(parent, FxBursts.SMOKE, pos - Vector3.UP * 0.3, Vector3.UP, Color(0.55, 0.57, 0.62),
				int(a.get("smoke", 0)), 1.0, 0.8)
	else:
		# Éclat en étoile (rendu du 2026-11-22)
		layers += _layer(parent, pos, 0, color, float(cfg.get("star_size", 0.7)) * mult * flare_k, life, float(_count) * 0.7,
			float(cfg.get("energy", 2.2)), float(cfg.get("star_mix", 0.45)))
	if crowded:
		return layers
	# Entaille : coups directs seulement, orientée dans le plan de l'écran perpendiculairement au coup
	# En style AAA, l'entaille plate est réduite (`aaa > cut`) et réservée aux coups lourds : en grand, elle formait
	# deux « ailes » blanches qui cachaient l'ennemi touché (capture du 2026-11-23)
	var cut := 1.0 if aaa.is_empty() else ((tier_cut if tier_cut >= 0.0 else float(aaa.get("cut", 0.4))) if heavy else 0.0)
	if strength != AREA and cut > 0.0:
		var spin := _screen_angle(cam, dir) + (0.35 if _count % 2 == 0 else -0.35)
		layers += _layer(parent, pos, 1, color, float(cfg.get("cut_size", 1.0)) * mult * cut, life * float(cfg.get("cut_life_mult", 1.6)),
			spin, float(cfg.get("energy", 2.2)))
	# Onde de choc : qualité moyenne et plus, ou coup lourd
	if (quality >= 1 or heavy) and float(cfg.get("wave_size", 1.1)) > 0.0:
		layers += _layer(parent, pos, 2, color, float(cfg.get("wave_size", 1.1)) * mult, life * float(cfg.get("wave_life_mult", 1.8)),
			0.0, float(cfg.get("energy", 2.2)) * 0.8)
	# Lumière brève : qualité haute (tous les coups) ou moyenne (coups lourds), plafonnée
	if bool(ps.get("lights", true)) and (quality >= 2 or (quality == 1 and heavy)) \
			and _lights_alive < int(cfg.get("lights_max", 4)):
		_flash_light(parent, pos, color, float(k.get("light_energy", 2.0)) * scale, float(cfg.get("light_range", 4.0)),
			float(cfg.get("light_s", 0.12)))
		layers += 1
	return layers


## Effet de planches animées d'un coup (`feedback.json > flipbooks > effects`) : palier crit / finisher des coups
## directs, sinon force du coup. Pure.
##   HitImpact.flipbook_effect(HitImpact.HEAVY, "finisher") == "hit_finisher"
static func flipbook_effect(strength: int, tier := "") -> String:
	if strength == AREA:
		return "hit_area"
	if tier != "":
		return "hit_" + tier
	return "hit_heavy" if strength == HEAVY else "hit_light"


## Vrai si `spawn` a lancé une gerbe GPU d'étincelles au point `pos` (à 1 cm près) pendant l'image en cours.
## Sert au secours de `Feedback._sparks` : sans gerbe GPU (impact > aaa absent, budget P3 épuisé, réservoir plein),
## le coup du héros reprend la gerbe CPU au lieu de rester sans étincelle.
##   if not HitImpact.sparks_emitted_at(point): ImpactSparks.spawn(...)
static func sparks_emitted_at(pos: Vector3) -> bool:
	if _sparks_frame != Engine.get_process_frames():
		return false
	for p in _sparks_points:
		if p.distance_squared_to(pos) < 0.0001:
			return true
	return false


static func _note_sparks(pos: Vector3) -> void:
	var frame := Engine.get_process_frames()
	if frame != _sparks_frame:
		_sparks_frame = frame
		_sparks_points.clear()
	_sparks_points.append(pos)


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


## Matériau partagé par tous les panneaux d'impact (créé au premier appel).
static func shared_material() -> ShaderMaterial:
	if _mat == null:
		_mat = ShaderMaterial.new()
		_mat.shader = SHADER
	return _mat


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
	mi.material_override = shared_material()
	mi.set_instance_shader_parameter("color", color)
	mi.set_instance_shader_parameter("mode", mode)
	mi.set_instance_shader_parameter("size", size)
	mi.set_instance_shader_parameter("spin", spin)
	mi.set_instance_shader_parameter("energy", energy)
	mi.set_instance_shader_parameter("seed", float(_count % 13) * 2.3)
	mi.set_instance_shader_parameter("white_cap", white_cap)
	mi.set_instance_shader_parameter("life", 0.0)
	parent.add_child(mi)
	mi.global_position = pos
	_layers_alive += 1
	mi.tree_exiting.connect(func() -> void: _layers_alive = maxi(_layers_alive - 1, 0))
	var tw := mi.create_tween()
	tw.tween_method(func(v: float) -> void: mi.set_instance_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.02))
	tw.tween_callback(mi.queue_free)
	return 1


## Lumière brève partagée par les effets des héros, soumise au même plafond : `cap` lumières vivantes au plus, et jamais
## moins que `impact > lights_max` (lumières des attaques, 2026-12-08). Renvoie vrai si la lumière a été créée.
static func flash_light(parent: Node, pos: Vector3, color: Color, energy: float, light_range: float, life: float,
		cap := 4) -> bool:
	if parent == null or not parent.is_inside_tree() or _lights_alive >= maxi(cap, int(_impact_cfg().get("lights_max", 4))):
		return false
	_flash_light(parent, pos, color, energy, light_range, life)
	return true


## Lumière d'un impact au sol (pilon d'un boss, coup de bouclier du Tank, explosion d'un Pétard, plongeon du héros ;
## appelée par `Fx.impact`) : énergie selon le rayon, réglages `impact > ground_light`. Rien en qualité basse ni en mode
## photosensible (`photosensitive > lights`). Renvoie vrai si la lumière a été créée.
##   HitImpact.ground_light(parent, centre, 4.0, Color("#E0331F"), 2, false)
static func ground_light(parent: Node, pos: Vector3, radius: float, color: Color, quality: int, photo: bool) -> bool:
	var cfg := _impact_cfg()
	var g: Dictionary = cfg.get("ground_light", {})
	if g.is_empty() or quality < int(g.get("min_quality", 1)):
		return false
	if photo and not bool((cfg.get("photosensitive", {}) as Dictionary).get("lights", true)):
		return false
	var e := ground_energy(g, radius)
	return flash_light(parent, pos + Vector3.UP * (float(g.get("height", 1.0)) - 0.4), color, e,
		maxf(radius * float(g.get("range_mult", 2.0)), float(g.get("range_min", 4.0))), float(g.get("life_s", 0.3)))


## Énergie de la lumière d'un impact au sol de rayon `radius` (m), plafonnée. Pure.
##   ground_energy({"energy": 2.0, "energy_per_m": 0.5, "max_energy": 6.0}, 4.0) == 4.0
static func ground_energy(g: Dictionary, radius: float) -> float:
	return minf(float(g.get("energy", 2.0)) + float(g.get("energy_per_m", 0.5)) * radius, float(g.get("max_energy", 6.0)))


## Énergie, portée et durée réellement données à une lumière d'attaque : celles de l'appelant × `impact > light_boost`
## (rendu AAA du 2026-12-08 : lumières trop faibles et trop brèves pour éclairer le sol et les murs). Pure.
##   boosted({"energy_mult": 2.0, "range_mult": 1.5, "life_mult": 1.5}, 1.0, 4.0, 0.2) == Vector3(2.0, 6.0, 0.3)
static func boosted(boost: Dictionary, energy: float, light_range: float, life: float) -> Vector3:
	return Vector3(energy * float(boost.get("energy_mult", 1.0)), light_range * float(boost.get("range_mult", 1.0)),
		life * float(boost.get("life_mult", 1.0)))


static func _impact_cfg() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return GameData.get_domain("feedback").get("impact", {})


static func _flash_light(parent: Node, pos: Vector3, color: Color, energy: float, light_range: float, life: float) -> void:
	var boost: Dictionary = _impact_cfg().get("light_boost", {})
	var v := boosted(boost, energy, light_range, life)
	var light := OmniLight3D.new()
	light.light_color = color.lerp(Color.WHITE, float(boost.get("white_mix", 0.25)))
	light.light_energy = v.x
	light.omni_range = v.y
	light.omni_attenuation = float(boost.get("attenuation", 1.6))
	light.shadow_enabled = false
	light.light_specular = float(boost.get("specular", 0.6))
	parent.add_child(light)
	light.global_position = pos + Vector3(0.0, 0.4, 0.0)
	_lights_alive += 1
	light.tree_exiting.connect(func() -> void: _lights_alive = maxi(_lights_alive - 1, 0))
	var tw := light.create_tween()
	# Montée très brève puis extinction : l'éclair se lit comme un coup, pas comme une ampoule
	light.light_energy = 0.0
	var rise := clampf(float(boost.get("rise_s", 0.03)), 0.0, v.z * 0.5)
	tw.tween_property(light, "light_energy", v.x, rise)
	tw.tween_property(light, "light_energy", 0.0, maxf(v.z - rise, 0.02)).set_ease(Tween.EASE_IN)
	tw.tween_callback(light.queue_free)
