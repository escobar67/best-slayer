extends RefCounted
## Matière des télégraphes au sol (audit visuel du 2026-12-03, axe 2) : voile translucide, bord lumineux et jauge de
## timing (`assets/shaders/fx_telegraph_decal.gdshader`). Visuel local (ADR-0005) : elle ne décide d'aucun coup, la
## géométrie touchée reste celle de `BossZones.in_*` et de `HitQuery`.
## Utilisée par les marques des boss (`BossZones.mark_sector`, `mark_corridor`), les flaques annoncées des ennemis
## (`hazard.gd`) et la zone d'entraînement du tutoriel. Chez l'invité, `WorldProps` reconstruit la même matière et
## transmet la progression dans l'octet d'opacité.
## Réglages : `feedback.json > telegraph > decal`.
##
## Exemple :
##   var mat := TelegraphDecal.sector(Color(1, 0.15, 0.1, 0.3), 0.0, 3.5)
##   TelegraphDecal.set_progress(mat, 0.6)   # 60 % de la préparation

const SHADER := preload("res://assets/shaders/fx_telegraph_decal.gdshader")
const GameData := preload("res://src/core/game_data.gd")
const DangerPalette := preload("res://src/core/danger_palette.gd")

const SHAPE_SECTOR := 0
const SHAPE_CORRIDOR := 1
## Réglages d'apparence passés tels quels au shader (clé du JSON = nom de l'uniforme)
const LOOK_KEYS := ["veil_alpha", "rim_veil_alpha", "filled_alpha", "fill_tail", "live_alpha", "edge_m", "glow_m", "edge_alpha",
		"glow_alpha", "front_m", "front_alpha", "hdr_boost", "whiten", "body_shade", "hatch_m", "hatch_alpha", "hatch_speed",
		"pulse_from", "pulse_hz", "pulse_alpha", "max_alpha", "pattern_m", "pattern_alpha", "pattern_hot", "flow_m",
		"flow_speed", "flow_alpha", "front_jitter_m", "ghost_m", "ghost_alpha", "edge_flicker", "curtain_h", "curtain_min",
		"curtain_alpha", "release_flash", "edge_wobble_m", "edge_breakup"]
## Motifs d'énergie du shader (refonte AAA du 2026-12-08), choisis d'après la teinte de l'attaque (`pattern_for`)
const PATTERN_CRACKS := 0
const PATTERN_ACID := 1
const PATTERN_RIFT := 2
## Marque posée sur un nœud de télégraphe qui ne doit pas être répliqué chez l'invité (rideau, zone qui se consume)
const LOCAL_META := &"fx_local"

static var _seed := 0


## Profil de lumière de l'arène en cours ("day", "night" ou "" = réglages de base). Posé par `ArenaGrade.apply`
## (audit du 2026-12-04, point 26 : de jour, sur un sol clair, le télégraphe virait au rose saumon).
static var light_profile := ""


## Réglages `feedback.json > telegraph > decal` ({} si absents : valeurs par défaut du shader), complétés par ceux du
## profil de lumière en cours (`decal > profiles > <profil>`, clés remplacées une à une).
static func config() -> Dictionary:
	var base := base_config()
	var out := base.duplicate()
	out.erase("profiles")
	var profiles := base.get("profiles", {}) as Dictionary
	if light_profile != "" and profiles.has(light_profile):
		out.merge(profiles[light_profile] as Dictionary, true)
	return out


## Réglages bruts `feedback.json > telegraph > decal`, profils compris.
static func base_config() -> Dictionary:
	return (GameData.get_domain("feedback").get("telegraph", {}) as Dictionary).get("decal", {})


## Choisit le profil de lumière des télégraphes créés ensuite ("day" / "night" ; inconnu ou "" = base).
static func set_light_profile(id: String) -> void:
	light_profile = id


