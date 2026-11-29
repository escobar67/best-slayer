extends RefCounted
## Effets de Demain-9, refaits depuis zéro (2026-11-22, demande de Juan David : « des effets vraiment très différents
## entre chaque personnage ») ; énergie **blanc argenté** (choix de Juan David : ne plus la confondre avec Brèche).
## Langage visuel propre : **le temps**. Images rémanentes d'elle-même (le passé qui rattrape le présent), lignes de
## vitesse fines et nombreuses, éclats de verre de temps qui jaillissent puis restent suspendus avant de se briser,
## aiguilles d'horloge qui tournent sur les cibles marquées. Formes : fines, nettes, multiples (vitesse), à l'opposé
## des masses de Brèche, des flammes de Sévère et des coupes larges du Fantassin.
## Présentation seulement (ADR-0005). Réglages : `assets/data/heroes/demain_9.json` > `vfx`.
## **Attaques AAA (2026-11-25, `vfx > style` = "aaa")** : chaque coup de pied trace une lame de temps EN VOLUME (croissant
## plein, acier bleu nuit → argent → blanc) suivie de ses ÉCHOS (le même coup rejoué 0,07 s après, en arrière et plus
## pâle) ; coup chargé = lance de temps et ses échos ; pas, dash et retour = traîne argentée en tube et lances fines en
## volume ; écho = lame qui balaie, lances en étoile (jamais un cercle), onde de choc. "peint" = 22 nov.
##
## Exemple :
##   DemainFx.kick(get_parent(), joueur, origine, sens, 1.0, false)
##   DemainFx.time_shards(get_parent(), point, 10)

