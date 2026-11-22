extends VBoxContainer
## Portraits des alliés en coop, en haut à droite (GDD HUD de combat R1 ; GDD Multijoueur PVE L5 et offres 14 ; plan
## multijoueur E22) : pour chaque allié, sa couleur de joueur, « J2 · Brèche », son niveau, un losange doré « ◆2 » s'il
## a des offres en attente, sa vie (barre ET valeur relative) et, à terre, le délai de retour ou « à relever ».
## Pose aussi le NOM de chaque allié au-dessus de son héros (Label3D à sa couleur, visible à travers le décor), caché
## pendant qu'il est à terre (sa stèle le montre).
## Affichage seulement (règle UI) : relit le serveur de partie (héros, `downed`, `team_info`) dix fois par seconde ;
## chez l'invité réseau ces valeurs viennent de l'hôte. Rien en solo.

const Model := preload("res://src/ui/ally_hud_model.gd")
const HudModel := preload("res://src/ui/combat_hud_model.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const GameData := preload("res://src/core/game_data.gd")

## Relecture du serveur (s) : assez pour un délai en secondes, sans travail à chaque image.
const REFRESH_S := 0.1
const WIDTH := 300.0
## Haut droite, sous la bourse et le bandeau du Forgeron (forge_shop.gd : bandeau à 66 px, ~85 px de haut).
const TOP := 168.0
const OFFERS_COLOR := Color("#ffc93c")
## Nom au-dessus d'un allié : hauteur au-dessus de son origine (m) et taille à l'écran.
const TAG_HEIGHT := 2.5
const TAG_PIXEL_SIZE := 0.0016
const TAG_NAME := "AllyTag"

## Serveur de partie lu (un test peut le poser) ; sinon celui du directeur de vagues `wave_manager` (posé par
## hud_extra.gd), relu tant qu'il n'existe pas encore.
var server: Node
var wave_manager: Node
## Emplacement du joueur de ce poste (0 = relu sur le héros local).
var local_slot := 0
var _cards := {}
var _acc := REFRESH_S


func _ready() -> void:
	name = "HudAllies"
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_theme_constant_override("separation", 6)
	set_anchors_preset(Control.PRESET_TOP_RIGHT)
	offset_left = -WIDTH - 16.0
	offset_right = -16.0
	offset_top = TOP
	grow_horizontal = Control.GROW_DIRECTION_BEGIN
	visible = false


func _process(delta: float) -> void:
	_acc += delta
	if _acc < REFRESH_S:
		return
	_acc = 0.0
	refresh()


## Relit le serveur et met les portraits et les noms à jour (appelé dix fois par seconde).
func refresh() -> void:
	if not is_instance_valid(server) and is_instance_valid(wave_manager):
		server = wave_manager.get("server")
	if not is_instance_valid(server) or not server.has_method("heroes") or bool(server.call("is_solo")):
		visible = false
		return
	if local_slot == 0:
		var me := Feedback.local_hero_near(self)
		local_slot = int(me.get("slot")) if me != null else 1
	var heroes: Array = []
	for h: Node in server.call("heroes"):
		if is_instance_valid(h):
			heroes.append({"slot": int(h.get("slot")), "hero_id": str(h.get("hero_id")), "hp": float(h.get("health")),
				"hp_max": float(h.get("max_health")), "absent": h.get("net_absent") == true})
			_outline(h)
			if int(h.get("slot")) != local_slot:
				_tag(h as Node3D)
	var team: Dictionary = server.call("team_info") if server.has_method("team_info") else {}
	var rows := Model.rows(heroes, local_slot, server.call("downed"), team)
	var seen := {}
	for row: Dictionary in rows:
		seen[int(row["slot"])] = true
		_fill(_card(int(row["slot"])), row)
		var hero := server.call("hero_in_slot", int(row["slot"])) as Node if server.has_method("hero_in_slot") else null
		var tag := hero.get_node_or_null(TAG_NAME) as Label3D if hero != null else null
		if tag != null:
			tag.visible = not bool(row["down"])   # à terre : sa stèle (à sa couleur) le montre déjà
	for slot: int in _cards.keys():
		if not seen.has(slot):
			(_cards[slot]["root"] as Control).queue_free()
			_cards.erase(slot)
	visible = not rows.is_empty()


func _card(slot: int) -> Dictionary:
	if _cards.has(slot):
		return _cards[slot]
	var color := PlayerColors.of(slot, GameData.get_domain("arena_waves"))
	var root := PanelContainer.new()
	root.name = "Ally%d" % slot
	root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	root.custom_minimum_size = Vector2(WIDTH, 0)
	var style := StyleBoxFlat.new()
	style.bg_color = Color(0.04, 0.05, 0.07, 0.72)
	style.border_color = color
	style.border_width_left = 5
	style.set_corner_radius_all(4)
	style.content_margin_left = 12
	style.content_margin_right = 10
	style.content_margin_top = 5
	style.content_margin_bottom = 6
	root.add_theme_stylebox_override("panel", style)
	var box := VBoxContainer.new()
	box.add_theme_constant_override("separation", 3)
	root.add_child(box)
	var top := HBoxContainer.new()
	top.add_theme_constant_override("separation", 8)
	box.add_child(top)
	var title := _text(16, color)
	title.name = "Name"
	title.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	top.add_child(title)
	var offers := _text(15, OFFERS_COLOR)
	offers.name = "Offers"
	top.add_child(offers)
	var level := _text(15, Color(0.88, 0.89, 0.93))
	level.name = "Level"
	top.add_child(level)
	var bar := ProgressBar.new()
	bar.name = "Health"
	bar.mouse_filter = Control.MOUSE_FILTER_IGNORE
	bar.show_percentage = false
	bar.custom_minimum_size = Vector2(0, 9)
	bar.max_value = 1.0
	bar.step = 0.001
	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(0, 0, 0, 0.6)
	bg.set_corner_radius_all(2)
	var fill := StyleBoxFlat.new()
	fill.set_corner_radius_all(2)
	bar.add_theme_stylebox_override("background", bg)
	bar.add_theme_stylebox_override("fill", fill)
	box.add_child(bar)
	var state := _text(14, Color(0.96, 0.96, 0.98))
	state.name = "State"
	box.add_child(state)
	add_child(root)
	var card := {"root": root, "name": title, "offers": offers, "level": level, "bar": bar, "fill": fill, "state": state}
	_cards[slot] = card
	return card


func _fill(card: Dictionary, row: Dictionary) -> void:
	var hero_name := str(Roster.data(str(row["hero_id"])).get("name", row["hero_id"]))
	_set_text(card["name"], tr("hud.ally.name").format({"slot": int(row["slot"]), "hero": hero_name}))
	_set_text(card["level"], tr("hud.ally.level").format({"level": int(row["level"])}))
	var offers := int(row["offers"])
	(card["offers"] as Label).visible = offers > 0
	_set_text(card["offers"], tr("hud.ally.offers").format({"count": offers}))
	var ratio := float(row["hp_ratio"])
	(card["bar"] as ProgressBar).value = ratio
	var cfg: Dictionary = GameData.get_domain("hud")
	(card["fill"] as StyleBoxFlat).bg_color = HudModel.hp_color(ratio, float(cfg.get("low_health_threshold", 0.3)),
		float(cfg.get("mid_health_threshold", 0.6))) if not bool(row["down"]) else Color(0.45, 0.45, 0.5)
	var state := Model.state_text(row, tr)
	(card["state"] as Label).visible = state != ""
	_set_text(card["state"], state)
	(card["root"] as Control).modulate.a = 0.75 if bool(row["down"]) else 1.0


## Contour du héros `hero` à la couleur de son joueur (L5, CA-14), le sien compris ; posé une fois par emplacement
## (`arena_waves.json > player_outline.thickness`, 0 = aucun contour).
func _outline(hero: Node) -> void:
	var slot := int(hero.get("slot"))
	if not hero.has_method("set_player_outline") or int(hero.get_meta(&"outline_slot", 0)) == slot:
		return
	hero.set_meta(&"outline_slot", slot)
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var cfg: Dictionary = waves.get("player_outline", {}) if waves.get("player_outline") is Dictionary else {}
	hero.call("set_player_outline", PlayerColors.of(slot, waves), float(cfg.get("thickness", 0.0)))


## Nom de l'allié au-dessus de son héros, à sa couleur (posé une fois).
func _tag(hero: Node3D) -> void:
	if hero == null or hero.has_node(NodePath(TAG_NAME)):
		return
	var slot := int(hero.get("slot"))
	var tag := Label3D.new()
	tag.name = TAG_NAME
	tag.text = tr("hud.ally.tag").format({"slot": slot,
		"hero": Roster.data(str(hero.get("hero_id"))).get("name", hero.get("hero_id"))})
	tag.modulate = PlayerColors.of(slot, GameData.get_domain("arena_waves"))
	tag.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	tag.fixed_size = true
	tag.pixel_size = TAG_PIXEL_SIZE
	tag.font_size = 24
	tag.outline_size = 8
	tag.outline_modulate = Color(0, 0, 0, 0.85)
	tag.no_depth_test = true
	tag.render_priority = 10
	tag.outline_render_priority = 9
	tag.position = Vector3(0, TAG_HEIGHT, 0)
	hero.add_child(tag)


func _text(size: int, color: Color) -> Label:
	var l := Label.new()
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_color", color)
	l.add_theme_color_override("font_outline_color", Color.BLACK)
	l.add_theme_constant_override("outline_size", 3)
	return l


static func _set_text(l: Label, text: String) -> void:
	if l.text != text:
		l.text = text
