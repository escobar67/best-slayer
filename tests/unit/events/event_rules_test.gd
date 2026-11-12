extends GdUnitTestSuite
## Règles pures des événements aléatoires (GDD Événements aléatoires : R1, F2, CA-01, CA-05).

const EventRules := preload("res://src/gameplay/events/event_rules.gd")
const GameRng := preload("res://src/core/game_rng.gd")

const ALTAR := {"sacrifice_base": 0.10, "sacrifice_max": 0.30, "health_floor": 0.5}
const CFG := {
	"modes": ["complete", "tranche"],
	"windows_after_waves": [3, 6, 9],
	"events": {
		"autel_pacte": {"kind": "altar", "weight": 10, "min_wave": 3},
		"anomalie_rage": {"kind": "anomaly", "weight": 6, "min_wave": 6},
		"jamais": {"kind": "anomaly", "weight": 0, "min_wave": 0},
	},
}


func test_windows_open_only_after_listed_waves_and_in_listed_modes() -> void:
	assert_bool(EventRules.is_window(3, CFG, "complete")).is_true()
	assert_bool(EventRules.is_window(6, CFG, "tranche")).is_true()
	assert_bool(EventRules.is_window(4, CFG, "complete")).is_false()
	assert_bool(EventRules.is_window(3, CFG, "entrainement")).is_false()


func test_pool_respects_min_wave_and_skips_zero_weight() -> void:
	var at_3 := EventRules.pool(CFG, 3).map(func(e: Dictionary) -> String: return e["id"])
	var at_6 := EventRules.pool(CFG, 6).map(func(e: Dictionary) -> String: return e["id"])
	assert_array(at_3).contains_exactly(["autel_pacte"])
	assert_array(at_6).contains_exactly(["anomalie_rage", "autel_pacte"])


## CA-01 : même graine ⇒ même suite d'événements.
func test_same_seed_draws_same_events() -> void:
	var a := GameRng.new(424242)
	var b := GameRng.new(424242)
	for i in 12:
		assert_str(EventRules.draw(CFG, 9, b)).is_equal(EventRules.draw(CFG, 9, a))


func test_draw_returns_empty_when_nothing_is_unlocked() -> void:
	assert_str(EventRules.draw(CFG, 1, GameRng.new(1))).is_empty()


## F2 : 10 % × (1 + pactes déjà faits), plafonné à 30 %.
func test_pact_cost_grows_and_is_capped() -> void:
	assert_float(EventRules.pact_cost(0, ALTAR)).is_equal_approx(0.10, 0.0001)
	assert_float(EventRules.pact_cost(1, ALTAR)).is_equal_approx(0.20, 0.0001)
	assert_float(EventRules.pact_cost(2, ALTAR)).is_equal_approx(0.30, 0.0001)
	assert_float(EventRules.pact_cost(5, ALTAR)).is_equal_approx(0.30, 0.0001)


## CA-05 : refus sous le plancher de 50 % des PV max (0,9 × 0,8 × 0,7 = 0,504 passe ; le 4e pacte non).
func test_pact_refused_under_health_floor() -> void:
	assert_bool(EventRules.pact_allowed(EventRules.kept_after(0, ALTAR), EventRules.pact_cost(0, ALTAR), ALTAR)).is_true()
	assert_bool(EventRules.pact_allowed(EventRules.kept_after(2, ALTAR), EventRules.pact_cost(2, ALTAR), ALTAR)).is_true()
	assert_bool(EventRules.pact_allowed(EventRules.kept_after(3, ALTAR), EventRules.pact_cost(3, ALTAR), ALTAR)).is_false()
	assert_float(EventRules.kept_after(3, ALTAR)).is_equal_approx(0.504, 0.0001)


func test_sources_are_namespaced_per_event_and_per_pact() -> void:
	assert_str(EventRules.source("anomalie_rage")).is_equal("event:anomalie_rage")
	assert_str(EventRules.source("autel_pacte", 2)).is_equal("event:autel_pacte:2")


# --- Marchand Louche (F1, R6, CA-03) -------------------------------------------------------------

const MERCHANT := {
	"discount_min": 0.3, "discount_max": 0.6, "curse_chance": 0.25,
	"base_price": {"commun": 30, "epique": 110},
	"curses": [{"id": "fragile", "label": "−20 PV max", "weight": 1, "stats": {"max_health_add": -20}}],
	"pitches": ["Pas une égratignure. Juré."],
}
const BLADE := {"id": "lame", "name": "Lame", "rarity": "epique", "stats": {"damage_mult": 0.2, "max_health_add": 10}}


## F1 : prix = prix de base de la rareté × (1 − remise).
func test_merchant_price_applies_discount_to_rarity_base() -> void:
	assert_int(EventRules.merchant_price("epique", 0.3, MERCHANT)).is_equal(77)
	assert_int(EventRules.merchant_price("epique", 0.6, MERCHANT)).is_equal(44)
	assert_int(EventRules.merchant_price("commun", 0.5, MERCHANT)).is_equal(15)
	assert_int(EventRules.merchant_price("inconnue", 0.5, MERCHANT)).is_equal(1)


## R6 : la malédiction s'ajoute aux stats de l'objet (même source item:<id>) et porte son libellé ; l'original est intact.
func test_cursed_item_carries_the_drawback_in_its_stats_and_label() -> void:
	var out := EventRules.cursed(BLADE, MERCHANT["curses"][0])
	assert_float(float(out["stats"]["max_health_add"])).is_equal(-10.0)
	assert_float(float(out["stats"]["damage_mult"])).is_equal(0.2)
	assert_str(str(out["curse"])).is_equal("−20 PV max")
	assert_float(float(BLADE["stats"]["max_health_add"])).is_equal(10.0)


## Remises dans la fourchette, prix cohérents, environ un objet maudit sur quatre, même graine ⇒ même étal.
func test_merchant_stock_respects_ranges_and_is_seeded() -> void:
	var items: Array = []
	for i in 400:
		items.append(BLADE)
	var stock := EventRules.merchant_stock(items, MERCHANT, GameRng.new(99))
	var again := EventRules.merchant_stock(items, MERCHANT, GameRng.new(99))
	var cursed_count := 0
	for i in stock.size():
		var entry: Dictionary = stock[i]
		assert_float(float(entry["discount"])).is_between(0.3, 0.6)
		assert_int(int(entry["price"])).is_equal(EventRules.merchant_price("epique", float(entry["discount"]), MERCHANT))
		assert_bool(bool(entry["cursed"])).is_equal(str(entry["curse"]) != "")
		assert_int(int(again[i]["price"])).is_equal(int(entry["price"]))
		assert_bool(bool(again[i]["cursed"])).is_equal(bool(entry["cursed"]))
		if entry["cursed"]:
			cursed_count += 1
	assert_int(cursed_count).is_between(70, 130)



## Pactes sans limite de nombre : le plancher se juge sur les PV max actuels, face aux PV max de base du héros.
func test_pact_floor_follows_current_max_health() -> void:
	# 3 pactes sur 100 PV : 50,4 PV max ; un 4e pacte (30 %) descendrait à 35,3 < 50
	assert_bool(EventRules.pact_allowed_hp(50.4, 100.0, 0.30, ALTAR)).is_false()
	# des PV max regagnés en cours de partie rouvrent l'autel
	assert_bool(EventRules.pact_allowed_hp(90.4, 100.0, 0.30, ALTAR)).is_true()
	assert_bool(EventRules.pact_allowed_hp(100.0, 100.0, 0.10, ALTAR)).is_true()
