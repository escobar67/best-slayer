extends SceneTree
## Mesure de lisibilité (feuille de route M1) : « le héros n'est jamais couvert à plus de 50 % par ses propres effets,
## mesuré sur 10 captures à 30 ennemis ».
## Pour chaque capture, le jeu est mis en pause et l'image est rendue trois fois, le modèle du héros peint en magenta
## pur sans éclairage : M0 = effets du héros masqués, M1 = effets visibles ; plus B, l'image normale (pour l'œil).
## plus H0 : effets ET modèle masqués.
## Silhouette = pixels où M0 diffère de H0 (le héros peint s'y voit). Couverture = part de la silhouette où M1 diffère
## de M0 (effet opaque, traîne, lueur, chiffre devant). Correctif du 2026-12-09 (audit extérieur du 2026-12-08, fait 3) :
## la silhouette était cherchée en magenta PUR, mais l'exposition AgX et la passe de finition des arènes rendent le
## masque rose (≈ 0,9 / 0,5 / 0,85) : 0 px pour les 4 héros, verdict « tenu » sans rien mesurer. On compare désormais
## des rendus entre eux, quelle que soit la tonalité de l'écran, et une silhouette sous `MIN_SILHOUETTE` est une erreur.
## « Visible » (2026-12-09, chantier 1 du même audit) : silhouette rapportée à celle du héros quand les ennemis sont
## retirés (rendus HF / MF) ; elle dit combien la mêlée le cache.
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
const CoverageRules := preload("res://tools/qa/coverage_rules.gd")
const ENEMY_SCENES := ["res://src/gameplay/enemies/enemy.tscn", "res://src/gameplay/enemies/enemy_ranged.tscn",
	"res://src/gameplay/enemies/tank.tscn"]
const ENEMIES := 30
const LIMIT := 0.5
## Couverture à partir de laquelle chaque groupe d'effets est aussi mesuré seul (nomme les coupables bien avant le seuil).
const GROUP_FROM := 0.05
const MAGENTA := Color(1.0, 0.0, 1.0)
## Écart entre deux rendus (somme des 3 canaux, 0..3) au-delà duquel un pixel a changé. Le grain de film de la passe
## de finition bouge un peu d'un rendu à l'autre (≈ 0,05) : le seuil reste bien au-dessus.
const MASK_TOL := 0.3
## Silhouette minimale (pixels comptés, un sur quatre) : en dessous, la mesure est fausse et le script s'arrête en erreur.
const MIN_SILHOUETTE := 200
## Marge autour du cadre du héros à l'écran (px).
const RECT_MARGIN := 24
## Boîte du héros (m) : demi-largeur au sol (épée et cape comprises), hauteur.
const HERO_BOX := Vector2(1.4, 2.6)

var _hero := "fantassin"
var _suffix := "mesure"
## Si non vide, seule la capture de ce nom est mesurée (les actions du jeu sont rejouées quand même) : repasses rapides.
var _only := ""
var _player: Node3D
var _baseline: Dictionary = {}
var _rows: PackedStringArray = []
var _results: Array = []
## Captures dont la silhouette est trop petite pour être mesurée : le rapport le dit et le script sort en erreur.
var _errors: PackedStringArray = []


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		_hero = args[0]
	if args.size() > 1:
		_suffix = args[1]
	if args.size() > 2:
		_only = args[2]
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
	for e in _errors:
		push_error("COUVERTURE mesure invalide — " + e)
	quit(1 if not _errors.is_empty() else 0)


## Coupe (`on` faux) ou rétablit les effets d'écran qui mêlent les pixels voisins (SSR, SSIL, SSAO, lueur). Renvoie
## l'état d'avant, à repasser pour rétablir.
func _screen_fx(on: bool, saved: Dictionary) -> Dictionary:
	var env := root.get_viewport().world_3d.environment if root.get_viewport().world_3d != null else null
	if env == null:
		var we := current_scene.find_children("*", "WorldEnvironment", true, false)
		env = (we[0] as WorldEnvironment).environment if not we.is_empty() else null
	if env == null:
		return {}
	var keys := ["ssr_enabled", "ssil_enabled", "ssao_enabled", "glow_enabled"]
	if on:
		for k in saved:
			env.set(k, saved[k])
		return {}
	var before := {}
	for k in keys:
		before[k] = env.get(k)
		env.set(k, false)
	return before


