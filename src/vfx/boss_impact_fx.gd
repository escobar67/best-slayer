extends RefCounted
## Impacts au sol des boss (audit extérieur du 2026-12-13, production/audits/2026-12-13-ondes-boss.md) : remplace la
## flaque de lumière colorée `Fx.ring`, qui débordait de 2,3 à 2,6 fois la zone qui frappe (P0-1, P0-2) et se lisait
## comme un cercle plat. Chaque impact tient EXACTEMENT dans sa zone :
##   - éclat central bref (≤ `flash_share` × rayon), lumière réelle de portée 1,2 × rayon qui s'éteint en 0,25 s ;
##   - poussière qui roule au sol sur le bord de la zone (jamais au-delà de rayon + 0,5 m) ;
##   - éclats de la matière du boss (pierre, ferraille, cristal, bile), déformation de l'air au rayon exact ;
##   - son propre au boss (3 couches mixées, variantes) et secousse atténuée par la distance au héros LOCAL (P0-5, P1-14),
##     avec coup de caméra depuis l'impact (P1-13).
## Formes : disque (`disc`), secteur du Cadran (`sector`), rectangle de la Presse (`rect`).
## Les réglages sont des données : `feedback.json > boss_impacts` (signatures de matière par boss, secousses par
## attaque). Présentation seulement (ADR-0005) : les dégâts restent décidés par le script du boss. Chaque effet posé chez
## l'hôte porte la méta `fx_event` et est rejoué chez les invités par ses paramètres (`replay`), secousse comprise.
##
## Exemple : `BossImpactFx.disc(get_parent(), centre, 4.0, "contremaitre", "pilon")`

const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")
const ShockwaveFx := preload("res://src/vfx/shockwave_fx.gd")
const GameData := preload("res://src/core/game_data.gd")

## Genres d'effets rejoués chez l'invité (event_batch.gd > E_FX).
const KINDS := ["disc", "sector", "rect", "wall", "shock"]


## Réglages (`feedback.json > boss_impacts`).
static func settings() -> Dictionary:
	return GameData.get_domain("feedback").get("boss_impacts", {})


## Signature de matière du boss `boss_id` (`boss_impacts > bosses`, puis `signatures`).
static func signature_name(boss_id: String) -> String:
	return str((settings().get("bosses", {}) as Dictionary).get(boss_id, "forge"))


## Réglages de secousse d'une attaque : `boss_impacts > attacks > "<boss>.<attaque>"` ({} si absente).
static func attack_cfg(boss_id: String, attack: String) -> Dictionary:
	return (settings().get("attacks", {}) as Dictionary).get("%s.%s" % [boss_id, attack], {})


## F — trauma ressenti à `distance` m d'un impact de trauma `trauma` et de rayon de ressenti `radius_m` :
## `trauma × max((1 − d/R)², part_min)` ; la part minimale garde un frémissement à l'autre bout de l'arène.
##   felt_trauma(0.6, 30.0, 15.0, 0.15)  # → 0.15
static func felt_trauma(trauma: float, radius_m: float, distance: float, min_share: float) -> float:
	if trauma <= 0.0:
		return 0.0
	var k := clampf(1.0 - distance / maxf(radius_m, 0.01), 0.0, 1.0)
	return trauma * maxf(k * k, clampf(min_share, 0.0, 1.0))


## Impact en disque de rayon `radius` m au point `center` (pilon, chute, griffes, crash, atterrissage).
static func disc(world: Node, center: Vector3, radius: float, boss_id: String, attack: String) -> void:
	if not _ok(world):
		return
	var at := Vector3(center.x, 0.0, center.z)
	var look := ShockwaveFx.signature(signature_name(boss_id))
	var holder := _holder(world, ["disc", [at, radius, boss_id, attack]])
	var flash_r := radius * float(settings().get("flash_share", 0.35))
	FxBursts.emit(world, FxBursts.FLARE, at + Vector3.UP * 0.4, Vector3.UP, _c(look, "flash", "#FFE0B8"), 2, 1.0,
			flash_r * 2.0, 0.8)
	_edge_ring(holder, at, radius, look)
	_light(holder, at, radius, look)
	FxShock.spawn(world, at, radius, 0.35, 1.2, _c(look, "dust", "#6E655C"), 0.06)
	if bool(attack_cfg(boss_id, attack).get("crater", false)):
		crater(world, at, radius)
	_feel(world, at, boss_id, attack, look)


