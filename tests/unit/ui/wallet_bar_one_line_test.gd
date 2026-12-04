extends GdUnitTestSuite
## Audit p60 : la bourse de l'écran du Forgeron reste sur une ligne, même avec des montants larges dans toutes
## les monnaies (capture de référence enchantement-2026-12-03/choix-1920x1080.png : quatrième ressource à la ligne).

const WalletBar := preload("res://src/ui/wallet_bar.gd")
const GameData := preload("res://src/core/game_data.gd")
const ForgeShop := preload("res://src/ui/forge_shop.gd")
## Ligne des onglets du Forgeron : plateau (PLATE_WIDTH) moins ses marges ; à gauche, deux onglets de 300 px et leur écart.
const ROW_WIDTH := ForgeShop.PLATE_WIDTH - 2.0 * ForgeShop.PLATE_PAD
const TABS_WIDTH := 300.0 * 2.0 + 16.0


class FakeWallet extends RefCounted:
	var _amounts: Dictionary
	func _init(amounts: Dictionary) -> void:
		_amounts = amounts
	func amounts() -> Dictionary:
		return _amounts


class FakeServer extends Node:
	signal wallet_changed(slot: int)
	signal resource_gained(slot: int, gains: Dictionary, overflow_xp: int)
	var held: Dictionary
	func wallet(_slot: int) -> RefCounted:
		return FakeWallet.new(held)


## Montants les plus larges possibles : chaque ressource à son plafond (currencies.json, `cap` : 9999 or, 99 le reste).
func _large_amounts() -> Dictionary:
	var cfg: Dictionary = GameData.get_domain("currencies")
	var amounts := {}
	for id: String in (cfg["order"] as Array):
		amounts[id] = int(cfg["resources"][id]["cap"])
	return amounts


func _forge_bar(server: Node) -> Control:
	# Réglages de l'en-tête du Forgeron (forge_shop.gd, _build_header)
	var bar := WalletBar.new()
	bar.server = server
	bar.slot = 1
	bar.count_font_size = 28
	bar.icon_size = Vector2(40, 44)
	bar.set("per_row", 0)
	return bar


func test_forge_wallet_stays_on_one_line_with_large_amounts() -> void:
	# Arrange : ligne des onglets du Forgeron, onglets à gauche, bourse à droite
	var server := auto_free(FakeServer.new()) as FakeServer
	server.held = _large_amounts()
	add_child(server)
	var header := auto_free(HBoxContainer.new()) as HBoxContainer
	header.add_theme_constant_override("separation", 16)
	header.size = Vector2(ROW_WIDTH, 0)
	var left := Control.new()
	left.custom_minimum_size.x = TABS_WIDTH
	left.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	header.add_child(left)
	var bar := _forge_bar(server)
	header.add_child(bar)
	# Act
	add_child(header)
	await await_idle_frame()
	await await_idle_frame()
	# Assert : toutes les ressources sont visibles, sur une ligne (hauteur d'une icône), nombres entiers
	var shown := 0
	for id: String in server.held:
		var count := bar.call("count_label", id) as Label
		assert_str(count.text).is_equal(str(server.held[id]))
		if count.visible:
			shown += 1
			assert_float(count.size.x).is_greater_equal(count.get_minimum_size().x)
	assert_int(shown).is_equal(server.held.size())
	assert_float(bar.get_combined_minimum_size().y).is_less_equal(44.0 + 2.0)
	assert_float(bar.size.y).is_less_equal(44.0 + 2.0)
	# … et la ligne tient dans le plateau sans l'élargir
	assert_float(header.get_combined_minimum_size().x).is_less_equal(ROW_WIDTH)