## Rendus comparables pixel à pixel : sans anticrénelage temporel ni mise à l'échelle (leur tremblement d'un rendu à
## l'autre marquait tous les contours de l'écran, mesuré le 2026-12-09). Reposé avant chaque mesure : les réglages
## vidéo du jeu peuvent le remettre.
func _stable_view() -> void:
	var vp := root.get_viewport()
	vp.use_taa = false
	vp.screen_space_aa = Viewport.SCREEN_SPACE_AA_DISABLED
	vp.msaa_3d = Viewport.MSAA_DISABLED
	vp.scaling_3d_mode = Viewport.SCALING_3D_MODE_BILINEAR
	vp.scaling_3d_scale = 1.0


## Cadre du héros à l'écran : boîte de `HERO_BOX` m autour de ses pieds, projetée, marge `RECT_MARGIN` px. Seule zone
## lue par la mesure. (Pas la boîte des maillages : celle des modèles animés Tripo est fausse, mesuré le 2026-12-09.)
func _hero_rect() -> Rect2i:
	# Caméra qui rend vraiment l'image (un plan de séquence peut remplacer celle du héros)
	var cam := root.get_viewport().get_camera_3d()
	if cam == null:
		return Rect2i()
	var box := AABB(_player.global_position + Vector3(-HERO_BOX.x, 0.0, -HERO_BOX.x), Vector3(HERO_BOX.x * 2.0, HERO_BOX.y, HERO_BOX.x * 2.0))
	var lo := Vector2(INF, INF)
	var hi := Vector2(-INF, -INF)
	for i in 8:
		var corner := box.get_endpoint(i)
		if cam.is_position_behind(corner):
			continue
		var p := cam.unproject_position(corner)
		lo = lo.min(p)
		hi = hi.max(p)
	if lo.x == INF:
		return Rect2i()
	return Rect2i(Vector2i(lo) - Vector2i.ONE * RECT_MARGIN, Vector2i(hi - lo) + Vector2i.ONE * RECT_MARGIN * 2)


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
	if not _only.is_empty() and label != _only:
		return
	paused = true
	# Temps du rendu figé : les shaders au TIME des ennemis, les particules et le fondu des ennemis translucides ne
	# bougent plus d'un rendu à l'autre (la pause de l'arbre ne fige pas TIME ; audit AAA constat 16, 2026-12-10)
	var time_scale_before := Engine.time_scale
	Engine.time_scale = 0.0
	_stable_view()
	var fx := _effect_visuals()
	var saved_fx := {}
	var b := await _render()
	var mats := {}
	for v in _model_visuals():
		if v is GeometryInstance3D:
			mats[v.get_instance_id()] = [v, (v as GeometryInstance3D).material_override]
			(v as GeometryInstance3D).material_override = _mask_mat()
	# Effets d'écran qui font « baver » le héros peint sur ses voisins (reflets, lumière renvoyée, occlusion) : coupés
	# pour les rendus de masque, sinon la silhouette déborde sur les ennemis proches (mesuré le 2026-12-09 : jusqu'à
	# 3 fois la silhouette sans ennemis)
	var env_saved := _screen_fx(false, {})
	var m1 := await _render()
	_set_visible(fx, false, saved_fx)
	var m0 := await _render()
	# Même rendu une seconde fois : un pixel qui change sans rien avoir changé bouge tout seul, pas à cause des effets
	var m0b := await _render()
	# Héros retiré, mais son ombre gardée : sinon l'ombre au sol compterait dans la silhouette
	var casts := {}
	for v in _model_visuals():
		if v is GeometryInstance3D:
			casts[v] = (v as GeometryInstance3D).cast_shadow
			(v as GeometryInstance3D).cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_SHADOWS_ONLY
	var h0 := await _render()
	# Les mêmes sans les ennemis : silhouette entière du héros, pour la part que la mêlée laisse voir
	var hidden_enemies := {}
	for e in get_nodes_in_group("enemy"):
		if e is Node3D:
			hidden_enemies[e] = (e as Node3D).visible
			(e as Node3D).visible = false
	var hf := await _render()
	for v: GeometryInstance3D in casts:
		if is_instance_valid(v):
			v.cast_shadow = casts[v]
	var mf := await _render()
	# Sans ennemis, effets visibles : un effet n'est compté sur le héros que s'il y est peint aussi sans l'ennemi
	# translucide qui passe devant (lumière, liseré ou fondu d'ennemi ne sont pas des effets sur le héros)
	_set_visible(fx, true, saved_fx)
	var mf1 := await _render()
	_set_visible(fx, false, saved_fx)
	for e: Node3D in hidden_enemies:
		if is_instance_valid(e):
			e.visible = hidden_enemies[e]
	_screen_fx(true, env_saved)
	# Au-dessus du seuil : part de chaque groupe d'effets, affiché seul (les suspects nommés par `_group_of`)
	var by_group := {}
	if _quick_ratio(h0, m0, m1, hf, mf, m0b, mf1) >= GROUP_FROM:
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
			by_group[g] = _quick_ratio(h0, m0, mg, hf, mf, m0b, mf1)
	_set_visible(fx, true, saved_fx)
	for id in mats:
		var pair: Array = mats[id]
		if is_instance_valid(pair[0]):
			(pair[0] as GeometryInstance3D).material_override = pair[1]
	Engine.time_scale = time_scale_before
	paused = false
	var stats := _coverage(h0, m0, m1, b, hf, mf, m0b, mf1)
	stats["full"] = int(CoverageRules.coverage(hf, mf, mf, MASK_TOL, 2, null, _hero_rect())["silhouette"])
	stats["visible"] = float(stats["silhouette"]) / float(stats["full"]) if int(stats["full"]) > 0 else 0.0
	# Pour mémoire : la même image avec l'ancienne règle (sans écart des pixels instables ni contrôle sans ennemis)
	stats["naive"] = float(CoverageRules.coverage(h0, m0, m1, MASK_TOL, 2, null, _hero_rect(), hf, mf)["ratio"])
	stats["label"] = label
	stats["effects"] = fx.size()
	stats["near"] = _near_effects(fx)
	var parts: PackedStringArray = []
	for g in by_group:
		if float(by_group[g]) >= 0.02:
			parts.append("%s %.0f %%" % [g, float(by_group[g]) * 100.0])
	stats["groups"] = ", ".join(parts)
	_results.append(stats)
	if int(stats["full"]) < MIN_SILHOUETTE:
		var bad := stats["view"] as Image
		var r := _hero_rect()
		if r.has_area():
			bad.fill_rect(Rect2i(r.position, Vector2i(r.size.x, 2)), Color.YELLOW)
			bad.fill_rect(Rect2i(r.position + Vector2i(0, r.size.y), Vector2i(r.size.x, 2)), Color.YELLOW)
		DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
		bad.save_jpg(ProjectSettings.globalize_path(OUT + "couverture-%s-%s-invalide-%d.jpg" % [_hero, _suffix, _results.size()]), 0.8)
		_errors.append("%s : silhouette de %d px seulement sans ennemis (héros hors champ ou masque raté)" % [label, int(stats["full"])])
	print("COUVERTURE %-22s silhouette %6d px (sans ennemis %6d, visible %5.1f %%, instables %d)  couverte %5.1f %% (ancienne règle %5.1f %%)  effets %d  proches : %s"
		% [label, stats["silhouette"], stats["full"], float(stats["visible"]) * 100.0, int(stats["unstable"]),
		float(stats["ratio"]) * 100.0, float(stats["naive"]) * 100.0, fx.size(), stats["near"]])
	if not str(stats["groups"]).is_empty():
		print("COUVERTURE   part de chaque groupe seul : ", stats["groups"])


