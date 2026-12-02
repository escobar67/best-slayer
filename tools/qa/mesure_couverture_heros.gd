extends SceneTree
## Mesure de lisibilité (feuille de route M1) : « le héros n'est jamais couvert à plus de 50 % par ses propres effets,
## mesuré sur 10 captures à 30 ennemis ».
## Pour chaque capture, le jeu est mis en pause et l'image est rendue trois fois, le modèle du héros peint en magenta
## pur sans éclairage : M0 = effets du héros masqués, M1 = effets visibles ; plus B, l'image normale (pour l'œil).
## Silhouette = pixels magenta de M0 (le reste de l'image peut bouger d'un rendu à l'autre sans fausser la mesure).
## Couverture = part de la silhouette qui n'est plus magenta dans M1 (effet opaque, traîne, lueur, chiffre devant).
## « Effets du héros » = tout visuel ajouté pendant la partie hors ennemis (gerbes, traînes, ondes, chiffres de dégâts)
## et tout visuel du héros hors de son modèle (`Body/Model`). Les ennemis sont figés : ils ne posent aucun télégraphe.
## Observations seulement : le script mesure et écrit, le verdict est le seuil de la feuille de route rappelé à côté.
## Linux (rendu Forward+ comme sur le PC ; Vulkan logiciel : `apt-get install mesa-vulkan-drivers`) :
##   xvfb-run -a -s "-screen 0 1280x720x24" <godot> --path . --rendering-driver vulkan --resolution 960x540 \
##   --fixed-fps 30 -s res://tools/qa/mesure_couverture_heros.gd -- <héros> [suffixe]      (≈ 8 min par héros)
## Ne pas mesurer en `opengl3` : le rendu de compatibilité ignore la transparence des chiffres de dégâts
## (`GeometryInstance3D.transparency`), la couverture y est surestimée (Sévère : 60 % contre 24 % en Forward+).
## Sortie : production/qa/lisibilite/couverture-<héros>-<suffixe>.md et les 3 pires captures (JPEG, silhouette en cyan,
## partie couverte en magenta).

const OUT := "res://production/qa/lisibilite/"
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const ENEMY_SCENES := ["res://src/gameplay/enemies/enemy.tscn", "res://src/gameplay/enemies/enemy_ranged.tscn",
	"res://src/gameplay/enemies/tank.tscn"]
const ENEMIES := 30
const LIMIT := 0.5
const MAGENTA := Color(1.0, 0.0, 1.0)
## Écart à la couleur du masque (somme des 3 canaux, 0..3) au-delà duquel le pixel n'est plus le héros nu.
## Large : le brouillard, la lueur (glow) et la tonalité de l'écran décalent un peu le magenta.
const MASK_TOL := 0.55

var _hero := "fantassin"
var _suffix := "mesure"
var _player: Node3D
var _baseline: Dictionary = {}
var _rows: PackedStringArray = []
var _results: Array = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	if args.size() > 1:
		_suffix = args[1]
	_run.call_deferred()


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _press(buttons: int, move := Vector2.ZERO) -> void:
	_player.call("submit_frame", InputFrame.make(0, move, float(_player.get("pivot").rotation.y), buttons, 0))


func _tap(buttons: int, move := Vector2.ZERO) -> void:
	_press(buttons, move)
	await process_frame
	_press(0)


func _run() -> void:
	(root.get_node("Settings").get("video") as Dictionary)["fx_quality"] = 2
	root.get_node("MatchSettings").set("mutators", "off")
	root.get_node("MatchSettings").set("hero", _hero)
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _frames(12)
	var arena := current_scene
	arena.get_node("WaveManager").set_physics_process(false)
	var look := arena.get_node_or_null("ArenaLook")
	if look != null:
		look.call("apply_look")
	_player = get_first_node_in_group("player") as Node3D
	_player.set("hub_mode", true)   # invulnérable sans clignoter
	var cam := _player.get("camera") as Camera3D
	var fwd := -cam.global_basis.z
	fwd.y = 0.0
	fwd = fwd.normalized()
	var right := fwd.cross(Vector3.UP).normalized()
	# 30 ennemis en éventail devant et autour du héros, comme une vague dense
	for i in ENEMIES:
		var e := (load(ENEMY_SCENES[i % ENEMY_SCENES.size()]) as PackedScene).instantiate() as Node3D
		e.set("health_multiplier", 200.0)
		arena.add_child(e)
		var a := -PI * 0.75 + PI * 1.5 * float(i) / float(ENEMIES - 1)
		var r := 2.4 + float(i % 3) * 1.6
		e.global_position = _player.global_position + (fwd * cos(a) + right * sin(a)) * r
	await _frames(4)
	for e in get_nodes_in_group("enemy"):
		e.set_physics_process(false)
	await _frames(8)
	for c in arena.get_children():
		_baseline[c.get_instance_id()] = true
	# 10 captures au cœur du kit : combo, finisher, compétence, ultime, dash
	await _tap(InputFrame.ATTACK)
	await _frames(3)
	await _measure("combo 1")
	await _frames(5)
	await _tap(InputFrame.ATTACK)
	await _frames(3)
	await _measure("combo 2")
	await _frames(5)
	await _tap(InputFrame.ATTACK)
	await _frames(6)
	await _measure("finisher")
	await _frames(4)
	await _measure("finisher, fin")
	await _frames(14)
	await _tap(InputFrame.SKILL)
	await _frames(4)
	await _measure("compétence")
	await _frames(6)
	await _measure("compétence, fin")
	await _frames(20)
	await _tap(InputFrame.ULTIMATE)
	await _frames(8)
	await _measure("ultime")
	await _frames(10)
	await _measure("ultime, fin")
	await _frames(20)
	await _tap(InputFrame.DASH, Vector2(0, -1))
	await _frames(2)
	await _measure("dash")
	await _tap(InputFrame.ATTACK)
	await _frames(4)
	await _measure("attaque après dash")
	_write_report()
	quit()


