extends Node3D
## Morceaux du Grand Recycleur posés dans l'arène dès le début de la partie (apparition R1, choix de Juan David du
## 2026-12-10, « oui, tiré au début » le 2026-12-11).
##
## - 3 gros morceaux dans l'aire de jeu (`bosses.json > grand_recycleur > scraps > big`) : épaves solides
##   (StaticBody3D, calque 1) d'au plus 1 m de haut ; on monte dessus, les ennemis les contournent et un ennemi projeté
##   contre l'un d'eux est étourdi comme contre un mur (enemy_base.gd, `_check_wall_slam`).
## - Petits morceaux dans le décor inaccessible mais visible (`decor`) : sommets de murs, galeries, corniches trouvés
##   par un rayon tombé du ciel au-delà du bord de l'arène ; purement visuels. Un par secteur angulaire (2026-12-12,
##   retour de Juan David : « répartir tous les morceaux sur toute l'arène et dans le décor ») : ils viennent de partout.
## - Débris bas au sol de l'aire de jeu (`floor`), entre le centre dégagé et les murs, un par secteur ; visuels, sous
##   0,5 m (on passe dessus), ils rejoignent le boss avec les autres.
## - Places tirées de la graine de la partie (flux dérivé « recycleur », sans consommer les flux de jeu) et des
##   collisions du décor : identiques chez tous les joueurs d'une coop.
## - À l'arrivée du boss, boss_assemble_arrival.gd fait voler les morceaux jusqu'à lui un à un ; à sa mort
##   (`scatter`), les gros retombent ailleurs, entre `scatter_radius` m du point de mort et à plus de
##   `hero_clearance_m` d'un héros, et les petits regagnent le décor.
##
## Exemple : var s := RecyclerScraps.new(); arena.add_child(s); s.build(Rng.master_seed(), cfg, edge_m)

const GameRng := preload("res://src/core/game_rng.gd")
const RngScript := preload("res://src/core/rng.gd")
const FxBursts := preload("res://src/vfx/aaa/fx_bursts.gd")
const BossRagdoll := preload("res://src/gameplay/bosses/boss_ragdoll.gd")
const GROUP := &"recycler_scraps"

## Gros morceaux (corps solides), puis petits morceaux du décor.
var big: Array[StaticBody3D] = []
var decor: Array[Node3D] = []
## Places des petits morceaux dans le décor (repère global), où ils reviennent après la mort du boss.
var decor_spots: Array[Transform3D] = []
## Débris au sol de l'aire de jeu (visuels) et leurs places, où ils reviennent après la mort du boss.
var floor_bits: Array[Node3D] = []
var floor_spots: Array[Transform3D] = []
var cfg := {}
var _seed := 0
var _scatters := 0
var _flights: Array[Dictionary] = []


## Graine des places, dérivée de la graine maître sans toucher aux flux de jeu (même principe que le relief).
static func scraps_seed(master: int) -> int:
	return RngScript.derive_stream_seed(master, "recycleur")


## Vrai si la partie doit poser les morceaux : boss final tiré au début = Recycleur, ou mode Entraînement.
static func wanted(final_boss_id: String, practice: bool) -> bool:
	return practice or final_boss_id == "grand_recycleur"