## Nom de groupe d'un visuel d'effet : nom du nœud ancêtre direct sous la scène ou sous le héros, sans numéro.
func _group_of(v: Node) -> String:
	var n := v
	while n.get_parent() != null and n.get_parent() != current_scene and n.get_parent() != _player:
		n = n.get_parent()
	var name := str(n.name).rstrip("0123456789@").trim_prefix("@")
	return "%s (%s)" % [name, n.get_class()]


## Part de la silhouette (m0 ≠ h0) qui a changé dans m1, sans image de contrôle.
func _quick_ratio(h0: Image, m0: Image, m1: Image, hf: Image, mf: Image, m0b: Image, mf1: Image) -> float:
	var r := CoverageRules.coverage(h0, m0, m1, MASK_TOL, 2, null, _hero_rect(), hf, mf, m0b, mf1)
	return float(r["ratio"])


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


## Couverture d'une capture, et image de contrôle (silhouette cyan, couverture magenta) sur B.
func _coverage(h0: Image, m0: Image, m1: Image, b: Image, hf: Image = null, mf: Image = null, m0b: Image = null,
		mf1: Image = null) -> Dictionary:
	var view := b.duplicate() as Image
	var r := CoverageRules.coverage(h0, m0, m1, MASK_TOL, 2, view, _hero_rect(), hf, mf, m0b, mf1)
	r["view"] = view
	return r