## Détonation d'un secteur (Cadran de l'Astrarique) : angle de départ `a0`, ouverture `width` rad, rayon `radius` m.
## Éclats le long des deux rayons et de l'arc, colonne de lumière courte au barycentre ; rien hors du secteur (P0-2).
static func sector(world: Node, center: Vector3, a0: float, width: float, radius: float, boss_id: String,
		attack: String, feel := true) -> void:
	if not _ok(world):
		return
	var at := Vector3(center.x, 0.0, center.z)
	var look := ShockwaveFx.signature(signature_name(boss_id))
	var holder := _holder(world, ["sector", [at, a0, width, radius, boss_id, attack, feel]])
	var shard := _c(look, "debris_color", "#B98CFF")
	var kind := ShockwaveFx._kind(str(look.get("debris", "embers")))
	var step := float(settings().get("sector_step_m", 2.2))
	# Bords : deux rayons et l'arc, une gerbe tous les `step` m
	for edge in 2:
		var a := a0 + width * float(edge)
		var dir := Vector3(cos(a), 0.0, sin(a))
		var n := maxi(ceili(radius / step), 2)
		for i in n:
			var p := at + dir * (radius * (float(i) + 0.5) / float(n))
			FxBursts.emit(world, kind, p + Vector3.UP * 0.2, Vector3.UP, shard, 6, 0.8, 1.2, 1.4)
	var arc_n := maxi(ceili(radius * width / step), 2)
	for i in arc_n:
		var a := a0 + width * (float(i) + 0.5) / float(arc_n)
		FxBursts.emit(world, kind, at + Vector3(cos(a), 0.2, sin(a)) * radius, Vector3.UP, shard, 6, 0.8, 1.2, 1.4)
	# Colonne de lumière au barycentre du secteur (2/3 du rayon sur la bissectrice)
	var mid := a0 + width * 0.5
	var bary := at + Vector3(cos(mid), 0.0, sin(mid)) * radius * 0.62
	FxBursts.emit(world, FxBursts.FLARE, bary + Vector3.UP * 1.0, Vector3.UP, _c(look, "flash", "#E8D2FF"), 2, 1.0,
			radius * 0.35, 1.2)
	_light(holder, bary, radius * 0.6, look)
	if feel:
		_feel(world, bary, boss_id, attack, look)


## Impact rectangulaire (Presse du Recycleur) : de `from`, sur `length` m dans `dir`, `width` m de large (P0-3).
## Deux lignes de poussière jaillissent des bords longs, étincelles sur le bord avant, sol écrasé une fraction de seconde.
static func rect(world: Node, from: Vector3, dir: Vector3, length: float, width: float, boss_id: String,
		attack: String) -> void:
	if not _ok(world):
		return
	var at := Vector3(from.x, 0.0, from.z)
	var fwd := Vector3(dir.x, 0.0, dir.z).normalized()
	if fwd.length() < 0.5:
		fwd = Vector3.FORWARD
	var side := fwd.cross(Vector3.UP).normalized()
	var look := ShockwaveFx.signature(signature_name(boss_id))
	var holder := _holder(world, ["rect", [at, fwd, length, width, boss_id, attack]])
	var dust := _c(look, "dust", "#5E5850")
	var step := float(settings().get("rect_step_m", 1.5))
	var n := maxi(ceili(length / step), 2)
	for s in [-1.0, 1.0]:
		for i in n:
			var p: Vector3 = at + fwd * (length * (float(i) + 0.5) / float(n)) + side * (width * 0.5 * s)
			# Soufflée vers l'extérieur, comme chassée par la plaque qui s'abat
			FxBursts.emit(world, FxBursts.SMOKE, p + Vector3.UP * 0.3, (side * s + Vector3.UP * 0.5).normalized(),
					Color(dust, 0.8), 3, 1.6, 1.3, 0.9)
	var front := at + fwd * length
	FxBursts.emit(world, FxBursts.SPARKS, front + Vector3.UP * 0.3, (fwd + Vector3.UP * 0.4).normalized(),
			_c(look, "ember", "#FF8A2A"), 26, 1.2)
	FxBursts.emit(world, ShockwaveFx._kind(str(look.get("debris", "scrap"))), at + fwd * length * 0.5 + Vector3.UP * 0.3,
			Vector3.UP, _c(look, "debris_color", "#8A5A3A"), 14, 1.0)
	_crush(holder, at + fwd * length * 0.5, fwd, length, width)
	_light(holder, at + fwd * length * 0.5, maxf(width, length * 0.5), look)
	_feel(world, at + fwd * length * 0.5, boss_id, attack, look)