## Places des gros morceaux : [{model, size: Vector3, pos: Vector2, yaw}] dans le repère de l'arène. `is_free(pos,
## size, yaw)` dit si l'emprise (élargie du passage) est libre et à plat. Même graine et même décor ⇒ mêmes places.
## `clear_m` : aucune emprise à moins de `clear_m` du centre de l'arène (le centre reste dégagé).
static func plan_big(seed_value: int, c: Dictionary, is_free: Callable, center := Vector2.ZERO,
		radius: Array = [], avoid: Array = [], avoid_m := 0.0, clear_m := 0.0) -> Array:
	var rng := GameRng.new(seed_value)
	var out: Array = []
	var passage := float(c.get("passage_m", 3.0))
	for piece: Dictionary in c.get("big", []):
		var sz: Array = piece.get("size", [2.0, 0.8, 1.2])
		var size := Vector3(float(sz[0]), float(sz[1]), float(sz[2]))
		var band: Array = radius if not radius.is_empty() else piece.get("radius", [8.0, 15.0])
		var foot := Vector2(size.x, size.z).length() * 0.5
		for attempt in int(c.get("attempts", 60)):
			var a := rng.range_f(0.0, TAU)
			var pos := center + Vector2(cos(a), sin(a)) * rng.range_f(float(band[0]), float(band[1]))
			var yaw := rng.range_f(0.0, PI)
			var ok := pos.length() - foot >= clear_m
			for o: Dictionary in out:
				var of := Vector2((o["size"] as Vector3).x, (o["size"] as Vector3).z).length() * 0.5
				if pos.distance_to(o["pos"]) < foot + of + passage:
					ok = false
					break
			for p: Vector2 in avoid:
				if ok and pos.distance_to(p) < foot + avoid_m:
					ok = false
			if ok and is_free.call(pos, size, yaw):
				out.append({"model": str(piece.get("model", "")), "size": size, "pos": pos, "yaw": yaw})
				break
	return out


## Places des petits morceaux : [{model, pos: Vector3, yaw, scale, tilt}] sur les surfaces hautes au-delà de `edge_m`.
## `top_at(pos2d)` rend le point de la surface la plus haute (Vector3) ou null. Accepte une surface basse en dernier
## recours (plus de la moitié des essais ratés), pour que les morceaux restent visibles hors de l'aire de jeu.
static func plan_decor(seed_value: int, c: Dictionary, top_at: Callable, edge_m: float) -> Array:
	var rng := GameRng.new(seed_value ^ 0x5EED)
	var d: Dictionary = c.get("decor", {})
	var count := rng.int_range(int(d.get("count_min", 6)), int(d.get("count_max", 8)))
	var models: Array = d.get("models", ["scrap_claw"])
	var reach: Array = d.get("beyond_edge_m", [1.0, 12.0])
	var min_h := float(d.get("min_height_m", 1.4))
	var spacing := float(d.get("spacing_m", 5.0))
	var tries := maxi(int(d.get("attempts_per_sector", 24)), 2)
	var turn := rng.range_f(0.0, TAU)
	var out: Array = []
	# Un morceau par secteur angulaire (`count` secteurs égaux) : ils entourent l'arène au lieu de se grouper
	for sector in count:
		for attempt in tries:
			var a := turn + TAU * (float(sector) + rng.range_f(0.1, 0.9)) / float(count)
			var r := edge_m + rng.range_f(float(reach[0]), float(reach[1]))
			# Aire de jeu carrée : la distance se compte au bord du carré (sinon, en diagonale, un morceau tomberait dedans)
			var dir := Vector2(cos(a), sin(a))
			var p2 := dir * r / maxf(absf(dir.x), absf(dir.y))
			var model := str(models[rng.int_range(0, models.size() - 1)])
			var yaw := rng.range_f(0.0, TAU)
			var sc_band: Array = d.get("scale", [0.5, 0.75])
			var sc := rng.range_f(float(sc_band[0]), float(sc_band[1]))
			var tilt := rng.range_f(-0.25, 0.25)
			var hit: Variant = top_at.call(p2)
			if not (hit is Vector3):
				continue
			if (hit as Vector3).y < min_h and attempt < tries / 2:
				continue
			var near := false
			for o: Dictionary in out:
				if Vector2((o["pos"] as Vector3).x, (o["pos"] as Vector3).z).distance_to(p2) < spacing:
					near = true
					break
			if not near:
				out.append({"model": model, "pos": hit, "yaw": yaw, "scale": sc, "tilt": tilt})
				break
	return out


