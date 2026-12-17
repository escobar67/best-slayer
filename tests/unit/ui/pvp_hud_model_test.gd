extends GdUnitTestSuite
## HUD PvP du Débordement, lot 5 (Story PVP-LOT5 ; GDD multijoueur-pvp.md D5, D6) : file de messages par zone
## (priorités, durée, pas de chevauchement), coût du prochain envoi, part des dégâts au boss, curseur du menu,
## motifs de refus, réglages livrés (couleurs jamais réservées, tailles de texte au plancher).

const Feed := preload("res://src/ui/pvp/pvp_message_feed.gd")
const Model := preload("res://src/ui/pvp/pvp_hud_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")
const Overlay := preload("res://src/ui/pvp/pvp_overlay.gd")
const TopBar := preload("res://src/ui/pvp/pvp_top_bar.gd")
const SendsMenu := preload("res://src/ui/pvp/pvp_sends_menu.gd")
const Kit := preload("res://src/ui/pvp/pvp_forge_draw.gd")
const UiFonts := preload("res://src/core/ui_fonts.gd")
const Hud := preload("res://src/ui/debordement_hud.gd")

const CFG := {
	"fade_s": 0.5,
	"zones": {"alert": {"max_visible": 1, "max_pending": 2}, "breach": {"max_visible": 1, "max_pending": 1},
		"feed": {"max_visible": 3, "max_pending": 2}},
	"kinds": {
		"sudden": {"zone": "alert", "priority": 9, "seconds": 4.0},
		"overflow": {"zone": "alert", "priority": 8, "seconds": -1.0},
		"breach_open": {"zone": "breach", "priority": 5, "seconds": 3.0},
		"breach_warn": {"zone": "breach", "priority": 4, "seconds": 3.0},
		"send_in": {"zone": "feed", "priority": 4, "seconds": 3.0},
		"send_out": {"zone": "feed", "priority": 2, "seconds": 2.0},
	},
}
## Rose retiré de la palette (ancienne couleur adverse) : une couleur d'équipe ne doit plus s'en approcher.
const OLD_PINK := "#FF6FD8"
## Écart RVB minimal entre une couleur d'équipe et une couleur réservée (`feedback.json > colorblind > base`, or des
## récompenses `UiTheme.GOLD`). Le cuivre ambré de La Fonderie est à 0,21 de l'or et 0,27 du feu : la FORME (losange)
## porte l'équipe, pas la teinte.
const MIN_DISTANCE := 0.2


func _titles(lines: Array) -> Array:
	return lines.map(func(e: Dictionary) -> String: return str(e["title"]))


func test_each_kind_goes_to_its_own_zone() -> void:
	var feed := Feed.new(CFG)
	feed.push("breach_open", "brèche")
	feed.push("send_in", "envoi")
	feed.push("overflow", "déborde")
	assert_array(_titles(feed.lines("breach"))).contains_exactly(["brèche"])
	assert_array(_titles(feed.lines("feed"))).contains_exactly(["envoi"])
	assert_array(_titles(feed.lines("alert"))).contains_exactly(["déborde"])
	assert_dict(feed.push("inconnu", "x")).is_empty()


func test_one_line_at_a_time_in_a_zone_the_rest_waits() -> void:
	var feed := Feed.new(CFG)
	feed.push("breach_warn", "dans 10 s")
	feed.push("breach_warn", "encore")
	assert_int(feed.lines("breach").size()).is_equal(1)   # jamais deux messages l'un sur l'autre
	assert_int(feed.waiting("breach").size()).is_equal(1)
	feed.tick(3.1)
	assert_array(_titles(feed.lines("breach"))).contains_exactly(["encore"])
	feed.tick(3.1)
	assert_array(feed.lines("breach")).is_empty()


func test_higher_priority_takes_the_place() -> void:
	var feed := Feed.new(CFG)
	feed.push("breach_warn", "annonce")
	feed.push("breach_open", "ouverte")
	assert_array(_titles(feed.lines("breach"))).contains_exactly(["ouverte"])


func test_feed_stacks_three_lines_by_priority_and_drops_the_overflow() -> void:
	var feed := Feed.new(CFG)
	for i in 3:
		feed.push("send_out", "sortie %d" % i)
	feed.push("send_in", "reçu")
	assert_array(_titles(feed.lines("feed"))).contains_exactly(["reçu", "sortie 0", "sortie 1"])
	assert_int(feed.lines("feed").size()).is_equal(3)
	for i in 4:
		feed.push("send_out", "de trop %d" % i)
	assert_int(feed.waiting("feed").size()).is_equal(2)   # file bornée