const ImpactSparks := preload("res://src/vfx/impact_sparks.gd")
const HitImpact := preload("res://src/vfx/hit_impact.gd")
const GameData := preload("res://src/core/game_data.gd")
const Fx := preload("res://src/core/fx.gd")
const FxShock := preload("res://src/vfx/aaa/fx_shock.gd")
const FxMeshes := preload("res://src/vfx/aaa/fx_meshes.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const FxTrail := preload("res://src/vfx/aaa/fx_trail.gd")
const VOLUME_SHADER := preload("res://assets/shaders/fx_energy_volume.gdshader")
const TRAIL_SHADER := preload("res://assets/shaders/fx_energy_trail.gdshader")
const TUBE_SHADER := preload("res://assets/shaders/fx_fire_volume.gdshader")
const NOISE_TEX := preload("res://assets/vfx/textures/fx_noise.png")

const SILVER := Color(0.86, 0.9, 0.97)
const GLINT := Color(1.0, 1.0, 1.0)
const COOL := Color(0.62, 0.72, 0.95)
## Rampe AAA (2026-11-25) : fond acier bleu nuit → argent (SILVER) → blanc sur le fil (GLINT)
const STEEL := Color(0.16, 0.22, 0.38)

static var _count := 0
static var _shard_mesh: PrismMesh
static var _shard_mat: StandardMaterial3D
static var _hand_mesh: BoxMesh
static var _trail_mat: ShaderMaterial


## Rendu « peint » actif (options vidéo) : sinon le jeu garde les anciens effets, pour comparer.
static func enabled(tree_node: Node) -> bool:
	if tree_node == null or not tree_node.is_inside_tree():
		return true
	var settings := tree_node.get_node_or_null("/root/Settings")
	var v: Variant = settings.get("video") if settings != null else null
	return not (v is Dictionary and int((v as Dictionary).get("render_look", 1)) == 0)


static func cfg() -> Dictionary:
	return GameData.get_domain("hero_demain_9").get("vfx", {})


# --- Briques -------------------------------------------------------------------------------------------------------

## Image rémanente : copie figée de Demain-9 dans sa pose actuelle, qui s'efface (pool de la traînée de dash).
static func afterimage(player: Node) -> void:
	if player == null or not is_instance_valid(player):
		return
	var trail := player.get_node_or_null("DashTrail")
	if trail != null and trail.has_method("_spawn_ghost"):
		trail.call("_spawn_ghost")


## Lignes de vitesse : `count` filets fins le long d'un arc (rayon `radius`, ouverture `half_deg`, sens `side`).
static func speed_arc(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_deg: float, side: float,
		tilt_deg: float, count := 4, life := 0.16) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	var axis := flat
	var segs := 7
	for k in count:
		var r := radius * lerpf(0.75, 1.05, float(k) / maxf(float(count - 1), 1.0))
		var y_off := (float(k) - float(count - 1) * 0.5) * 0.07
		var prev := Vector3.ZERO
		for i in segs + 1:
			var t := float(i) / float(segs)
			var a := deg_to_rad(lerpf(half_deg, -half_deg, t)) * side
			var d := flat.rotated(Vector3.UP, a)
			var p := (d * r).rotated(axis, deg_to_rad(tilt_deg)) + Vector3.UP * y_off
			if i > 0:
				var alpha := 0.35 + 0.65 * t
				Fx.streak(parent, origin + prev, origin + p, Color(SILVER if k % 2 == 0 else GLINT, alpha),
					0.018 + 0.012 * t, life * lerpf(0.6, 1.0, t))
			prev = p


## Éclats de verre de temps : jaillissent, s'arrêtent net (suspendus), puis se brisent. Vrais petits prismes éclairés.
static func time_shards(parent: Node, center: Vector3, count: int, speed := 4.0, hang := 0.25) -> void:
	if parent == null or not parent.is_inside_tree() or count <= 0:
		return
	_prepare()
	for i in count:
		_count += 1
		var dir := Vector3(_h(_count, 0) * 2.0 - 1.0, lerpf(0.1, 1.0, _h(_count, 1)), _h(_count, 2) * 2.0 - 1.0).normalized()
		var mi := MeshInstance3D.new()
		mi.mesh = _shard_mesh
		mi.material_override = _shard_mat
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		parent.add_child(mi)
		mi.global_position = center
		var sz := lerpf(0.07, 0.16, _h(_count, 3))
		mi.scale = Vector3(sz, sz * 1.8, sz * 0.25)
		mi.rotation = Vector3(_h(_count, 4), _h(_count, 5), _h(_count, 6)) * TAU
		var to := center + dir * speed * lerpf(0.12, 0.22, _h(_count, 7))
		var tw := mi.create_tween()
		# Jaillissement très bref, arrêt net : le temps se fige
		tw.tween_property(mi, "global_position", to, 0.07).set_trans(Tween.TRANS_EXPO).set_ease(Tween.EASE_OUT)
		tw.tween_interval(hang * lerpf(0.7, 1.3, _h(_count, 8)))
		tw.tween_property(mi, "scale", Vector3.ZERO, 0.12).set_ease(Tween.EASE_IN)
		tw.tween_callback(mi.queue_free)


## Aiguilles d'horloge au-dessus d'une cible marquée : deux aiguilles fines qui tournent, puis disparaissent.
static func clock_mark(parent: Node, pos: Vector3, life := 0.7) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_prepare()
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = pos + Vector3.UP * 2.1
	for k in 2:
		var holder := Node3D.new()
		pivot.add_child(holder)
		holder.rotation.z = float(k) * 1.9
		var hand := MeshInstance3D.new()
		hand.mesh = _hand_mesh
		hand.material_override = _shard_mat
		hand.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		holder.add_child(hand)
		var length := 0.42 if k == 0 else 0.28
		hand.scale = Vector3(0.035, length, 0.02)
		hand.position = Vector3(0.0, length * 0.5, 0.0)
		var spin := holder.create_tween()
		spin.tween_property(holder, "rotation:z", holder.rotation.z - TAU * (1.0 if k == 0 else 0.25), life)
	# Le cadran fait face à la caméra au moment où il apparaît
	var cam := parent.get_viewport().get_camera_3d() if parent.get_viewport() != null else null
	if cam != null:
		pivot.global_rotation.y = cam.global_rotation.y
	pivot.scale = Vector3.ZERO
	var tw := pivot.create_tween()
	tw.tween_property(pivot, "scale", Vector3.ONE, 0.08).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	tw.tween_interval(life - 0.2)
	tw.tween_property(pivot, "scale", Vector3.ZERO, 0.12)
	tw.tween_callback(pivot.queue_free)


# --- Pièces du kit -------------------------------------------------------------------------------------------------

static func ultimate_windup(player: Node3D, duration: float) -> void:
	afterimage(player)
	time_shards(player.get_parent(), player.global_position + Vector3.UP, 12, 4.0, duration)


static func ultimate_release(player: Node3D) -> void:
	time_shards(player.get_parent(), player.global_position + Vector3.UP, 10 if aaa() else 16, 5.0, 0.4)


## Coup de pied du combo : image rémanente, lignes de vitesse dans le sens du coup, éclats de temps au bout.
static func kick(parent: Node, player: Node, origin: Vector3, dir: Vector3, side: float, step: int, finisher: bool,
		special := "") -> void:
	if aaa():
		kick_aaa(parent, player, origin, dir, side, step, finisher, special)
		return
	var k: Dictionary = cfg().get("kick", {})
	afterimage(player)
	var reach := float(k.get("reach", 1.9))
	var halves: Array = k.get("half_deg", [40.0, 55.0, 70.0])
	var tilts: Array = k.get("tilt_deg", [-14.0, 18.0, 60.0])
	var idx := clampi(step, 0, 2)
	var half := float(halves[idx]) if step >= 0 else 45.0
	var tilt := float(tilts[idx]) if step >= 0 else 0.0
	speed_arc(parent, origin - Vector3.UP * 0.3, dir, reach, half, side, tilt, int(k.get("lines", 4)) + (2 if finisher else 0))
	time_shards(parent, origin + dir * reach * 0.8, int(k.get("shards", 4)) + (6 if finisher else 0), 4.0, 0.2)
	if finisher:
		HitImpact.flash_light(parent, origin + dir * reach, SILVER, 2.2, 4.0, 0.15)


## Écho (talon à retardement, échos de l'ultime) : le passé rejoue le coup — éclair blanc bref, éclats figés, lumière.
static func echo(parent: Node, at: Vector3, radius: float) -> void:
	if aaa():
		echo_aaa(parent, at, radius)
		return
	time_shards(parent, at + Vector3.UP * 0.8, int(cfg().get("echo_shards", 12)), 5.0, 0.35)
	# Lignes de vitesse en étoile qui partent du point d'écho (jamais un cercle fermé)
	for k in 8:
		var d := Vector3.FORWARD.rotated(Vector3.UP, TAU * (float(k) + 0.25) / 8.0)
		var h := Vector3.UP * lerpf(0.4, 1.3, float(k % 3) / 2.0)
		Fx.streak(parent, at + h + d * radius * 0.2, at + h + d * radius * 0.95, Color(GLINT if k % 2 == 0 else SILVER, 0.85),
			0.022, 0.2)
	HitImpact.flash_light(parent, at + Vector3.UP * 1.0, SILVER, 2.6, radius * 2.5, 0.2)


## Pas de l'Aller-retour ou de l'ultime : lignes de vitesse sur la trajectoire, rémanences au départ et à l'arrivée.
static func step(parent: Node, player: Node, start: Vector3, finish: Vector3) -> void:
	afterimage(player)
	if aaa():
		step_aaa(parent, player as Node3D, start, finish)
		time_shards(parent, finish + Vector3.UP * 0.9, 5, 3.0, 0.2)
		return
	var d := finish - start
	d.y = 0.0
	if d.length() < 0.05:
		return
	var side := d.normalized().cross(Vector3.UP)
	for k in 5:
		var off := side * (float(k) - 2.0) * 0.14 + Vector3.UP * lerpf(0.3, 1.5, float(k) / 4.0)
		Fx.streak(parent, start + off, finish + off, Color(SILVER if k % 2 == 0 else GLINT, 0.8), 0.02, 0.22)
	time_shards(parent, finish + Vector3.UP * 0.9, 5, 3.0, 0.2)


## Appui posé (Aller-retour) : éclats de temps suspendus en lente orbite autour du point d'ancrage. Renvoie le nœud.
static func anchor(parent: Node, pos: Vector3) -> Node3D:
	if parent == null or not parent.is_inside_tree():
		return null
	_prepare()
	var root := Node3D.new()
	root.name = "AncrageTemps"
	parent.add_child(root)
	root.global_position = pos + Vector3.UP * 0.9
	for i in 7:
		var a := TAU * float(i) / 7.0
		var mi := MeshInstance3D.new()
		mi.mesh = _shard_mesh
		mi.material_override = _shard_mat
		mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		root.add_child(mi)
		mi.position = Vector3(cos(a) * 0.55, (float(i % 3) - 1.0) * 0.35, sin(a) * 0.55)
		mi.scale = Vector3(0.1, 0.2, 0.03)
		mi.rotation = Vector3(0.3 * float(i), a, 0.2)
	var tw := root.create_tween().set_loops()
	tw.tween_property(root, "rotation:y", TAU, 2.4).from(0.0)
	HitImpact.flash_light(parent, pos + Vector3.UP, SILVER, 1.4, 3.0, 0.2)
	return root


static func clear_anchor(root: Node3D) -> void:
	if root == null or not is_instance_valid(root):
		return
	time_shards(root.get_parent(), root.global_position, 6, 3.0, 0.1)
	root.queue_free()


## Dash : rémanences (la traînée de dash s'en charge) et lignes de vitesse au départ.
static func dash(parent: Node, player: Node, feet: Vector3, dir: Vector3) -> void:
	if aaa():
		afterimage(player)
		var flat := Vector3(dir.x, 0.0, dir.z).normalized()
		step_aaa(parent, player as Node3D, feet - flat * 2.0, feet)
		return
	var side := Vector3(dir.x, 0.0, dir.z).normalized().cross(Vector3.UP)
	for k in 4:
		var off := side * (float(k) - 1.5) * 0.2 + Vector3.UP * lerpf(0.4, 1.4, float(k) / 3.0)
		Fx.streak(parent, feet + off, feet + off - dir * 1.6, Color(SILVER, 0.7), 0.02, 0.2)
	afterimage(player)


## Talon plongeant : l'impact soulève les éclats de temps, qui se figent avant de se rétracter.
static func dive_impact(parent: Node, center: Vector3, radius: float, on_ground := true) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_prepare()
	var shard_count := 6 if FxShock.quality(parent) > 0 else 3
	for k in shard_count:
		var angle := TAU * float(k) / float(shard_count)
		var outward := Vector3(sin(angle), 0.0, cos(angle))
		var foot := center + outward * radius * (0.22 + 0.08 * float(k % 2))
		var height := radius * (0.55 + 0.22 * float(k % 3))
		var shard := MeshInstance3D.new()
		shard.name = "TalonEclat"
		shard.mesh = _shard_mesh
		shard.material_override = _shard_mat
		shard.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		parent.add_child(shard)
		shard.rotation = Vector3(0.3, angle, 0.0)
		shard.global_position = foot
		shard.scale = Vector3(0.22, 0.01, 0.13)
		var tween := shard.create_tween().set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
		tween.tween_property(shard, "scale:y", height, 0.08)
		tween.parallel().tween_property(shard, "global_position", foot + Vector3.UP * height * 0.52, 0.08)
		tween.tween_interval(0.13 + 0.03 * float(k % 3))
		tween.tween_property(shard, "scale", Vector3.ZERO, 0.13).set_ease(Tween.EASE_IN)
		tween.tween_callback(shard.queue_free)
	if on_ground:
		FxShock.spawn(parent, center, radius, 0.32, 0.65, SILVER)
	time_shards(parent, center + Vector3.UP * 0.5, 14, 6.0, 0.3)
	HitImpact.flash_light(parent, center + Vector3.UP * 0.8, SILVER, 2.8, radius * 2.0, 0.2)


# --- Attaques AAA (2026-11-25, revue des 4 héros) ------------------------------------------------------------------

## Rendu AAA (`vfx > style` = "aaa", valeur par défaut) ; "peint" rend les effets du 2026-11-22 pour comparer.
static func aaa() -> bool:
	return str(cfg().get("style", "aaa")) == "aaa"


static func _a() -> Dictionary:
	return cfg().get("aaa", {})


## Lame de temps EN VOLUME (croissant plein, rampe acier bleu nuit → argent → blanc sur le fil), avec traîne et
## distorsion de l'air ; puis `echoes` ÉCHOS : le même coup rejoué `echo_gap` s après, un peu en arrière et plus pâle
## (le passé qui rattrape le présent — la signature de Demain-9). `tilt_deg` : bascule autour de l'axe du coup.
static func time_blade(parent: Node, origin: Vector3, dir: Vector3, radius: float, half_deg: float, width: float,
		thickness: float, side: float, tilt_deg: float, life: float, echoes := 2, echo_gap := 0.07) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	_blade(parent, origin, flat, radius, half_deg, width, thickness, side, tilt_deg, life, 1.0, true)
	for i in echoes:
		var k := float(i + 1)
		var fade := pow(float(_a().get("echo_fade", 0.55)), k)
		var at := origin - flat * float(_a().get("echo_step", 0.18)) * k
		var tw := parent.create_tween()
		tw.tween_interval(echo_gap * k)
		tw.tween_callback(func() -> void:
			_blade(parent, at, flat.rotated(Vector3.UP, 0.06 * k * side), radius * (1.0 - 0.06 * k), half_deg, width,
				thickness, side, tilt_deg, life, fade, false))


## Coup du combo AAA : lame de temps à hauteur de hanche (coup de pied), échos, éclats de temps au bout, étincelles
## d'argent, lumière brève ; le finisher a une lame plus large, trois échos et une petite onde de choc.
static func kick_aaa(parent: Node, player: Node, origin: Vector3, dir: Vector3, side: float, step: int,
		finisher: bool, special := "") -> void:
	var k: Dictionary = _a().get("kick", {})
	afterimage(player)
	var flat := Vector3(dir.x, 0.0, dir.z)
	flat = flat.normalized() if flat.length() > 0.01 else Vector3.FORWARD
	var idx := clampi(step, 0, 2)
	var tilts: Array = k.get("tilt_deg", [-16.0, 20.0, 55.0])
	var heights: Array = k.get("height", [0.85, 1.05, 0.95])
	var scale := float(k.get("finisher_scale", 1.3)) if finisher else 1.0
	var at := origin + Vector3.UP * (float(heights[idx]) - 1.0) - flat * 0.25
	if special == "charge":
		thrust_aaa(parent, origin, flat)
		return
	time_blade(parent, at, flat, float(k.get("radius", 1.55)) * scale, float(k.get("half_deg", 52.0)) * scale,
		float(k.get("width", 0.26)) * scale, float(k.get("thickness", 0.12)) * scale, side, float(tilts[idx]),
		float(k.get("life_s", 0.2)), int(k.get("echoes", 2)) + (1 if finisher else 0), float(k.get("echo_gap_s", 0.07)))
	var tip := at + flat * float(k.get("radius", 1.55)) * scale
	time_shards(parent, tip, int(k.get("shards", 4)) + (5 if finisher else 0), 4.0, 0.2)
	FxBursts.emit(parent, FxBursts.SPARKS, tip, flat + Vector3.UP * 0.2, SILVER, 6 if finisher else 4, 0.9)
	HitImpact.flash_light(parent, tip, SILVER, float(k.get("light_energy", 1.3)) * scale, 3.5, 0.12)
	if finisher:
		FxShock.spawn(parent, tip - Vector3.UP * 0.9, 1.8, 0.3, 0.7, SILVER)


## Coup chargé (Élan) relâché : lance de temps EN VOLUME dans l'axe (coup de pied tendu), deux échos, éclats.
static func thrust_aaa(parent: Node, origin: Vector3, dir: Vector3) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("thrust", {})
	for i in int(k.get("echoes", 2)) + 1:
		var fade := pow(float(_a().get("echo_fade", 0.55)), float(i))
		var tw := parent.create_tween()
		tw.tween_interval(float(k.get("echo_gap_s", 0.06)) * float(i))
		tw.tween_callback(func() -> void:
			_lance(parent, origin + Vector3.UP * float(k.get("height", 0.0)) - dir * 0.3 * float(i), dir,
				float(k.get("length", 3.2)), float(k.get("width", 0.3)), float(k.get("life_s", 0.24)), fade))
	time_shards(parent, origin + dir * float(k.get("length", 3.2)), 6, 4.5, 0.2)
	HitImpact.flash_light(parent, origin + dir * 1.5, SILVER, 1.6, 4.0, 0.14)


## Pas de temps (dash, Aller-retour, pas de l'ultime) : traîne argentée en tube sur elle (si `body`) et fines lances
## de vitesse EN VOLUME sur la trajectoire (au lieu de traits plats).
static func step_aaa(parent: Node, body: Node3D, start: Vector3, finish: Vector3) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("step", {})
	var d := finish - start
	d.y = 0.0
	if body != null and body.is_inside_tree():
		var t: MeshInstance3D = FxTrail.make(_trail_material(), float(k.get("trail_radius", 0.2)),
			int(k.get("trail_points", 10)), float(k.get("trail_full_speed", 9.0)))
		t.set("offset", Vector3.UP * float(k.get("trail_height", 1.0)))
		body.add_child(t)
		t.create_tween().tween_callback(func() -> void: t.call("expire", 0.16)).set_delay(float(k.get("trail_s", 0.28)))
	if d.length() < 0.3:
		return
	var flat := d.normalized()
	var side := flat.cross(Vector3.UP)
	for i in int(k.get("lances", 3)):
		var off := side * (float(i) - 1.0) * 0.28 + Vector3.UP * lerpf(0.5, 1.4, float(i) / 2.0)
		_lance(parent, finish + off, -flat, minf(d.length(), float(k.get("lance_max", 3.0))), 0.07,
			float(k.get("lance_life_s", 0.2)), 0.7)


## Écho (talon à retardement, échos de l'ultime) AAA : le passé rejoue le coup — lame de temps en volume qui balaie,
## lances fines en étoile (jamais un cercle), éclats figés, onde de choc, lumière.
static func echo_aaa(parent: Node, at: Vector3, radius: float) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	var k: Dictionary = _a().get("echo", {})
	_count += 1
	var dir := Vector3.FORWARD.rotated(Vector3.UP, _h(_count, 0) * TAU)
	time_blade(parent, at + Vector3.UP * 0.9 - dir * radius * 0.4, dir, radius * 0.9, 70.0, 0.3, 0.14,
		1.0 if _count % 2 == 0 else -1.0, 20.0, 0.24, 1, 0.08)
	for i in int(k.get("lances", 6)):
		var d := Vector3.FORWARD.rotated(Vector3.UP, TAU * (float(i) + _h(_count, 1)) / float(k.get("lances", 6)))
		_lance(parent, at + Vector3.UP * lerpf(0.4, 1.3, _h(_count + i, 2)) + d * radius * 0.15, d,
			radius * lerpf(0.5, 0.85, _h(_count + i, 3)), 0.08, 0.2, 0.8)
	time_shards(parent, at + Vector3.UP * 0.8, int(cfg().get("echo_shards", 12)), 5.0, 0.35)
	FxShock.spawn(parent, at, radius, 0.32, 0.7, SILVER)
	HitImpact.flash_light(parent, at + Vector3.UP * 1.0, SILVER, 2.4, radius * 2.5, 0.2)


## Une lame de temps (sans écho). `fade` 0..1 : intensité (échos plus pâles) ; `haze` : distorsion de l'air.
static func _blade(parent: Node, origin: Vector3, flat: Vector3, radius: float, half_deg: float, width: float,
		thickness: float, side: float, tilt_deg: float, life: float, fade: float, haze: bool) -> void:
	if parent == null or not parent.is_inside_tree():
		return
	_count += 1
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = origin
	pivot.global_rotation = Vector3(0.0, atan2(-flat.x, -flat.z), 0.0)
	pivot.rotate_object_local(Vector3.FORWARD, deg_to_rad(tilt_deg))
	var vol := MeshInstance3D.new()
	vol.mesh = FxMeshes.crescent_volume(radius, half_deg, width, thickness, side)
	vol.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := _volume_material(fade)
	vol.material_override = vm
	pivot.add_child(vol)
	var mats: Array[ShaderMaterial] = [vm]
	var trail := MeshInstance3D.new()
	trail.mesh = FxMeshes.ribbon(radius * 0.98, half_deg, width * 2.4, side)
	trail.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var tm := ShaderMaterial.new()
	tm.shader = TRAIL_SHADER
	tm.set_shader_parameter("noise_tex", NOISE_TEX)
	tm.set_shader_parameter("color", COOL)
	tm.set_shader_parameter("energy", 1.2 * fade)
	tm.set_shader_parameter("opacity", 0.45 * fade)
	tm.set_shader_parameter("sweep_part", 0.3)
	trail.material_override = tm
	pivot.add_child(trail)
	mats.append(tm)
	if haze and FxShock.quality(parent) >= 1:
		var hz := MeshInstance3D.new()
		hz.mesh = trail.mesh
		hz.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		var hm := ShaderMaterial.new()
		hm.shader = TRAIL_SHADER
		hm.render_priority = -1
		hm.set_shader_parameter("noise_tex", NOISE_TEX)
		hm.set_shader_parameter("mode", 1)
		hm.set_shader_parameter("sweep_part", 0.3)
		hm.set_shader_parameter("distortion", float(_a().get("distortion", 0.014)))
		hz.material_override = hm
		pivot.add_child(hz)
		mats.append(hm)
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void:
		for m in mats:
			m.set_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.06))
	tw.tween_callback(pivot.queue_free)


