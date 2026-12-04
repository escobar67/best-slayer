extends GdUnitTestSuite
## Audit point 50 : le plafond de coups par lot (net.json > hits_per_batch_max) est partagé équitablement entre les
## frappeurs. Sous forte charge de l'hôte, les chiffres de dégâts d'un invité partent quand même ; le plafond global
## n'est jamais dépassé et la part inutilisée d'un frappeur revient aux autres.

const HostReplicator := preload("res://src/net/host_replicator.gd")
const EventBatch := preload("res://src/net/event_batch.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")

const CAP := 48

var target: Node


class Target extends Node:
	var slot := 1


func before_test() -> void:
	target = Target.new()
	target.add_to_group("player")


func after_test() -> void:
	target.free()


func _rep() -> RefCounted:
	var rep := HostReplicator.new()
	rep.set("max_hits", CAP)
	return rep


func _hit(rep: RefCounted, attacker: int, amount: int) -> void:
	var p := DamagePacket.new()
	p.attacker_slot = attacker
	p.final_damage = amount
	p.team = "hero"
	rep.call("_on_damage_taken", p, target)


func _by_attacker(bytes: PackedByteArray) -> Dictionary:
	var out := {}
	for h: Dictionary in EventBatch.unpack_hits(bytes):
		var a := EventBatch.attacker_of(int(h["flags"]))
		out[a] = int(out.get(a, 0)) + 1
	return out


func test_guest_hits_are_sent_when_the_host_hits_a_lot_in_one_tick() -> void:
	# Arrange
	var rep := _rep()
	# Act : 100 coups de l'hôte puis 5 de l'invité dans le même lot
	for i in 100:
		_hit(rep, 1, 10 + i)
	for i in 5:
		_hit(rep, 2, 500 + i)
	var counts := _by_attacker(rep.call("drain_hit_batch"))
	# Assert
	assert_int(int(counts.get(2, 0))).is_equal(5)
	assert_int(int(counts.get(1, 0))).is_equal(CAP - 5)
	assert_int(int(rep.get("dropped_hits"))).is_equal(100 - (CAP - 5))


func test_cap_is_shared_equally_when_every_striker_saturates_it() -> void:
	# Arrange
	var rep := _rep()
	# Act : 3 frappeurs dépassent chacun le plafond (0 : ennemis et pièges)
	for slot in [0, 1, 2]:
		for i in 60:
			_hit(rep, slot, 1)
	var counts := _by_attacker(rep.call("drain_hit_batch"))
	# Assert
	assert_int(int(counts[0]) + int(counts[1]) + int(counts[2])).is_equal(CAP)
	for slot in [0, 1, 2]:
		assert_int(int(counts[slot])).is_equal(CAP / 3)


func test_under_the_cap_every_hit_is_sent_and_the_batch_is_emptied() -> void:
	# Arrange
	var rep := _rep()
	for i in 10:
		_hit(rep, 1, 7)
	_hit(rep, 3, 9)
	# Act
	var first: PackedByteArray = rep.call("drain_hit_batch")
	var second: PackedByteArray = rep.call("drain_hit_batch")
	# Assert
	assert_int(first.size()).is_equal(11 * EventBatch.HIT_BYTES)
	assert_int(second.size()).is_equal(0)
	assert_int(int(rep.get("dropped_hits"))).is_equal(0)
