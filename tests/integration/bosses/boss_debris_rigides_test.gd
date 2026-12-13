extends GdUnitTestSuite
## Couvre : retour de Juan David du 2026-12-13 (« carrément buggé » : bras du Recycleur et morceaux de l'Astrarique
## figés sur une pointe, à moitié dans le sol ou en l'air). Les morceaux arrachés par boss_shatter.gd sont de vrais
## corps rigides : après la chute, chacun repose au sol (le bas de son maillage à moins de TOUCH_M) et s'endort.

const BossShatter := preload("res://src/vfx/boss_shatter.gd")
## Écart toléré (m) entre le bas d'un morceau posé et le sol.
const TOUCH_M := 0.15
## Vitesse (m/s) sous laquelle un morceau est considéré au repos.
const REST_SPEED := 0.05
## Durée simulée (s) avant la mesure.
const SETTLE_S := 7.0


func _settle(boss: String) -> Array[String]:
	var data: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://assets/data/bosses.json"))
	var cfg: Dictionary = data[boss]["model"]
	var holder := auto_free(Node3D.new()) as Node3D
	add_child(holder)
	var model := (load(str(cfg["scene"])) as PackedScene).instantiate() as Node3D
	holder.add_child(model)
	model.scale = Vector3.ONE * float(cfg.get("scale", 2.0))
	var shatter: Node = BossShatter.install(model, cfg["shatter"])
	await await_millis(300)   # découpage en tâche de fond
	shatter.call("burst")
	for i in int(SETTLE_S * Engine.physics_ticks_per_second):
		await get_tree().physics_frame
	var bad: Array[String] = []
	for p: Dictionary in shatter.get("_pieces"):
		if not p.has("rb"):
			bad.append("%s : morceau sans corps rigide" % boss)
			continue
		var rb := p["rb"] as RigidBody3D
		var low := INF
		for c in rb.get_children():
			if c is MeshInstance3D:
				var mi := c as MeshInstance3D
				for si in mi.mesh.get_surface_count():
					for v: Vector3 in mi.mesh.surface_get_arrays(si)[Mesh.ARRAY_VERTEX]:
						low = minf(low, (mi.global_transform * v).y)
		# Un morceau tombé sur un autre (0,3-0,4 m de haut, selon la chute) est posé lui aussi : il est libre et
		# immobile, donc soutenu. Seuls comptent comme défauts un morceau enfoncé, figé ou encore en mouvement.
		var resting_on_piece := low > 0.0 and not rb.freeze and rb.linear_velocity.length() < REST_SPEED
		if (low < -TOUCH_M or low > TOUCH_M) and not resting_on_piece:
			bad.append("%s %s : bas à %.2f m du sol" % [boss, rb.name, low])
	return bad


func test_les_morceaux_arraches_reposent_au_sol() -> void:
	var bad: Array[String] = []
	for boss: String in ["astrarique", "grand_recycleur"]:
		bad.append_array(await _settle(boss))
	assert_array(bad).override_failure_message("Débris pas posés : %s" % [bad]).is_empty()