func test_persistent_message_holds_until_removed_and_updates_in_place() -> void:
	var feed := Feed.new(CFG)
	feed.hold("overflow", "déborde", "2 de trop")
	feed.tick(60.0)
	feed.hold("overflow", "déborde", "5 de trop")
	assert_int(feed.lines("alert").size()).is_equal(1)
	assert_str(str(feed.lines("alert")[0]["sub"])).is_equal("5 de trop")
	feed.push("sudden", "mort subite")   # plus prioritaire : prend la place
	assert_array(_titles(feed.lines("alert"))).contains_exactly(["mort subite"])
	feed.remove_kind("overflow")
	feed.tick(4.1)
	assert_array(feed.lines("alert")).is_empty()


func test_fade_in_and_out() -> void:
	var feed := Feed.new(CFG)
	var e := feed.push("breach_open", "x")
	assert_float(feed.alpha_of(e)).is_equal(0.0)
	feed.tick(0.25)
	assert_float(feed.alpha_of(e)).is_equal_approx(0.5, 0.01)
	feed.tick(1.0)
	assert_float(feed.alpha_of(e)).is_equal(1.0)
	feed.tick(1.5)
	assert_float(feed.alpha_of(e)).is_equal_approx(0.5, 0.01)


func test_clock_and_next_cost() -> void:
	assert_str(Model.clock_text(725.4)).is_equal("12:05")
	assert_str(Model.clock_text(-3.0)).is_equal("0:00")
	var entries := [{"kind": "pack", "price": 7, "reason": "funds", "unlock_s": 90.0},
		{"kind": "gift", "price": 5, "reason": "", "unlock_s": 90.0},
		{"kind": "champion", "price": 20, "reason": "locked", "unlock_s": 180.0}]
	var next := Model.next_cost(entries, 100.0)
	assert_int(int(next["price"])).is_equal(5)
	assert_float(float(next["wait_s"])).is_equal(0.0)
	var locked := [{"kind": "pack", "price": 7, "reason": "locked", "unlock_s": 90.0},
		{"kind": "champion", "price": 20, "reason": "locked", "unlock_s": 180.0}]
	var soon := Model.next_cost(locked, 30.0)
	assert_str(str(soon["kind"])).is_equal("pack")
	assert_float(float(soon["wait_s"])).is_equal(60.0)
	assert_dict(Model.next_cost([], 0.0)).is_empty()


func test_boss_share_cursor_and_reasons() -> void:
	assert_float(Model.boss_share(0.0, 0.0)).is_equal(0.5)
	assert_float(Model.boss_share(300.0, 100.0)).is_equal(0.75)
	assert_int(Model.cycle(0, -1, 8)).is_equal(7)
	assert_int(Model.cycle(7, 1, 8)).is_equal(0)
	assert_int(Model.cycle(3, 1, 0)).is_equal(0)
	assert_str(Model.reason_key("")).is_equal("")
	assert_str(Model.reason_key("full")).is_equal("pvp.refuse.full")
	assert_str(Model.reason_tag_key("bizarre")).is_equal("pvp.tag.unknown")
	assert_float(Model.reason_wait({"reason": "locked", "unlock_s": 180.0}, 100.0)).is_equal(80.0)
	assert_float(Model.reason_wait({"reason": "cooldown", "cooldown_left": 4.0}, 100.0)).is_equal(4.0)
	assert_float(Model.reason_wait({"reason": "funds"}, 100.0)).is_equal(0.0)