## Couleur du cœur du bord lumineux au maximum de la préparation, bornée à 1 comme à l'écran (même calcul que le
## shader : teinte mêlée de blanc par `whiten`, puis poussée par `hdr_boost`). Pure ; sert aux tests de lisibilité.
static func edge_color(color: Color, cfg: Dictionary) -> Color:
	var c := Color(color.r, color.g, color.b).lerp(Color.WHITE, float(cfg.get("whiten", 0.5)))
	var boost := float(cfg.get("hdr_boost", 1.8))
	return Color(minf(c.r * boost, 1.0), minf(c.g * boost, 1.0), minf(c.b * boost, 1.0))


## Couleur approchée de la bande remplie près du bord (voile + voile de bord + remplissage, teinte assombrie par
## `body_shade`) posée sur un sol `ground` : mélange alpha du shader, opacité bornée par `max_alpha`. Pure.
static func band_over(color: Color, ground: Color, cfg: Dictionary) -> Color:
	var a := (float(cfg.get("veil_alpha", 0.12)) + float(cfg.get("rim_veil_alpha", 0.16)) + float(cfg.get("filled_alpha", 0.2))) \
			* strength_of(color.a, cfg)
	a = clampf(a, 0.0, float(cfg.get("max_alpha", 0.92)))
	var body := Color(color.r, color.g, color.b) * float(cfg.get("body_shade", 0.7))
	return Color(ground.r, ground.g, ground.b).lerp(Color(body.r, body.g, body.b), a)


## Force d'ensemble d'une couleur d'appel : son opacité rapportée à l'opacité de référence des marques (0,3), bornée.
## Les marques plus appuyées (faisceau de l'Astrarique 0,85) ressortent plus, une flaque superposée moins. Pure.
static func strength_of(alpha: float, cfg: Dictionary = {}) -> float:
	var ref := maxf(float(cfg.get("reference_alpha", 0.3)), 0.01)
	return clampf(alpha / ref, 0.0, float(cfg.get("max_strength", 2.2)))


## Matière d'un secteur de couronne (disque : r_in = 0 et arc = TAU), centre local en 0.
static func sector(color: Color, r_in: float, r_out: float, a0 := 0.0, arc := TAU) -> ShaderMaterial:
	var mat := _base(color, SHAPE_SECTOR)
	mat.set_shader_parameter("r_in", r_in)
	mat.set_shader_parameter("r_out", r_out)
	mat.set_shader_parameter("a0", a0)
	mat.set_shader_parameter("arc", arc)
	return mat


## Matière d'un couloir (boîte plate de `width` × `length`, départ en z = +length/2, direction −z).
static func corridor(color: Color, length: float, width: float) -> ShaderMaterial:
	var mat := _base(color, SHAPE_CORRIDOR)
	mat.set_shader_parameter("length_m", length)
	mat.set_shader_parameter("half_w", width * 0.5)
	return mat


## Vrai si `mat` est une matière de télégraphe.
static func is_decal(mat: Material) -> bool:
	return mat is ShaderMaterial and (mat as ShaderMaterial).shader == SHADER


## Avance de la jauge (0 = début de la préparation, 1 = le coup tombe / zone active).
static func set_progress(mat: Material, t: float) -> void:
	if is_decal(mat):
		(mat as ShaderMaterial).set_shader_parameter("progress", clampf(t, 0.0, 1.0))


static func progress_of(mat: Material) -> float:
	if not is_decal(mat):
		return -1.0
	return float((mat as ShaderMaterial).get_shader_parameter("progress"))


## Couleur de la marque (alpha = opacité demandée par l'appelant, avant `strength_of`). C'est la couleur demandée,
## avant le mode daltonien (`DangerPalette`) : l'hôte la transmet telle quelle, chaque invité applique sa palette.
static func color_of(mat: Material) -> Color:
	if not is_decal(mat):
		return Color.WHITE
	var c: Color = (mat as ShaderMaterial).get_meta(&"source_color", (mat as ShaderMaterial).get_shader_parameter("tint"))
	return Color(c.r, c.g, c.b, float((mat as ShaderMaterial).get_meta(&"alpha", c.a)))