## Places des débris au sol de l'aire de jeu : [{model, pos: Vector2, yaw, scale}], un par secteur angulaire, entre
## `floor > radius` m du centre (jamais sous `clear_m`) ; `is_free(pos, size, yaw)` comme pour les gros ; à plus de
## `floor > spacing_m` des autres et de `avoid` (places des gros). Même graine ⇒ mêmes places. Pur.
static func plan_floor(seed_value: int, c: Dictionary, is_free: Callable, avoid: Array = [], clear_m := 0.0) -> Array:
	var rng := GameRng.new(seed_value ^ 0xF1002)
	var f: Dictionary = c.get("floor", {})
	if f.is_empty():
		return []
	var count := rng.int_range(int(f.get("count_min", 6)), int(f.get("count_max", 8)))
	var models: Array = f.get("models", ["scrap_claw"])
	var band: Array = f.get("radius", [13.0, 22.0])
	var spacing := float(f.get("spacing_m", 4.0))
	var foot := float(f.get("footprint_m", 1.0))
	var tries := maxi(int(f.get("attempts_per_sector", 20)), 1)
	var turn := rng.range_f(0.0, TAU)
	var out: Array = []
	for sector in count:
		for attempt in tries:
			var a := turn + TAU * (float(sector) + rng.range_f(0.1, 0.9)) / float(count)
			var pos := Vector2(cos(a), sin(a)) * rng.range_f(maxf(float(band[0]), clear_m + foot), float(band[1]))
			var yaw := rng.range_f(0.0, TAU)
			var sc_band: Array = f.get("scale", [0.4, 0.55])
			var sc := rng.range_f(float(sc_band[0]), float(sc_band[1]))
			var model := str(models[rng.int_range(0, models.size() - 1)])
			var ok := true
			for o: Dictionary in out:
				if pos.distance_to(o["pos"]) < spacing:
					ok = false
					break
			for p: Vector2 in avoid:
				if ok and pos.distance_to(p) < spacing:
					ok = false
			if ok and is_free.call(pos, Vector3(foot, 0.5, foot), yaw):
				out.append({"model": model, "pos": pos, "yaw": yaw, "scale": sc})
				break
	# Un secteur sans place libre (décor, épaves) ne doit pas faire tomber le compte sous `count`. Rattrapage
	# n'importe où dans l'anneau, avec le même espacement, borné en essais.
	var spare := tries * count
	while out.size() < count and spare > 0:
		spare -= 1
		var a2 := rng.range_f(0.0, TAU)
		var pos2 := Vector2(cos(a2), sin(a2)) * rng.range_f(maxf(float(band[0]), clear_m + foot), float(band[1]))
		var yaw2 := rng.range_f(0.0, TAU)
		var sc_band2: Array = f.get("scale", [0.4, 0.55])
		var sc2 := rng.range_f(float(sc_band2[0]), float(sc_band2[1]))
		var model2 := str(models[rng.int_range(0, models.size() - 1)])
		var ok2 := true
		for o: Dictionary in out:
			if pos2.distance_to(o["pos"]) < spacing:
				ok2 = false
				break
		for p: Vector2 in avoid:
			if ok2 and pos2.distance_to(p) < spacing:
				ok2 = false
		if ok2 and is_free.call(pos2, Vector3(foot, 0.5, foot), yaw2):
			out.append({"model": model2, "pos": pos2, "yaw": yaw2, "scale": sc2})
	return out


## Pose les morceaux (après la construction du décor et de ses collisions). `edge_m` : bord de l'aire de jeu.
func build(master_seed: int, scraps_cfg: Dictionary, edge_m: float) -> void:
	cfg = scraps_cfg.duplicate(true)
	if not cfg.has("arena_half_m"):
		cfg["arena_half_m"] = edge_m - 3.0   # retombée : jamais collée aux murs
	_seed = scraps_seed(master_seed)
	name = "RecyclerScraps"
	add_to_group(GROUP)
	var clear := float(cfg.get("center_clear_m", 0.0))
	var big_at: Array = []
	for p: Dictionary in plan_big(_seed, cfg, _is_free, Vector2.ZERO, [], [], 0.0, clear):
		_make_big(p, Vector3(p["pos"].x, _floor_y(p["pos"]), p["pos"].y))
		big_at.append(p["pos"])
	for p: Dictionary in plan_floor(_seed, cfg, _is_free, big_at, clear):
		var n := _make_visual(str(p["model"]))
		n.name = "Floor%d" % floor_bits.size()
		add_child(n)
		var at := Vector3(p["pos"].x, _floor_y(p["pos"]), p["pos"].y)
		n.transform = Transform3D(Basis(Vector3.UP, float(p["yaw"])).scaled(Vector3.ONE * float(p["scale"])), at)
		floor_bits.append(n)
		floor_spots.append(n.global_transform)
	for p: Dictionary in plan_decor(_seed, cfg, _top_at, edge_m):
		var n := _make_visual(str(p["model"]))
		n.name = "Decor%d" % decor.size()
		add_child(n)
		var basis := Basis(Vector3.UP, float(p["yaw"])) * Basis(Vector3.RIGHT, float(p["tilt"]))
		n.global_transform = Transform3D(basis.scaled(Vector3.ONE * float(p["scale"])), p["pos"])
		decor.append(n)
		decor_spots.append(n.global_transform)