func test_shipped_settings_keep_text_floor_and_unreserved_team_colours() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	assert_bool(cfg.is_empty()).is_false()
	var sizes: Array = []
	_collect_px(cfg, sizes)
	for px: int in sizes:
		assert_int(px).is_greater_equal(UiTheme.TEXT_SECONDARY_MIN)
	var kinds: Dictionary = (cfg["messages"] as Dictionary)["kinds"]
	var zones: Dictionary = (cfg["messages"] as Dictionary)["zones"]
	for kind: String in kinds:
		assert_bool(zones.has(str((kinds[kind] as Dictionary)["zone"]))).is_true()
	var colors: Dictionary = ((GameData.get_domain("pvp")["modes"] as Dictionary)["debordement"] as Dictionary)["colors"]
	for team: String in ["ally", "enemy"]:
		var c := Color(str(colors[team]))
		var reserved: Array = ((GameData.get_domain("feedback").get("colorblind", {}) as Dictionary).get("base", {}) as Dictionary).values()
		reserved.append(UiTheme.GOLD.to_html(false))
		reserved.append(OLD_PINK)
		assert_int(reserved.size()).is_greater(5)
		for hex: Variant in reserved:
			var r := Color(str(hex))
			var d := Vector3(c.r - r.r, c.g - r.g, c.b - r.b).length()
			assert_float(d).override_failure_message("%s trop proche de %s" % [colors[team], hex]).is_greater(MIN_DISTANCE)


func _collect_px(d: Dictionary, out: Array) -> void:
	for k: String in d:
		if d[k] is Dictionary:
			_collect_px(d[k], out)
		elif (k.ends_with("title_px") or k.ends_with("sub_px") or k.ends_with("text_px") or k.ends_with("label_px")
				or k.ends_with("name_px") or k.ends_with("tag_px") or k.ends_with("effect_px") or k == "breach_px" or k == "sudden_px"):
			out.append(int(d[k]))


func _views(view: Vector2, cfg: Dictionary) -> Dictionary:
	var overlay: Control = auto_free(Overlay.new())
	overlay.set("cfg", cfg)
	overlay.size = view
	overlay.set("state", {"stack_bottom": 0.0})
	var top: Control = auto_free(TopBar.new())
	top.set("cfg", cfg)
	top.size = view
	var menu: Control = auto_free(SendsMenu.new())
	menu.set("cfg", cfg)
	menu.size = view
	menu.set("entries", [{}, {}, {}, {}, {}, {}, {}, {}, {}])   # 9 envois depuis le mini-boss (lot 8)
	return {"overlay": overlay, "top": top, "menu": menu}


## Zones de messages, demande de confirmation, Rancune, pastilles des joueurs et bandeau haut : aucune ne recouvre
## l'autre, à 1080p comme à 900p (HUD PvP v2 : fil en haut à droite, Rancune contre les capacités).
func test_message_zones_never_overlap_on_screen() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	for view: Vector2 in [Vector2(1920, 1080), Vector2(1600, 900)]:
		var v := _views(view, cfg)
		var overlay: Control = v["overlay"]
		var top: Control = v["top"]
		top.set("state", {"compact": 0.0})
		overlay.set("state", {"stack_bottom": float(top.call("stack_bottom"))})
		var zones: Dictionary = (cfg["messages"] as Dictionary)["zones"]
		var rects: Array = []
		for zone: String in zones:
			for row in int((zones[zone] as Dictionary)["max_visible"]):
				rects.append([zone, overlay.call("zone_rect", zone, row)])
		rects.append(["rancune", overlay.call("rancune_plate")])
		rects.append(["capacités", overlay.call("skills_rect")])
		rects.append(["confirmation", overlay.call("confirm_rect")])
		rects.append(["foreuse", top.call("gauge_rect", "mine")])
		rects.append(["foreuse adverse", top.call("gauge_rect", "theirs")])
		rects.append(["joueurs", top.call("players_rect", "mine")])
		rects.append(["joueurs adverses", top.call("players_rect", "theirs")])
		rects.append(["horloge", top.call("clock_rect")])
		for i in rects.size():
			for j in range(i + 1, rects.size()):
				var a: Rect2 = rects[i][1]
				var b: Rect2 = rects[j][1]
				assert_bool(a.intersects(b)).override_failure_message("%s chevauche %s à %s" % [rects[i][0], rects[j][0], view]).is_false()