## Change l'opacité demandée (marque qui s'efface ou s'allume) sans toucher à la jauge.
static func set_opacity(mat: Material, alpha: float) -> void:
	if is_decal(mat):
		(mat as ShaderMaterial).set_meta(&"alpha", alpha)
		(mat as ShaderMaterial).set_shader_parameter("strength", strength_of(alpha, config()))


## Disque d'avertissement autonome qui se remplit en `duration` secondes puis s'efface (entraînements du hub et du
## tutoriel : même langage que les attaques des boss). Visuel local, groupe « fx » (ADR-0005). Renvoie le nœud.
static func spawn_disc(parent: Node, pos: Vector3, radius: float, color: Color, duration: float) -> MeshInstance3D:
	if parent == null or not parent.is_inside_tree():
		return null
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = _disc_vertices(radius)
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var node := MeshInstance3D.new()
	node.mesh = mesh
	var mat := sector(Color(color.r, color.g, color.b, float(config().get("reference_alpha", 0.3))), 0.0, radius)
	node.material_override = mat
	node.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	node.add_to_group(&"fx")
	parent.add_child(node)
	node.global_position = Vector3(pos.x, pos.y + 0.06, pos.z)
	attach_curtain(node)
	var tween := node.create_tween()
	tween.tween_method(func(t: float) -> void: set_progress(mat, t), 0.0, 1.0, maxf(duration, 0.05))
	tween.tween_method(func(a: float) -> void: mat.set_shader_parameter("strength", a),
			strength_of(float(config().get("reference_alpha", 0.3)), config()), 0.0, float(config().get("fade_s", 0.12)))
	tween.tween_callback(node.queue_free)
	return node


## Motif d'énergie d'une couleur d'attaque, d'après sa teinte (code couleur de l'art bible) : vert acide → bulles
## d'acide, violet de la Faille et bleu de la foudre → cercles gradués, sinon (rouge du corps à corps, orange du feu et des
## explosions) → sol qui se fend. Bornes de teinte (0-1) : `decal > pattern_hues`. Pure.
##   pattern_for(Color("#E0331F")) == PATTERN_CRACKS ; pattern_for(Color("#9BFF3C")) == PATTERN_ACID
static func pattern_for(color: Color, cfg: Dictionary = {}) -> int:
	var hues: Dictionary = cfg.get("pattern_hues", {})
	var acid: Array = hues.get("acid", [0.18, 0.45])
	var rift: Array = hues.get("rift", [0.5, 0.92])
	if color.s < 0.2:
		return PATTERN_CRACKS
	if color.h >= float(acid[0]) and color.h <= float(acid[1]):
		return PATTERN_ACID
	if color.h >= float(rift[0]) and color.h <= float(rift[1]):
		return PATTERN_RIFT
	return PATTERN_CRACKS