## Collisions des gros morceaux (coupées pendant l'assemblage, le combat et leurs vols).
func set_solid(on: bool) -> void:
	for b in big:
		if is_instance_valid(b):
			b.collision_layer = 1 if on else 0


## Tous les morceaux (gros, débris au sol, puis ceux du décor), pour l'assemblage.
func all_pieces() -> Array[Node3D]:
	var out: Array[Node3D] = []
	for b in big:
		out.append(b)
	out.append_array(floor_bits)
	out.append_array(decor)
	return out


## À la mort du boss en `center` : les morceaux jaillissent de lui ; les gros retombent ailleurs (solides une fois
## posés), les petits regagnent leur place dans le décor. `heroes` : positions à éviter.
func scatter(center: Vector3, heroes: Array) -> void:
	_scatters += 1
	var local := global_transform.affine_inverse() * center
	var r: Array = cfg.get("scatter_radius", [6.0, 18.0])
	var avoid: Array = []
	for h: Vector3 in heroes:
		var lh := global_transform.affine_inverse() * h
		avoid.append(Vector2(lh.x, lh.z))
	var half := float(cfg.get("arena_half_m", 24.0))
	var free := func(pos: Vector2, size: Vector3, yaw: float) -> bool:
		return absf(pos.x) < half and absf(pos.y) < half and _is_free(pos, size, yaw)
	var spots := plan_big(_seed + 7919 * _scatters, cfg, free, Vector2(local.x, local.z), r, avoid,
			float(cfg.get("hero_clearance_m", 3.0)))
	var dur := float(cfg.get("scatter_flight_s", 1.2))
	for i in big.size():
		var b := big[i]
		if not is_instance_valid(b):
			continue
		var to := b.global_transform
		if i < spots.size():
			var p: Vector2 = spots[i]["pos"]
			to = Transform3D(Basis(Vector3.UP, float(spots[i]["yaw"])), global_transform * Vector3(p.x, _floor_y(p), p.y))
		b.visible = true
		b.global_transform = Transform3D(b.global_transform.basis, center + Vector3.UP * 2.0)
		fly(b, to, dur + 0.15 * i, float(cfg.get("scatter_apex_m", 6.0)), true)
	for i in decor.size():
		var n := decor[i]
		if not is_instance_valid(n):
			continue
		n.visible = true
		n.global_transform = Transform3D(n.global_transform.basis, center + Vector3.UP * 2.5)
		fly(n, decor_spots[i], dur * 1.4 + 0.1 * i, float(cfg.get("scatter_apex_m", 6.0)) * 1.6, false)
	for i in floor_bits.size():
		var n := floor_bits[i]
		if not is_instance_valid(n):
			continue
		n.visible = true
		n.global_transform = Transform3D(n.global_transform.basis, center + Vector3.UP * 2.2)
		fly(n, floor_spots[i], dur * 1.2 + 0.08 * i, float(cfg.get("scatter_apex_m", 6.0)), false)


## Branche la retombée sur la mort de `boss` (après `scatter_delay_s`, le temps que la dépouille éclate).
func attach_boss(boss: Node3D) -> void:
	if boss.has_meta(&"recycler_scraps_attached"):
		return
	boss.set_meta(&"recycler_scraps_attached", true)
	boss.connect("died", func(_b: Node3D) -> void:
		var at := boss.global_position if is_instance_valid(boss) else global_position
		if not is_inside_tree():
			return
		get_tree().create_timer(float(cfg.get("scatter_delay_s", 0.5)), false).timeout.connect(func() -> void:
			if is_inside_tree():
				var heroes: Array = []
				for h in get_tree().get_nodes_in_group("player"):
					if h is Node3D:
						heroes.append((h as Node3D).global_position)
				scatter(at, heroes)))