## Choc contre un mur (crash du Bélier, audit P1-18) : éclats de pierre arrachés au mur vers `normal`, poussière qui
## retombe, étincelles de métal. Le son et la secousse partent avec l'impact au sol (`disc`).
static func wall(world: Node, at: Vector3, normal: Vector3, boss_id: String) -> void:
	if not _ok(world):
		return
	var n := Vector3(normal.x, 0.0, normal.z).normalized()
	var look := ShockwaveFx.signature(signature_name(boss_id))
	var holder := _holder(world, ["wall", [at, n, boss_id]])
	var h := float(settings().get("wall_height_m", 2.5))
	for y in [0.6, h * 0.5, h]:
		var p := at + Vector3.UP * float(y)
		FxBursts.emit(world, FxBursts.DEBRIS, p, (n + Vector3.UP * 0.6).normalized(), Color("#6B625A"), 12, 1.1, 1.6)
		FxBursts.emit(world, FxBursts.SMOKE, p, (n * 0.6 + Vector3.DOWN * 0.3).normalized(), _c(look, "dust", "#6E655C", 0.85),
				4, 0.8, 2.2, 1.6)
	FxBursts.emit(world, FxBursts.SPARKS, at + Vector3.UP * h * 0.6, (n + Vector3.UP * 0.3).normalized(),
			_c(look, "ember", "#FF8A2A"), 24, 1.3)
	_light(holder, at + n * 0.5, 4.0, look)


## Rejoue chez l'invité un effet posé par le boss de l'hôte (`fx_event` = [genre, paramètres]).
static func replay(world: Node, kind: String, args: Array) -> void:
	match kind:
		"disc":
			if args.size() == 4:
				disc(world, args[0], float(args[1]), str(args[2]), str(args[3]))
		"sector":
			if args.size() == 7:
				sector(world, args[0], float(args[1]), float(args[2]), float(args[3]), str(args[4]), str(args[5]),
						bool(args[6]))
		"wall":
			if args.size() == 3:
				wall(world, args[0], args[1], str(args[2]))
		"rect":
			if args.size() == 6:
				rect(world, args[0], args[1], float(args[2]), float(args[3]), str(args[4]), str(args[5]))
		"shock":
			# [centre, r0, r1, durée, largeur, hauteur, signature, retard, attaque ressentie, boss]
			if args.size() == 10:
				ShockwaveFx.play(world, args[0], float(args[1]), float(args[2]), float(args[3]), float(args[4]),
						float(args[5]), str(args[6]), float(args[7]))
				if str(args[8]) != "":
					feel(world, args[0], str(args[9]), str(args[8]))


## Son, secousse atténuée et coup de caméra pour l'attaque `boss_id.attack`, au point `at`.
## Joué localement chez chacun (hôte et invités) : la secousse ne dépend que du héros LOCAL.
static func feel(world: Node, at: Vector3, boss_id: String, attack: String) -> void:
	_feel(world, at, boss_id, attack, ShockwaveFx.signature(signature_name(boss_id)))


static func _feel(world: Node, at: Vector3, boss_id: String, attack: String, look: Dictionary) -> void:
	var cfg := attack_cfg(boss_id, attack)
	var sound := str(cfg.get("sound", look.get("sound", "boss_slam")))
	var audio := world.get_node_or_null(^"/root/Audio")
	if audio != null and sound != "":
		audio.call("play", sound, at)
	var fb := world.get_node_or_null(^"/root/Feedback")
	if fb == null or cfg.is_empty():
		return
	var hero: Node3D = fb.call("local_hero")
	if hero == null:
		return
	var d := Vector2(hero.global_position.x - at.x, hero.global_position.z - at.z).length()
	var trauma := felt_trauma(float(cfg.get("trauma", 0.0)), float(cfg.get("radius_m", 30.0)), d,
			float(settings().get("min_share", 0.15)))
	# Plancher, pas somme : trois pilons d'affilée ne saturent plus la secousse (P1-14)
	if hero.has_method("raise_shake"):
		hero.call("raise_shake", trauma)
	elif hero.has_method("add_shake"):
		hero.call("add_shake", trauma)
	var kick := float(cfg.get("kick_m", 0.0)) * clampf(1.0 - d / maxf(float(cfg.get("radius_m", 30.0)), 0.01), 0.0, 1.0)
	if kick > 0.0 and hero.has_method("add_kick_m"):
		hero.call("add_kick_m", kick, hero.global_position - at)