## Juge du lot 5, P0-4 : pendant le boss commun, tout le bandeau tient en `compact.max_bottom_px` (200 px) et les
## Foreuses ne passent pas sous la barre du boss. HUD PvP v2 : ni la jauge ni ses pastilles n'entrent dans la place de
## la série du HUD de combat (haut gauche, `compact.left_reserve_px`), et le fil des événements passe dessous.
func test_compact_stack_during_common_boss_stays_under_200_px() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var limit := float((cfg["compact"] as Dictionary)["max_bottom_px"])
	var reserve := float((cfg["compact"] as Dictionary)["left_reserve_px"])
	var boss_half := float(GameData.get_domain("hud")["boss_bar"]["width_px"]) * 0.5
	for view: Vector2 in [Vector2(1920, 1080), Vector2(1600, 900)]:
		var v := _views(view, cfg)
		var top: Control = v["top"]
		top.set("state", {"compact": 1.0})
		assert_float(float(top.call("stack_bottom"))).is_less_equal(limit)
		var mine: Rect2 = top.call("gauge_rect", "mine")
		var theirs: Rect2 = top.call("gauge_rect", "theirs")
		assert_float(mine.end.x).is_less_equal(view.x * 0.5 - boss_half)
		assert_float(theirs.position.x).is_greater_equal(view.x * 0.5 + boss_half)
		assert_float(mine.position.x).is_greater_equal(reserve)
		assert_float((top.call("players_rect", "mine") as Rect2).position.x).is_greater_equal(reserve)
		var overlay: Control = v["overlay"]
		overlay.set("state", {"stack_bottom": float(top.call("stack_bottom")), "compact": 1.0})
		for row in 2:
			var feed_r: Rect2 = overlay.call("zone_rect", "feed", row)
			assert_bool(feed_r.intersects(theirs)).is_false()
			assert_bool(feed_r.intersects(top.call("players_rect", "theirs") as Rect2)).is_false()


## HUD PvP v2, point 1 : les jauges sont resserrées vers l'horloge ; hors boss, la série du HUD de combat (haut gauche,
## jusqu'à `compact.left_reserve_px`) ne touche plus notre jauge.
func test_gauges_hug_the_clock_and_leave_the_streak_free() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var reserve := float((cfg["compact"] as Dictionary)["left_reserve_px"])
	for view: Vector2 in [Vector2(1920, 1080), Vector2(1600, 900)]:
		var top: Control = _views(view, cfg)["top"]
		top.set("state", {"compact": 0.0})
		var mine: Rect2 = top.call("gauge_rect", "mine")
		var theirs: Rect2 = top.call("gauge_rect", "theirs")
		var clock: Rect2 = top.call("clock_rect")
		assert_float(mine.position.x).is_greater_equal(reserve)
		assert_float(clock.position.x - mine.end.x).is_less_equal(20.0)   # collée à l'horloge
		assert_float(theirs.position.x - clock.end.x).is_less_equal(20.0)
		assert_float(mine.size.x).is_less_equal(300.0)


## Juge du lot 5, P0-3 : à 1080p le menu d'envois reste sous le réticule (milieu de l'écran).
func test_sends_menu_stays_below_the_reticle() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var menu: Control = _views(Vector2(1920, 1080), cfg)["menu"]
	var bounds: Rect2 = menu.call("bounds")
	assert_float(bounds.position.y).is_greater(540.0)
	assert_float(bounds.size.y).is_less(330.0)


## Juge du lot 5, P1-2 : la pression prévient avant le seuil (rouge à 75 %, battement à 90 %).
func test_pressure_warns_before_the_threshold() -> void:
	var g := {"warn_ratio": 0.75, "beat_ratio": 0.9}
	assert_int(TopBar.pressure_level({"count": 10, "limit": 22, "over": 0, "overflowing": false}, g)).is_equal(0)
	assert_int(TopBar.pressure_level({"count": 17, "limit": 22, "over": 0, "overflowing": false}, g)).is_equal(1)
	assert_int(TopBar.pressure_level({"count": 20, "limit": 22, "over": 0, "overflowing": false}, g)).is_equal(2)
	assert_int(TopBar.pressure_level({"count": 25, "limit": 22, "over": 3, "overflowing": true}, g)).is_equal(3)
	# mort subite : le seuil a baissé, 10 monstres sur 12 préviennent déjà
	assert_int(TopBar.pressure_level({"count": 10, "limit": 12, "over": 0, "overflowing": false}, g)).is_equal(1)


## Juge du lot 5, P1-9 : un texte trop long est coupé au mot, jamais au milieu (« Affixe : Bl »).
func test_long_text_is_cut_at_a_word() -> void:
	var font := UiFonts.body()
	var text := "Une Élite qui compte pour 2 dans leur pression"
	assert_str(Kit.fit_words(font, text, 22, 4000.0)).is_equal(text)
	var cut := Kit.fit_words(font, text, 22, 240.0)
	assert_bool(cut.ends_with(String.chr(0x2026))).is_true()
	var kept := cut.trim_suffix(String.chr(0x2026)).strip_edges()
	assert_bool(text.begins_with(kept)).is_true()
	assert_bool(text.substr(kept.length(), 1) == " ").is_true()
	assert_float(Kit.text_width(font, cut, 22)).is_less_equal(240.0)