## Ajoute à une marque au sol son rideau de lumière vertical (enfant qui partage sa matière : même jauge, même couleur,
## même opacité). La forme vient des paramètres de la matière. Visuel local, jamais répliqué (l'invité ajoute le sien
## en reconstruisant la marque). Sans effet si `decal > curtain_h` vaut 0 ou si la marque en a déjà un. Renvoie le rideau.
static func attach_curtain(node: MeshInstance3D) -> MeshInstance3D:
	if node == null or not is_decal(node.material_override) or float(config().get("curtain_h", 0.9)) <= 0.0:
		return null
	if node.has_node(^"Curtain"):
		return node.get_node(^"Curtain") as MeshInstance3D
	var mat := node.material_override as ShaderMaterial
	var verts: PackedVector3Array
	if int(mat.get_shader_parameter("shape")) == SHAPE_CORRIDOR:
		verts = corridor_outline(float(mat.get_shader_parameter("half_w")), float(mat.get_shader_parameter("length_m")))
	else:
		verts = sector_outline(float(mat.get_shader_parameter("r_in")), float(mat.get_shader_parameter("r_out")),
				float(mat.get_shader_parameter("a0")), float(mat.get_shader_parameter("arc")))
	if verts.is_empty():
		return null
	var mesh := ArrayMesh.new()
	var arrays := []
	arrays.resize(Mesh.ARRAY_MAX)
	arrays[Mesh.ARRAY_VERTEX] = curtain_vertices(verts)
	arrays[Mesh.ARRAY_TEX_UV2] = curtain_uv2(verts.size())
	mesh.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, arrays)
	var curtain := MeshInstance3D.new()
	curtain.name = "Curtain"
	curtain.mesh = mesh
	curtain.material_override = mat
	curtain.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	curtain.set_meta(LOCAL_META, true)
	# Le rideau monte au-dessus de la boîte plate : sa boîte englobante doit le contenir (sinon il disparaît au bord)
	curtain.extra_cull_margin = float(config().get("curtain_h", 0.9)) + 0.2
	node.add_child(curtain)
	return curtain


## Pourtour d'un secteur de couronne, en segments [a, b, a, b…] à plat (y = 0) : arc extérieur, arc intérieur s'il y a
## un trou, côtés s'il n'est pas complet. Pure.
static func sector_outline(r_in: float, r_out: float, a0: float, arc: float) -> PackedVector3Array:
	var out := PackedVector3Array()
	var full := arc >= TAU - 0.001
	var steps := maxi(8, int(48.0 * arc / TAU))
	for radius: float in ([r_out, r_in] if r_in > 0.01 else [r_out]):
		for i in steps:
			var b0 := a0 + arc * float(i) / float(steps)
			var b1 := a0 + arc * float(i + 1) / float(steps)
			out.append_array([Vector3(cos(b0), 0.0, sin(b0)) * radius, Vector3(cos(b1), 0.0, sin(b1)) * radius])
	if not full:
		for b: float in [a0, a0 + arc]:
			out.append_array([Vector3(cos(b), 0.0, sin(b)) * r_in, Vector3(cos(b), 0.0, sin(b)) * r_out])
	return out


## Pourtour d'un couloir (boîte plate centrée de `half_w` × `length`), en segments, au-dessus de la boîte. Pure.
static func corridor_outline(half_w: float, length: float) -> PackedVector3Array:
	var h := length * 0.5
	var y := 0.011
	var c := [Vector3(-half_w, y, -h), Vector3(half_w, y, -h), Vector3(half_w, y, h), Vector3(-half_w, y, h)]
	var out := PackedVector3Array()
	for i in 4:
		out.append_array([c[i], c[(i + 1) % 4]])
	return out


## Triangles du rideau : un quad vertical par segment, sommets du haut à la même place que ceux du bas (le shader les
## monte selon la préparation). Pure.
static func curtain_vertices(segments: PackedVector3Array) -> PackedVector3Array:
	var out := PackedVector3Array()
	for i in range(0, segments.size() - 1, 2):
		var a := segments[i]
		var b := segments[i + 1]
		out.append_array([a, b, b, a, b, a])
	return out


## UV2 du rideau (x = 1 : sommet de rideau ; y = 0 au pied, 1 en haut), dans l'ordre de `curtain_vertices`. Pure.
static func curtain_uv2(segment_points: int) -> PackedVector2Array:
	var out := PackedVector2Array()
	for i in range(0, segment_points - 1, 2):
		out.append_array([Vector2(1, 0), Vector2(1, 0), Vector2(1, 1), Vector2(1, 0), Vector2(1, 1), Vector2(1, 1)])
	return out