func _write_report() -> void:
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	var lines: PackedStringArray = []
	lines.append("# Couverture du héros par ses propres effets — %s" % _hero)
	lines.append("")
	lines.append("- Date : %s ; %d ennemis ; rendu %s (%s)" % [Time.get_date_string_from_system(), ENEMIES,
		RenderingServer.get_current_rendering_method(), RenderingServer.get_video_adapter_name()])
	lines.append("- Seuil de la feuille de route (M1) : au plus %d %% de la silhouette couverte sur chaque capture" % int(LIMIT * 100))
	lines.append("- Méthode : `tools/qa/mesure_couverture_heros.gd` (images avec, sans effets, sans héros ; temps du rendu figé ;")
	lines.append("  pixels qui bougent seuls écartés, effet compté seulement s'il est aussi peint sur le héros sans les ennemis)")
	lines.append("")
	lines.append("- Visible : part de la silhouette entière du héros (ennemis retirés) que la mêlée laisse voir (chantier 1 de")
	lines.append("  l'audit extérieur du 2026-12-08, « héros repérable en mêlée » ; observation, sans seuil de la feuille de route)")
	lines.append("")
	lines.append("| Capture | Silhouette (px) | Instables (px) | Visible | Couverte | Effets | Seuil | Part par effet (dès 5 %), sinon effets à moins de 1,5 m |")
	lines.append("|---|---|---|---|---|---|---|---|")
	var worst := 0.0
	for r in _results:
		worst = maxf(worst, float(r["ratio"]))
		lines.append("| %s | %d | %d | %.0f %% | %.0f %% | %d | %s | %s |" % [r["label"], r["silhouette"], int(r["unstable"]), float(r["visible"]) * 100.0,
			float(r["ratio"]) * 100.0,
			r["effects"], "dépassé" if float(r["ratio"]) > LIMIT else "tenu",
			r["groups"] if not str(r["groups"]).is_empty() else r["near"]])
	lines.append("")
	lines.append("Pire capture : %.0f %%." % (worst * 100.0))
	var least := 1.0
	for r in _results:
		least = minf(least, float(r["visible"]))
	lines.append("Héros le moins visible : %.0f %% de sa silhouette." % (least * 100.0))
	if not _errors.is_empty():
		lines.append("")
		lines.append("**Mesure invalide** (silhouette trop petite) : " + "; ".join(_errors))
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