## HUD PvP v2, point 3 : la ligne du débordement ne revient pas quand la pression oscille autour du seuil
## (22 → 23 → 22 → 23) ; elle revient après `overflow_rearm_s`.
func test_overflow_line_is_not_repeated_while_pressure_oscillates() -> void:
	var rearm := 12.0
	assert_bool(Model.overflow_line_due(true, false, 10.0, -INF, rearm)).is_true()     # premier débordement
	assert_bool(Model.overflow_line_due(true, true, 10.5, 10.0, rearm)).is_false()     # il dure : rien de neuf
	assert_bool(Model.overflow_line_due(false, true, 11.0, 10.0, rearm)).is_false()    # 23 → 22
	assert_bool(Model.overflow_line_due(true, false, 12.0, 10.0, rearm)).is_false()    # 22 → 23 : anti-rebond
	assert_bool(Model.overflow_line_due(true, false, 22.0, 10.0, rearm)).is_true()     # 12 s plus tard : de nouveau


## HUD PvP v2, point 3, dans la vue : une pression qui oscille 22 → 23 → 22 → 23 pendant 10 s ne pose qu'UNE ligne
## courte en haut (zone « breach », 2 s) ; aucun bandeau dans la zone centrale « alert ».
func test_overflow_oscillation_shows_one_short_line_and_no_banner() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var hud: CanvasLayer = auto_free(Hud.new())
	hud.set("cfg", cfg)
	var feed: RefCounted = Feed.new(cfg["messages"])
	hud.set("feed", feed)
	var pushes := 0
	for step in 20:   # une demi-seconde par pas, la moitié du temps au-dessus du seuil
		var over := step % 2 == 0
		var sides := {"mine": {"notches": {"overflowing": over, "over": 1 if over else 0}},
			"theirs": {"notches": {"overflowing": false, "over": 0}}}
		var before := (feed.call("lines", "breach") as Array).size() + (feed.call("waiting", "breach") as Array).size()
		hud.call("_update_overflow", sides)
		var after := (feed.call("lines", "breach") as Array).size() + (feed.call("waiting", "breach") as Array).size()
		pushes += maxi(after - before, 0)
		assert_array(feed.call("lines", "alert")).is_empty()
		hud.set("_hud_t", 0.5 * float(step + 1))   # horloge du HUD (une demi-seconde par pas)
		feed.call("tick", 0.5)
	assert_int(pushes).is_equal(1)
	assert_float(float(((cfg["messages"] as Dictionary)["kinds"] as Dictionary)["overflow"]["seconds"])).is_equal(2.0)


## HUD PvP v2, point 5 : une pastille par joueur, sous la jauge de SON équipe, rangée depuis le bord extérieur, sans
## chevauchement, même avec trois adversaires ; « À TERRE » s'écrit dans les deux camps.
func test_player_pills_sit_under_their_team_gauge() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var roster := [{"name": "Sévère", "ally": true, "ratio": 0.6, "down": false},
		{"name": "Brèche", "ally": false, "ratio": 1.0, "down": true},
		{"name": "Demain-9", "ally": false, "ratio": 1.0, "down": false},
		{"name": "Fantassin", "ally": false, "ratio": 1.0, "down": false}]
	for view: Vector2 in [Vector2(1920, 1080), Vector2(1600, 900)]:
		for compact: float in [0.0, 1.0]:
			var top: Control = _views(view, cfg)["top"]
			top.set("state", {"compact": compact, "roster": roster})
			for side: String in ["mine", "theirs"]:
				var gauge: Rect2 = top.call("gauge_rect", side)
				var row: Rect2 = top.call("players_rect", side)
				var pills: Array = top.call("player_rects", side)
				assert_int(pills.size()).is_equal(1 if side == "mine" else 3)
				assert_float(row.position.y).is_greater_equal(gauge.end.y)
				for i in pills.size():
					var p: Rect2 = pills[i]
					assert_bool(row.encloses(p)).override_failure_message("pastille %d hors de sa rangée (%s)" % [i, side]).is_true()
					for j in range(i + 1, pills.size()):
						assert_bool(p.intersects(pills[j] as Rect2)).is_false()
				# rangée depuis le bord extérieur : la nôtre part de la gauche, l'adverse de la droite
				if side == "mine":
					assert_float((pills[0] as Rect2).position.x).is_equal(row.position.x)
				else:
					assert_float((pills[0] as Rect2).end.x).is_equal_approx(row.end.x, 0.01)
	var top: Control = _views(Vector2(1920, 1080), cfg)["top"]
	top.set("state", {"compact": 0.0, "roster": roster})
	assert_str(str(top.call("player_label", roster[1], 400.0))).contains(tr("pvp.hud.down"))
	assert_str(str(top.call("player_label", roster[1], 400.0))).contains("Brèche")
	assert_str(str(top.call("player_label", roster[1], 30.0))).is_equal(tr("pvp.hud.down"))   # étroite : l'état prime
	var ally_down := {"name": "Sévère", "ally": true, "down": true}
	assert_str(str(top.call("player_label", ally_down, 400.0))).contains(tr("pvp.hud.down"))