## Visuels « effets du héros » à masquer pour l'image A.
func _effect_visuals() -> Array[VisualInstance3D]:
	var out: Array[VisualInstance3D] = []
	var model := _player.get_node_or_null("Body/Model")
	for n in _player.find_children("*", "VisualInstance3D", true, false):
		if model == null or not model.is_ancestor_of(n):
			out.append(n as VisualInstance3D)
	for c in current_scene.get_children():
		if _baseline.has(c.get_instance_id()) or c == _player or c.is_in_group("enemy"):
			continue
		if c is VisualInstance3D:
			out.append(c as VisualInstance3D)
		for n in c.find_children("*", "VisualInstance3D", true, false):
			out.append(n as VisualInstance3D)
	return out


func _model_visuals() -> Array[VisualInstance3D]:
	var out: Array[VisualInstance3D] = []
	var model := _player.get_node_or_null("Body/Model")
	if model == null:
		return out
	for n in model.find_children("*", "VisualInstance3D", true, false):
		out.append(n as VisualInstance3D)
	return out


func _render() -> Image:
	await RenderingServer.frame_post_draw
	await RenderingServer.frame_post_draw
	return root.get_viewport().get_texture().get_image()


func _set_visible(list: Array[VisualInstance3D], on: bool, saved: Dictionary) -> void:
	for v in list:
		if not is_instance_valid(v):
			continue
		if not on:
			saved[v.get_instance_id()] = v.visible
			v.visible = false
		elif saved.has(v.get_instance_id()):
			v.visible = bool(saved[v.get_instance_id()])


func _measure(label: String) -> void:
	paused = true
	var fx := _effect_visuals()
	var saved_fx := {}
	var b := await _render()
	var mats := {}
	for v in _model_visuals():
		if v is GeometryInstance3D:
			mats[v.get_instance_id()] = [v, (v as GeometryInstance3D).material_override]
			(v as GeometryInstance3D).material_override = _mask_mat()
	var m1 := await _render()
	_set_visible(fx, false, saved_fx)
	var m0 := await _render()
	# Au-dessus du seuil : part de chaque groupe d'effets, affiché seul (les suspects nommés par `_group_of`)
	var by_group := {}
	if _quick_ratio(m0, m1) > LIMIT:
		var groups := {}
		for v in fx:
			if is_instance_valid(v) and bool(saved_fx.get(v.get_instance_id(), false)):
				var g := _group_of(v)
				if not groups.has(g):
					groups[g] = [] as Array[VisualInstance3D]
				(groups[g] as Array[VisualInstance3D]).append(v)
		for g in groups:
			var list: Array[VisualInstance3D] = groups[g]
			for v in list:
				v.visible = true
			var mg := await _render()
			for v in list:
				v.visible = false
			by_group[g] = _quick_ratio(m0, mg)
	_set_visible(fx, true, saved_fx)
	for id in mats:
		var pair: Array = mats[id]
		if is_instance_valid(pair[0]):
			(pair[0] as GeometryInstance3D).material_override = pair[1]
	paused = false
	var stats := _coverage(m0, m1, b)
	stats["label"] = label
	stats["effects"] = fx.size()
	stats["near"] = _near_effects(fx)
	var parts: PackedStringArray = []
	for g in by_group:
		if float(by_group[g]) >= 0.02:
			parts.append("%s %.0f %%" % [g, float(by_group[g]) * 100.0])
	stats["groups"] = ", ".join(parts)
	_results.append(stats)
	print("COUVERTURE %-22s silhouette %6d px  couverte %5.1f %%  effets %d  proches : %s" % [label, stats["silhouette"],
		float(stats["ratio"]) * 100.0, fx.size(), stats["near"]])
	if not str(stats["groups"]).is_empty():
		print("COUVERTURE   part de chaque groupe seul : ", stats["groups"])


## Nom de groupe d'un visuel d'effet : nom du nœud ancêtre direct sous la scène ou sous le héros, sans numéro.
func _group_of(v: Node) -> String:
	var n := v
	while n.get_parent() != null and n.get_parent() != current_scene and n.get_parent() != _player:
		n = n.get_parent()
	var name := str(n.name).rstrip("0123456789@").trim_prefix("@")
	return "%s (%s)" % [name, n.get_class()]