## Lance fine EN VOLUME (`fx_meshes.spear`) partant de `from` dans `dir`, longue de `length`.
static func _lance(parent: Node, from: Vector3, dir: Vector3, length: float, width: float, life: float, fade: float) -> void:
	if parent == null or not parent.is_inside_tree() or length <= 0.1:
		return
	var d := dir.normalized() if dir.length() > 0.01 else Vector3.FORWARD
	var pivot := Node3D.new()
	parent.add_child(pivot)
	pivot.global_position = from
	pivot.look_at(from + d, Vector3.UP if absf(d.y) < 0.95 else Vector3.RIGHT)
	var mi := MeshInstance3D.new()
	mi.mesh = FxMeshes.spear(length, width, width * 0.7)
	mi.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	var vm := _volume_material(fade)
	vm.set_shader_parameter("sweep_part", 0.35)
	mi.material_override = vm
	pivot.add_child(mi)
	var tw := pivot.create_tween()
	tw.tween_method(func(v: float) -> void: vm.set_shader_parameter("life", v), 0.0, 1.0, maxf(life, 0.06))
	tw.tween_callback(pivot.queue_free)


static func _volume_material(fade: float) -> ShaderMaterial:
	var vm := ShaderMaterial.new()
	vm.shader = VOLUME_SHADER
	vm.set_shader_parameter("noise_tex", NOISE_TEX)
	vm.set_shader_parameter("deep_color", STEEL)
	vm.set_shader_parameter("body_color", SILVER)
	vm.set_shader_parameter("core_color", GLINT)
	vm.set_shader_parameter("energy", float(_a().get("volume_energy", 1.4)) * fade)
	vm.set_shader_parameter("core_energy", float(_a().get("volume_core_energy", 2.2)) * fade)
	vm.set_shader_parameter("sweep_part", 0.3)
	vm.set_shader_parameter("seed", float(_count % 17) * 2.9)
	return vm


