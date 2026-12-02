extends GdUnitTestSuite
## Intégration de l'impact commun (2026-11-26) : un coup de héros fait reculer le corps visuel de l'ennemi dans le
## sens du coup (avec un petit sursaut) puis le remet en place ; la position simulée n'est pas touchée par cet effet (ADR-0005).

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")

var arena: Node
var player: Node3D


func before_test() -> void:
	Rng.authority_override = -1
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	player = get_tree().get_first_node_in_group("player") as Node3D
	(arena.get_node("WaveManager") as Node).set_physics_process(false)


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func test_hero_hit_moves_the_body_back_then_restores_it() -> void:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	arena.add_child(e)
	e.global_position = player.global_position + Vector3(0, 0, -3.0)
	await get_tree().physics_frame
	e.set_physics_process(false)   # IA figée : seul l'effet visuel bouge
	var body := e.get("body") as Node3D
	var sim_before := e.global_position
	var seen: Array = []
	var on_hit := func(packet: RefCounted, target: Object) -> void:
		if target == e:
			seen.append(packet)
	Combat.events().damage_taken.connect(on_hit)
	Combat.hit(e, 5.0, player.global_position, 0.0, {"source": player, "team": "hero"})
	Combat.events().damage_taken.disconnect(on_hit)
	# Diagnostic (CI du 2026-12-02 : recul absent sur la CI seulement) : dire quelle condition de `_hit_recoil` bloque
	var sig: Signal = Combat.events().damage_taken
	var why := "paquet reçu : %d, Feedback branché %s, écouteurs %d, Feedback dans l'arbre %s" % [seen.size(),
		sig.is_connected(Feedback._on_damage_taken), sig.get_connections().size(), Feedback.is_inside_tree()]
	for conn in sig.get_connections():
		var cb: Callable = conn["callable"]
		why += "\n  écouteur : %s.%s" % [cb.get_object(), cb.get_method()]
	if not seen.is_empty():
		var pk: RefCounted = seen[0]
		why += ", dégâts finaux %s, équipe %s, doux %s, origine %s, cible %s, dans l'arbre %s, corps %s, réglage recul %s" % [
			pk.get("final_damage"), pk.get("team"), pk.get("soft"), pk.get("origin"), e.global_position,
			e.is_inside_tree(), e.get("body") != null,
			not (((Feedback.cfg.get("hit_common", {}) as Dictionary).get("recoil", {})) as Dictionary).is_empty()]
	assert_bool(e.has_meta(&"hit_recoil_tween")).override_failure_message("Pas de recul : " + why).is_true()
	if not e.has_meta(&"hit_recoil_tween"):
		return
	# Avance du tween à la main : les images d'un test sans écran sont trop longues pour voir le pic
	var tw: Tween = e.get_meta(&"hit_recoil_tween")
	tw.pause()
	tw.custom_step(0.04)
	var off := body.position
	assert_float(off.length()).is_greater(0.02)
	# Recul vers l'arrière de la cible (à l'opposé du héros), à plat
	var away := (e.global_position - player.global_position)
	away.y = 0.0
	var flat := e.global_basis * off
	assert_float(flat.y).is_greater_equal(0.0)   # sursaut vers le haut seulement (`lift`)
	flat.y = 0.0
	assert_float(flat.normalized().dot(away.normalized())).is_greater(0.9)
	assert_vector(e.global_position).is_equal_approx(sim_before, Vector3.ONE * 0.001)
	tw.custom_step(0.3)
	assert_float(body.position.length()).is_less(0.005)


func test_soft_damage_does_not_recoil() -> void:
	var e := (load("res://src/gameplay/enemies/enemy.tscn") as PackedScene).instantiate() as Node3D
	e.set("health_multiplier", 50.0)
	arena.add_child(e)
	e.global_position = player.global_position + Vector3(0, 0, -3.0)
	await get_tree().physics_frame
	e.set_physics_process(false)
	Combat.hit(e, 5.0, player.global_position, 0.0, {"source": player, "team": "hero", "soft": true})
	await get_tree().create_timer(0.05).timeout
	assert_float((e.get("body") as Node3D).position.length()).is_less(0.001)