## Marque durable d'un gros impact (audit des ondes 2026-12-13, P2-28) : sol écrasé et noirci au rayon exact de la
## zone, sombre et désaturé (jamais une couleur de danger), bord irrégulier, qui s'efface en `crater.life_s` s. Les plus
## vieilles cèdent la place au-delà de `crater.max`. Présentation seulement : rejouée chez l'invité avec le disque.
static func crater(world: Node, at: Vector3, radius: float) -> Decal:
	var cfg: Dictionary = settings().get("crater", {})
	_craters = _craters.filter(func(d: Variant) -> bool: return is_instance_valid(d))
	while _craters.size() >= maxi(int(cfg.get("max", 6)), 1):
		(_craters.pop_front() as Node).queue_free()
	var d := Decal.new()
	d.name = "BossCrater"
	d.texture_albedo = _crater_texture()
	d.size = Vector3(radius * 2.0, float(cfg.get("depth_m", 0.5)), radius * 2.0)
	d.modulate = Color(str(cfg.get("color", "#2A2622")))
	d.albedo_mix = clampf(float(cfg.get("alpha", 0.75)), 0.0, 1.0)
	world.add_child(d)
	d.global_position = Vector3(at.x, 0.05, at.z)
	d.rotation.y = fposmod(at.x * 1.7 + at.z * 2.3, TAU)   # même rotation chez l'hôte et l'invité
	var life := maxf(float(cfg.get("life_s", 8.0)), 0.5)
	var tw := d.create_tween()
	tw.tween_interval(life * 0.6)
	tw.tween_property(d, "albedo_mix", 0.0, life * 0.4)
	tw.tween_callback(d.queue_free)
	_craters.append(d)
	return d


static var _craters: Array = []
static var _crater_tex: Texture2D = null


## Texture du cratère, calculée une fois : tache sombre au bord déchiqueté et fissures courtes (aucun anneau).
static func _crater_texture() -> Texture2D:
	if _crater_tex != null:
		return _crater_tex
	var n := 128
	var noise := FastNoiseLite.new()
	noise.seed = 7
	noise.frequency = 0.045
	var img := Image.create(n, n, false, Image.FORMAT_RGBA8)
	for y in n:
		for x in n:
			var p := Vector2(x, y) / float(n - 1) * 2.0 - Vector2.ONE
			var nz := noise.get_noise_2d(x, y) * 0.5 + 0.5
			var r := p.length() + (nz - 0.5) * 0.45
			var body := 1.0 - smoothstep(0.55, 0.95, r)
			var grit := 0.65 + 0.35 * (noise.get_noise_2d(x * 4.0, y * 4.0) * 0.5 + 0.5)
			img.set_pixel(x, y, Color(grit, grit, grit, clampf(body * grit, 0.0, 1.0)))
	_crater_tex = ImageTexture.create_from_image(img)
	return _crater_tex


static func _ok(world: Node) -> bool:
	return world != null and world.is_inside_tree()


# Nœud porteur de l'effet : groupe « fx » (jamais répliqué comme décor) et paramètres pour l'invité, posés AVANT
# l'entrée dans l'arbre ; il se libère seul.
static func _holder(world: Node, event: Array) -> Node3D:
	var holder := Node3D.new()
	holder.name = "BossImpact"
	holder.add_to_group(&"fx")
	holder.set_meta(&"fx_event", event)
	world.add_child(holder)
	world.get_tree().create_timer(float(settings().get("holder_life_s", 2.0)), false).timeout.connect(holder.queue_free)
	return holder