## Traîne argentée partagée (tube de `fx_trail.gd`) : matière de volume qui coule, entretenue (vie ignorée).
static func _trail_material() -> ShaderMaterial:
	if _trail_mat == null:
		_trail_mat = ShaderMaterial.new()
		_trail_mat.shader = TUBE_SHADER
		_trail_mat.set_shader_parameter("noise_tex", NOISE_TEX)
		_trail_mat.set_shader_parameter("deep_color", STEEL)
		_trail_mat.set_shader_parameter("body_color", SILVER)
		_trail_mat.set_shader_parameter("core_color", GLINT)
		_trail_mat.set_shader_parameter("energy", float(_a().get("trail_energy", 1.3)))
		_trail_mat.set_shader_parameter("core_energy", float(_a().get("trail_energy", 1.3)) * 1.4)
		_trail_mat.set_shader_parameter("persistent", 1.0)
		_trail_mat.set_shader_parameter("base_fade", 0.0)
		_trail_mat.set_shader_parameter("scroll", 3.0)
	return _trail_mat



static func _prepare() -> void:
	if _shard_mesh != null:
		return
	_shard_mesh = PrismMesh.new()
	_shard_mesh.size = Vector3(1.0, 1.0, 1.0)
	_shard_mat = StandardMaterial3D.new()
	_shard_mat.albedo_color = Color(SILVER, 0.75)
	_shard_mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	_shard_mat.metallic = 0.9
	_shard_mat.roughness = 0.08
	_shard_mat.emission_enabled = true
	_shard_mat.emission = COOL
	# Revue AAA (2026-11-25) : éclats moins blancs (ils couvraient les ennemis à l'ultime)
	_shard_mat.emission_energy_multiplier = 1.4 if not aaa() else 0.9
	_shard_mat.rim_enabled = true
	_shard_mat.rim = 1.0
	_shard_mat.rim_tint = 0.0
	_shard_mat.cull_mode = BaseMaterial3D.CULL_DISABLED
	_hand_mesh = BoxMesh.new()
	_hand_mesh.size = Vector3.ONE


static func _h(n: int, k: int) -> float:
	return fposmod(sin(float(n * 131 + k * 17)) * 43758.5453, 1.0)