func test_players_layout_shrinks_inside_its_row() -> void:
	var row := Rect2(100, 50, 200, 28)
	var rects := Model.players_layout([120.0, 120.0], row, false, 8.0)
	assert_float((rects[0] as Rect2).position.x).is_equal(100.0)
	assert_float((rects[1] as Rect2).end.x).is_less_equal(300.0)
	assert_bool((rects[0] as Rect2).intersects(rects[1] as Rect2)).is_false()
	var right := Model.players_layout([60.0], row, true, 8.0)
	assert_float((right[0] as Rect2).end.x).is_equal(300.0)
	assert_array(Model.players_layout([], row, true, 8.0)).is_empty()


## HUD PvP v2, point 7 : rangée basse d'envois ; chaque refus a son étiquette visible (une ou deux lignes qui tiennent
## dans la case), un envoi permis n'en a pas, l'attente de l'accord d'un allié ne répète rien sur les cases.
func test_sends_row_shows_every_refusal_on_its_cell() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var cell_w := float((cfg["menu"] as Dictionary)["cell_w_px"])
	var tag_px := int((cfg["menu"] as Dictionary)["tag_px"])
	var entries := [{"kind": "pack", "price": 7, "units": 4, "ok": true, "reason": ""},
		{"kind": "barrage", "price": 8, "units": 3, "ok": false, "reason": "funds"},
		{"kind": "petards", "price": 8, "units": 4, "ok": false, "reason": "full"},
		{"kind": "wall", "price": 9, "units": 2, "ok": false, "reason": "cap"},
		{"kind": "champion", "price": 20, "units": 1, "ok": false, "reason": "locked", "unlock_s": 180.0, "affixes": ["rapide"]},
		{"kind": "gift", "price": 5, "units": 0, "ok": false, "reason": "cooldown", "cooldown_left": 6.0},
		{"kind": "curse_fog", "price": 15, "units": 0, "ok": false, "reason": "active"},
		{"kind": "curse_heavy", "price": 15, "units": 0, "ok": false, "reason": "unconfirmed"},
		{"kind": "miniboss", "price": 40, "units": 1, "ok": false, "reason": "bizarre", "confirm": true}]
	for view: Vector2 in [Vector2(1920, 1080), Vector2(1600, 900)]:
		var menu: Control = _views(view, cfg)["menu"]
		menu.set("entries", entries)
		menu.set("rancune", 5.0)
		menu.set("now", 100.0)
		var font := UiFonts.celeste_tech()
		for i in entries.size():
			var lines: PackedStringArray = menu.call("tag_lines", i)
			if bool((entries[i] as Dictionary)["ok"]):
				assert_int(lines.size()).is_equal(0)
				continue
			assert_int(lines.size()).override_failure_message("envoi %d sans étiquette" % i).is_between(1, 2)
			for l: String in lines:
				assert_float(Kit.text_width(font, l, tag_px)).override_failure_message("« %s » sort de la case" % l).is_less_equal(cell_w - 6.0)
			var cell: Rect2 = menu.call("cell_rect", i)
			assert_bool(Rect2(Vector2.ZERO, view).encloses(cell)).is_true()
			if i > 0:
				assert_bool(cell.intersects(menu.call("cell_rect", i - 1) as Rect2)).is_false()
		assert_str(str(menu.call("tag_text", entries[1]))).is_equal(tr("pvp.tag.funds").format({"n": 3}))
		assert_str(str(menu.call("tag_text", entries[4]))).contains("1:20")   # ouvre dans 1:20
		assert_str(str(menu.call("tag_text", entries[5]))).contains("0:06")   # recharge chiffrée
		menu.set("pending_left", 5.0)
		for i in entries.size():
			assert_int((menu.call("tag_lines", i) as PackedStringArray).size()).is_equal(0)
		# la ligne de la case choisie est au-dessus de la rangée, sous le réticule
		var d: Rect2 = menu.call("detail_rect")
		assert_float(d.end.y).is_less_equal((menu.call("cell_rect", 1) as Rect2).position.y)
		assert_float(d.position.y).is_greater(view.y * 0.5)