## Vol en arc de `node` jusqu'à `to` en `dur` s, en tournant ; `land_fx` : poussière, son et secousse au contact, puis
## le gros morceau redevient solide.
func fly(node: Node3D, to: Transform3D, dur: float, apex_m: float, land_fx: bool) -> void:
	for f in _flights:
		if f["node"] == node:
			_flights.erase(f)
			break
	_flights.append({"node": node, "from": node.global_transform, "to": to, "t": 0.0, "dur": maxf(dur, 0.05),
		"apex": apex_m, "fx": land_fx, "spin": 1.0 + float(_flights.size() % 3)})


## Arc de `from` à `to` (hauteur `apex_m` au-dessus du plus haut des deux à mi-course), u de 0 à 1. Pur.
static func arc(from: Vector3, to: Vector3, apex_m: float, u: float) -> Vector3:
	var k := clampf(u, 0.0, 1.0)
	var p := from.lerp(to, k)
	p.y += 4.0 * apex_m * k * (1.0 - k)
	return p


## Vrai tant qu'un morceau vole.
func flying() -> bool:
	return not _flights.is_empty()


func _process(delta: float) -> void:
	var done: Array[Dictionary] = []
	for f in _flights:
		var node: Node3D = f["node"]
		if not is_instance_valid(node):
			done.append(f)
			continue
		f["t"] = float(f["t"]) + delta
		var u := clampf(float(f["t"]) / float(f["dur"]), 0.0, 1.0)
		var from: Transform3D = f["from"]
		var to: Transform3D = f["to"]
		var q := Quaternion(from.basis.orthonormalized()).slerp(Quaternion(to.basis.orthonormalized()), u)
		var spin := Basis(Vector3.RIGHT.rotated(Vector3.UP, float(f["spin"])), TAU * float(f["spin"]) * (1.0 - u) * u * 2.0)
		var sc := from.basis.get_scale().lerp(to.basis.get_scale(), u)
		node.global_transform = Transform3D((spin * Basis(q)).scaled(sc), arc(from.origin, to.origin, float(f["apex"]), u))
		if u >= 1.0:
			node.global_transform = to
			done.append(f)
			if bool(f["fx"]):
				_landed(node)
	for f in done:
		_flights.erase(f)


func _landed(node: Node3D) -> void:
	if node is StaticBody3D:
		(node as StaticBody3D).collision_layer = 1
	var at := node.global_position
	Audio.play(str(cfg.get("land_sound", "porte_chute")), at)
	FxBursts.emit(get_parent(), FxBursts.SMOKE, at + Vector3.UP * 0.2, Vector3.UP, Color(str(cfg.get("dust_color",
			"#6E655B"))), int(cfg.get("land_dust", 8)), 1.2, 1.8, 1.4)
	FxBursts.emit(get_parent(), FxBursts.SPARKS, at + Vector3.UP * 0.5, Vector3.UP, Color(str(cfg.get("spark_color",
			"#FFB347"))), int(cfg.get("land_sparks", 10)), 6.0, 0.6, 0.5)
	var fb := get_node_or_null(^"/root/Feedback")
	if fb != null:
		var hero: Node3D = fb.call("local_hero")
		var near := hero != null and is_instance_valid(hero) and hero.global_position.distance_to(at) < 14.0
		fb.call("shake", float(cfg.get("land_shake", 0.3)) * (1.0 if near else 0.4))


## `at` : place dans le repère de ce nœud. Le corps est posé AVANT d'entrer dans l'arbre : ajouté à l'origine puis
## déplacé, il repousserait le héros qui s'y tient (Jolt le désincruste au pas suivant).
func _make_big(p: Dictionary, at: Vector3) -> StaticBody3D:
	var body := StaticBody3D.new()
	body.name = "Scrap%d" % big.size()
	body.collision_layer = 1
	body.collision_mask = 0
	body.set_meta(&"recycler_scrap", str(p["model"]))
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	var size: Vector3 = p["size"]
	box.size = size
	shape.shape = box
	shape.position = Vector3(0.0, size.y * 0.5, 0.0)
	body.add_child(shape)
	body.add_child(_make_visual(str(p["model"])))
	body.transform = Transform3D(Basis(Vector3.UP, float(p["yaw"])), at)
	add_child(body)
	big.append(body)
	return body