# Poussière qui roule sur le bord exact de la zone et éclats de matière (un émetteur en anneau, pas le réservoir commun)
static func _edge_ring(holder: Node3D, at: Vector3, radius: float, look: Dictionary) -> void:
	var dust := ShockwaveFx.make_emitter(FxBursts.SMOKE)
	dust.amount = clampi(roundi(radius * 6.0), 12, 40)
	_ring_shape(dust, radius, Vector2(0.4, 1.3))
	(dust.process_material as ParticleProcessMaterial).color = _c(look, "dust", "#6E655C", 0.8)
	dust.lifetime = 1.1
	holder.add_child(dust)
	dust.global_position = at + Vector3.UP * 0.25
	dust.restart()
	var bits := ShockwaveFx.make_emitter(ShockwaveFx._kind(str(look.get("debris", "debris"))), 1.5)
	bits.amount = clampi(roundi(radius * 7.0), 14, 48)
	_ring_shape(bits, radius * 0.85, Vector2(3.0, 7.0))
	(bits.process_material as ParticleProcessMaterial).color = _c(look, "debris_color", "#5E564F")
	holder.add_child(bits)
	bits.global_position = at + Vector3.UP * 0.2
	bits.restart()


static func _ring_shape(p: GPUParticles3D, radius: float, v: Vector2) -> void:
	p.visibility_aabb = AABB(Vector3(-radius - 3.0, -2.0, -radius - 3.0), Vector3(radius * 2.0 + 6.0, 9.0, radius * 2.0 + 6.0))
	var pm := p.process_material as ParticleProcessMaterial
	pm.emission_shape = ParticleProcessMaterial.EMISSION_SHAPE_RING
	pm.emission_ring_axis = Vector3.UP
	pm.emission_ring_height = 0.05
	pm.emission_ring_radius = radius
	pm.emission_ring_inner_radius = radius * 0.8
	pm.direction = Vector3.UP
	pm.spread = 30.0
	pm.initial_velocity_min = v.x
	pm.initial_velocity_max = v.y
	# La poussière s'étale à peine au-delà du bord (≤ 0,5 m) : vitesse radiale faible, amortie
	if "radial_velocity_min" in pm:
		pm.set("radial_velocity_min", 0.2)
		pm.set("radial_velocity_max", 0.9)


# Lumière réelle brève, portée 1,2 × rayon, teinte de la signature (désaturée)
static func _light(holder: Node3D, at: Vector3, radius: float, look: Dictionary) -> void:
	var lamp := OmniLight3D.new()
	lamp.light_color = _c(look, "light", "#FF8A3D")
	lamp.omni_range = maxf(radius, 0.5) * float(settings().get("light_range_share", 1.2))
	lamp.shadow_enabled = false
	lamp.light_energy = 0.0
	holder.add_child(lamp)
	lamp.global_position = at + Vector3.UP * minf(radius * 0.35, 2.0)
	var e := float(look.get("light_energy", 3.0))
	var tw := lamp.create_tween()
	tw.tween_property(lamp, "light_energy", e, 0.03)
	tw.tween_property(lamp, "light_energy", 0.0, float(settings().get("light_s", 0.25))).set_ease(Tween.EASE_IN)


# Sol écrasé par la Presse : une plaque sombre (non colorée) au rectangle exact, 0,2 s puis effacée
static func _crush(holder: Node3D, mid: Vector3, fwd: Vector3, length: float, width: float) -> void:
	var quad := QuadMesh.new()
	quad.size = Vector2(width, length)
	quad.orientation = PlaneMesh.FACE_Y
	var mat := StandardMaterial3D.new()
	mat.albedo_color = Color(0.0, 0.0, 0.0, 0.55)
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	var mi := MeshInstance3D.new()
	mi.mesh = quad
	mi.material_override = mat
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	holder.add_child(mi)
	mi.global_transform = Transform3D(Basis.looking_at(fwd, Vector3.UP), mid + Vector3.UP * 0.04)
	var tw := mi.create_tween()
	tw.tween_interval(float(settings().get("crush_s", 0.2)))
	tw.tween_property(mat, "albedo_color:a", 0.0, 0.25)


static func _c(look: Dictionary, key: String, fallback: String, alpha := 1.0) -> Color:
	var c := Color(str(look.get(key, fallback)))
	c.a = alpha
	return c