## HUD PvP v2, point 11 : le nom d'un repère n'est jamais coupé au bord de l'écran.
func test_marker_name_stays_inside_the_screen() -> void:
	assert_float(Model.marker_left(30.0, 140.0, 1600.0, 12.0)).is_equal(12.0)
	assert_float(Model.marker_left(1590.0, 140.0, 1600.0, 12.0)).is_equal(1600.0 - 12.0 - 140.0)
	assert_float(Model.marker_left(800.0, 140.0, 1600.0, 12.0)).is_equal(730.0)


## Un allié loin devant (repère projeté en haut de l'écran) : son nom reste sous les pastilles des joueurs au lieu de
## passer dessous (capture de la mort subite du 2026-12-17).
func test_marker_stays_under_the_player_pills() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var top: Control = _views(Vector2(1600, 900), cfg)["top"]
	var stack := float(top.call("stack_bottom"))
	var pills: Rect2 = top.call("players_rect", "theirs")
	var y := Model.marker_y(150.0, 12.0, stack, 900.0, 12.0)
	assert_float(y - 12.0).is_greater_equal(stack)
	assert_float(y - 12.0).is_greater_equal(pills.end.y)
	assert_float(Model.marker_y(500.0, 12.0, stack, 900.0, 12.0)).is_equal(500.0)


## HUD PvP v2, point 6 : la Rancune est collée à gauche des capacités, à la même hauteur, sans les toucher ; le secteur
## d'attente se vide jusqu'à l'ouverture des premiers envois.
func test_rancune_sits_left_of_the_abilities_with_a_wait_sector() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var overlay: Control = _views(Vector2(1920, 1080), cfg)["overlay"]
	var skills := Rect2(1500, 950, 82, 82)
	overlay.set("state", {"skills_rect": skills})
	var icon: Rect2 = overlay.call("rancune_rect")
	var block: Rect2 = overlay.call("rancune_plate")
	assert_float(icon.end.x).is_less(skills.position.x)
	assert_float(skills.position.x - icon.end.x).is_less_equal(24.0)
	assert_float(icon.position.y).is_equal(skills.position.y)
	assert_float(icon.size.x).is_equal(skills.size.x)
	assert_bool(block.intersects(skills)).is_false()
	assert_float(Model.wait_ratio({"wait_s": 30.0, "unlock_s": 90.0})).is_equal_approx(1.0 / 3.0, 0.001)
	assert_float(Model.wait_ratio({"wait_s": 0.0, "unlock_s": 90.0})).is_equal(0.0)
	var soon := Model.next_cost([{"kind": "pack", "price": 7, "reason": "locked", "unlock_s": 90.0}], 30.0)
	assert_float(Model.wait_ratio(soon)).is_equal_approx(60.0 / 90.0, 0.001)


## Une annonce du HUD de combat (« VAGUE 1 ») au centre du haut : la ligne du débordement passe dessous au lieu de
## la chevaucher (capture du 2026-12-17).
func test_center_line_slides_under_a_combat_announce() -> void:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	var cfg: Dictionary = GameData.get_domain("hud").get("pvp_hud", {})
	var overlay: Control = _views(Vector2(1600, 900), cfg)["overlay"]
	overlay.set("state", {"stack_bottom": 150.0})
	var free_line: Rect2 = overlay.call("zone_rect", "breach", 0)
	var banner := Rect2(600, 110, 400, free_line.position.y + 20.0 - 110.0)
	overlay.set("state", {"stack_bottom": 150.0, "announce_bottom": banner.end.y})
	var pushed: Rect2 = overlay.call("zone_rect", "breach", 0)
	assert_bool(pushed.intersects(banner)).is_false()
	assert_float(pushed.position.y).is_greater(free_line.position.y)