## Maillage d'un morceau (`assets/models/bosses/props/bos_prop_<model>.glb`) ; repli : boîte acier si le fichier manque.
func _make_visual(model: String) -> Node3D:
	var path := "res://assets/models/bosses/props/bos_prop_%s.glb" % model
	# Le fichier peut exister sans être importé (cache `.godot` en retard) : `load` rend alors null, on prend le repli
	var scene: PackedScene = load(path) as PackedScene if ResourceLoader.exists(path) else null
	if scene != null:
		var n := scene.instantiate() as Node3D
		n.name = "Visual"
		return n
	var mi := MeshInstance3D.new()
	var bm := BoxMesh.new()
	bm.size = Vector3(1.6, 0.8, 1.0)
	mi.mesh = bm
	mi.position.y = 0.4
	mi.name = "Visual"
	return mi


## Emprise libre (aucun décor solide dans la boîte élargie du passage) et sol plat au niveau de la cour.
func _is_free(pos: Vector2, size: Vector3, yaw: float) -> bool:
	if not is_inside_tree():
		return true
	var space := get_world_3d().direct_space_state
	var pad := float(cfg.get("passage_m", 3.0)) * 0.5
	var q := PhysicsShapeQueryParameters3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(size.x + pad * 2.0, 2.0, size.z + pad * 2.0)
	q.shape = box
	q.collision_mask = 1
	q.transform = global_transform * Transform3D(Basis(Vector3.UP, yaw), Vector3(pos.x, 1.15, pos.y))
	for hit: Dictionary in space.intersect_shape(q, 4):
		if not (big as Array).has(hit.get("collider")):
			return false
	var tol := float(cfg.get("ground_tolerance_m", 0.15))
	var b := Basis(Vector3.UP, yaw)
	for c: Vector3 in [Vector3.ZERO, Vector3(size.x, 0, size.z) * 0.5, Vector3(-size.x, 0, size.z) * 0.5,
			Vector3(size.x, 0, -size.z) * 0.5, Vector3(-size.x, 0, -size.z) * 0.5]:
		var at := global_transform * (Vector3(pos.x, 0.0, pos.y) + b * c)
		var hit := space.intersect_ray(PhysicsRayQueryParameters3D.create(at + Vector3.UP * 0.6, at + Vector3.DOWN * 2.0, 1))
		if hit.is_empty():
			return false
		if absf((hit["position"] as Vector3).y - global_position.y) > tol or (hit["normal"] as Vector3).y < 0.98:
			return false
	return true


func _floor_y(pos: Vector2) -> float:
	if not is_inside_tree():
		return 0.0
	var at := global_transform * Vector3(pos.x, 0.0, pos.y)
	var hit := get_world_3d().direct_space_state.intersect_ray(
			PhysicsRayQueryParameters3D.create(at + Vector3.UP * 0.6, at + Vector3.DOWN * 2.0, 1))
	return 0.0 if hit.is_empty() else (hit["position"] as Vector3).y - global_position.y


func _top_at(pos: Vector2) -> Variant:
	if not is_inside_tree():
		return null
	var at := global_transform * Vector3(pos.x, 0.0, pos.y)
	var hit := get_world_3d().direct_space_state.intersect_ray(
			PhysicsRayQueryParameters3D.create(at + Vector3.UP * float(cfg.get("decor_probe_m", 40.0)), at + Vector3.DOWN * 4.0,
				0x7FFFFFFF & ~(BossRagdoll.RAGDOLL_LAYER | BossRagdoll.CROWD_LAYER)))   # une dépouille en pantin n'est pas du décor
	if hit.is_empty() or (hit["normal"] as Vector3).y < 0.85:
		return null
	return hit["position"]
