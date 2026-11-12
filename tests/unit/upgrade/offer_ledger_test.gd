# Registre des offres côté serveur (GDD Écran d'amélioration R6, R10 ; story ecran-d-amelioration-002).
extends GdUnitTestSuite

const Ledger := preload("res://src/gameplay/items/offer_ledger.gd")

const ITEMS := [{"id": "a"}, {"id": "b"}, {"id": "c"}]


func test_choice_sent_twice_is_applied_once() -> void:
	var l := Ledger.new()
	var id := l.register(1, ITEMS)
	var first := l.choose(1, id, 1)
	var second := l.choose(1, id, 1)
	assert_bool(first["ok"]).is_true()
	assert_str(str(first["item"]["id"])).is_equal("b")
	assert_bool(second["ok"]).is_false()
	assert_str(second["reason"]).is_equal("already_resolved")


func test_bad_index_and_wrong_slot_are_refused() -> void:
	var l := Ledger.new()
	var id := l.register(1, ITEMS.slice(0, 2))
	assert_str(l.choose(1, id, 2)["reason"]).is_equal("bad_index")
	assert_str(l.choose(2, id, 0)["reason"]).is_equal("wrong_slot")
	assert_str(l.choose(1, 99, 0)["reason"]).is_equal("unknown_offer")
	assert_bool(l.choose(1, id, 0)["ok"]).is_true()


func test_reroll_replaces_only_open_offers() -> void:
	var l := Ledger.new()
	var id := l.register(1, ITEMS)
	assert_bool(l.replace(1, id, [{"id": "z"}])).is_true()
	assert_array(l.items(id)).has_size(1)
	l.choose(1, id, 0)
	assert_bool(l.replace(1, id, ITEMS)).is_false()


func test_open_offers_and_cancel_all() -> void:
	var l := Ledger.new()
	var a := l.register(1, ITEMS)
	var b := l.register(1, ITEMS, true)
	l.register(2, ITEMS)
	assert_array(l.open_offers(1)).is_equal([a, b])
	assert_bool(l.is_boss(b)).is_true()
	l.cancel_all()
	assert_array(l.open_offers(1)).is_empty()
	assert_bool(l.choose(1, a, 0)["ok"]).is_false()