## Part de la silhouette (magenta de m0) qui n'est plus magenta dans m1, sans image de contrôle.
func _quick_ratio(m0: Image, m1: Image) -> float:
	var sil := 0
	var cov := 0
	for y in range(0, m0.get_height(), 2):
		for x in range(0, m0.get_width(), 2):
			if _diff(m0.get_pixel(x, y), MAGENTA) > MASK_TOL:
				continue
			sil += 1
			if _diff(m1.get_pixel(x, y), MAGENTA) > MASK_TOL:
				cov += 1
	return float(cov) / float(sil) if sil > 0 else 0.0


## Effets visibles à moins de 1,5 m (au sol) du héros, par nom de nœud parent/nœud : les suspects d'une couverture.
func _near_effects(fx: Array[VisualInstance3D]) -> String:
	var counts := {}
	for v in fx:
		if not is_instance_valid(v) or not v.is_visible_in_tree():
			continue
		var d := Vector2(v.global_position.x - _player.global_position.x, v.global_position.z - _player.global_position.z)
		if d.length() > 1.5:
			continue
		var key := "%s/%s" % [v.get_parent().name, v.name] if v.get_parent() != null else str(v.name)
		key = key.rstrip("0123456789@")
		counts[key] = int(counts.get(key, 0)) + 1
	var parts: PackedStringArray = []
	for k in counts:
		parts.append("%s×%d" % [k, counts[k]])
	return ", ".join(parts)


var _mask: StandardMaterial3D


func _mask_mat() -> StandardMaterial3D:
	if _mask == null:
		_mask = StandardMaterial3D.new()
		_mask.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
		_mask.albedo_color = MAGENTA
		_mask.disable_fog = true
	return _mask


func _diff(p: Color, q: Color) -> float:
	return absf(p.r - q.r) + absf(p.g - q.g) + absf(p.b - q.b)


## Couverture d'une capture, et image de contrôle (silhouette cyan, couverture magenta) sur B.
func _coverage(m0: Image, m1: Image, b: Image) -> Dictionary:
	var w := m0.get_width()
	var h := m0.get_height()
	var sil := 0
	var cov := 0
	var view := b.duplicate() as Image
	for y in range(0, h, 2):
		for x in range(0, w, 2):
			if _diff(m0.get_pixel(x, y), MAGENTA) > MASK_TOL:
				continue
			sil += 1
			if _diff(m1.get_pixel(x, y), MAGENTA) > MASK_TOL:
				cov += 1
				view.set_pixel(x, y, Color(1.0, 0.1, 0.9))
			else:
				view.set_pixel(x, y, Color(0.1, 1.0, 1.0))
	return {"silhouette": sil, "covered": cov, "ratio": float(cov) / float(sil) if sil > 0 else 0.0, "view": view}


func _write_report() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var lines: PackedStringArray = []
	lines.append("# Couverture du héros par ses propres effets — %s" % _hero)
	lines.append("")
	lines.append("- Date : %s ; %d ennemis ; rendu %s (%s)" % [Time.get_date_string_from_system(), ENEMIES,
		RenderingServer.get_current_rendering_method(), RenderingServer.get_video_adapter_name()])
	lines.append("- Seuil de la feuille de route (M1) : au plus %d %% de la silhouette couverte sur chaque capture" % int(LIMIT * 100))
	lines.append("- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros)")
	lines.append("")
	lines.append("| Capture | Silhouette (px) | Couverte | Effets | Seuil | Part par effet (au-dessus du seuil), sinon effets à moins de 1,5 m |")
	lines.append("|---|---|---|---|---|---|")
	var worst := 0.0
	for r in _results:
		worst = maxf(worst, float(r["ratio"]))
		lines.append("| %s | %d | %.0f %% | %d | %s | %s |" % [r["label"], r["silhouette"], float(r["ratio"]) * 100.0,
			r["effects"], "dépassé" if float(r["ratio"]) > LIMIT else "tenu",
			r["groups"] if not str(r["groups"]).is_empty() else r["near"]])
	lines.append("")
	lines.append("Pire capture : %.0f %%." % (worst * 100.0))
	var sorted := _results.duplicate()
	sorted.sort_custom(func(p: Dictionary, q: Dictionary) -> bool: return float(p["ratio"]) > float(q["ratio"]))
	for i in mini(3, sorted.size()):
		var r: Dictionary = sorted[i]
		var file := "couverture-%s-%s-%d.jpg" % [_hero, _suffix, i + 1]
		(r["view"] as Image).save_jpg(ProjectSettings.globalize_path(OUT + file), 0.82)
		lines.append("- `%s` : %s (%.0f %%)" % [file, r["label"], float(r["ratio"]) * 100.0])
	var path := OUT + "couverture-%s-%s.md" % [_hero, _suffix]
	var f := FileAccess.open(path, FileAccess.WRITE)
	f.store_string("\n".join(lines) + "\n")
	f.close()
	print("COUVERTURE pire %.0f %% → %s" % [worst * 100.0, path])
