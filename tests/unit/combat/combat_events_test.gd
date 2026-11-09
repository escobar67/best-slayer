extends GdUnitTestSuite
## Story combat-004 : événements de combat, une fois par coup ; base nulle = aucun événement (CA-01).

const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rng := preload("res://src/core/rng.gd")


class Dummy:
	extends RefCounted
	var hp := 30
	func combat_profile() -> Dictionary:
		return {"armor": 0.0, "resist": {}, "invulnerable": false, "dead": hp <= 0, "team": "enemy"}
	func on_damage(final: int, _p: RefCounted) -> void:
		hp -= final


var counts := {}


func _count(name: String) -> Callable:
	return func(_a = null, _b = null) -> void: counts[name] = int(counts.get(name, 0)) + 1


func before_test() -> void:
	Rng.authority_override = 1
	counts = {}
	var ev := Combat.events()
	for sig in ["hit_landed", "damage_taken", "crit", "killed"]:
		ev.connect(sig, _count(sig))


func after_test() -> void:
	Rng.authority_override = -1
	var ev := Combat.events()
	for sig in ["hit_landed", "damage_taken", "crit", "killed"]:
		for c in ev.get_signal_connection_list(sig):
			ev.disconnect(sig, c["callable"])


func test_one_event_set_per_hit_and_single_kill() -> void:
	var d := Dummy.new()
	Combat.hit(d, 20.0, Vector3.ZERO, 0.0, {"team": "hero", "is_crit": true})
	assert_int(counts.get("hit_landed", 0)).is_equal(1)
	assert_int(counts.get("damage_taken", 0)).is_equal(1)
	assert_int(counts.get("crit", 0)).is_equal(1)
	assert_int(counts.get("killed", 0)).is_equal(1)   # 40 dégâts (critique ×2) ≥ 30 PV
	Combat.hit(d, 20.0, Vector3.ZERO, 0.0, {"team": "hero"})  # cible morte : ignorée
	assert_int(counts.get("hit_landed", 0)).is_equal(1)
	assert_int(counts.get("killed", 0)).is_equal(1)


func test_zero_base_emits_nothing() -> void:
	Combat.hit(Dummy.new(), 0.0, Vector3.ZERO, 0.0, {"team": "hero"})
	assert_dict(counts).is_empty()