## Fin d'une marque. Si le coup est tombé (jauge ≥ `decal > release_from`), la zone flambe puis se consume par plaques
## en `decal > release_s` secondes ; sinon (attaque interrompue) elle disparaît tout de suite, pour ne jamais faire
## croire à un coup qui n'a pas eu lieu. La marque elle-même est libérée TOUT DE SUITE (le jeu, la réplication et
## l'invité la voient partir au même instant) : ce qui se consume est une copie locale, jamais répliquée. L'invité joue
## la même fin quand l'hôte retire la marque (`ReplicaWorld._gone`). `into` : où poser la copie (défaut : le parent de
## la marque ; une flaque qui disparaît avec son nœud passe le parent de celui-ci). Renvoie la copie (ou null).
static func burn_out(node: Node3D, into: Node = null) -> MeshInstance3D:
	if node == null or not is_instance_valid(node):
		return null
	var mi := node as MeshInstance3D
	var cfg := config()
	var life := float(cfg.get("release_s", 0.4))
	var parent := into if into != null else node.get_parent()
	if mi == null or not is_decal(mi.material_override) or parent == null or not node.is_inside_tree() or life <= 0.0 \
			or progress_of(mi.material_override) < float(cfg.get("release_from", 0.9)):
		node.queue_free()
		return null
	var mat := (mi.material_override as ShaderMaterial).duplicate() as ShaderMaterial
	var ghost := MeshInstance3D.new()
	ghost.mesh = mi.mesh
	ghost.material_override = mat
	ghost.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	ghost.set_meta(LOCAL_META, true)
	ghost.add_to_group(&"fx")
	parent.add_child(ghost)
	ghost.global_transform = node.global_transform
	attach_curtain(ghost)
	node.queue_free()
	if _photosensitive(ghost):
		mat.set_shader_parameter("release_flash", float(cfg.get("release_flash", 1.6)) * float(cfg.get("photosensitive_flash_mult", 0.3)))
	mat.set_shader_parameter("progress", 1.0)
	var tw := ghost.create_tween()
	tw.tween_method(func(v: float) -> void: mat.set_shader_parameter("release", v), 0.001, 1.0, life)
	tw.tween_callback(ghost.queue_free)
	return ghost


static func _photosensitive(node: Node) -> bool:
	var fb := node.get_tree().root.get_node_or_null(^"Feedback")
	return fb != null and bool(fb.get("photosensitive"))


## Triangles d'un disque plat de rayon `radius` (un triangle par pas, centre en 0). Pure.
static func _disc_vertices(radius: float, steps := 36) -> PackedVector3Array:
	var out := PackedVector3Array()
	for i in steps:
		var b0 := TAU * float(i) / float(steps)
		var b1 := TAU * float(i + 1) / float(steps)
		var o0 := Vector3(cos(b0), 0.0, sin(b0)) * radius
		var o1 := Vector3(cos(b1), 0.0, sin(b1)) * radius
		out.append_array([Vector3.ZERO, o1, o0])
	return out


static func _base(color: Color, shape: int) -> ShaderMaterial:
	var cfg := config()
	var mat := ShaderMaterial.new()
	mat.shader = SHADER
	mat.set_shader_parameter("shape", shape)
	# Mode daltonien (audit point 37) : couleur de danger remplacée par la palette des options, visuel local
	var shown := DangerPalette.adapt(color)
	mat.set_shader_parameter("tint", Color(shown.r, shown.g, shown.b, 1.0))
	mat.set_meta(&"source_color", Color(color.r, color.g, color.b, 1.0))
	mat.set_meta(&"alpha", color.a)
	mat.set_shader_parameter("strength", strength_of(color.a, cfg))
	mat.set_shader_parameter("progress", 0.0)
	mat.set_shader_parameter("release", 0.0)
	mat.set_shader_parameter("pattern", pattern_for(color, cfg))
	_seed += 1
	mat.set_shader_parameter("seed", float(_seed % 23) * 1.37)
	for key: String in LOOK_KEYS:
		if cfg.has(key):
			mat.set_shader_parameter(key, float(cfg[key]))
	return mat
