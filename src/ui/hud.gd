extends CanvasLayer
## Interface en jeu : vie, kills, vague, recharges, annonces et écrans de fin.

const HUB_SCENE := "res://src/levels/hub/hub.tscn"

@export var wave_manager: Node

@onready var health_bar: ProgressBar = $HealthBar
@onready var health_label: Label = $HealthBar/Value
@onready var kills_label: Label = $Kills
@onready var wave_label: Label = $Wave
@onready var banner: Label = $Banner
@onready var subtitle: Label = $Subtitle
@onready var dash_bar: ProgressBar = $DashBar
@onready var skill_bar: ProgressBar = $SkillBar
@onready var skill_label: Label = $SkillLabel
@onready var level_label: Label = $Level
@onready var xp_bar: ProgressBar = $XpBar
@onready var items_label: Label = $Items

var _player: Node
var _game_over := false
var _banner_tween: Tween
var _item_counts := {}
var _item_order: Array[String] = []
var _crescent_label: Label


func _ready() -> void:
	_player = get_tree().get_first_node_in_group("player")
	if _player:
		_player.connect("health_changed", _on_health_changed)
		_on_health_changed(_player.get("health"), _player.get("max_health"))
		_player.connect("xp_changed", _on_xp_changed)
		_player.connect("item_added", _on_item_added)
		_on_xp_changed(0, int(_player.call("xp_needed")), 1)
		if _player.get("hero_id") == "severe":
			_crescent_label = Label.new()
			add_child(_crescent_label)
			_crescent_label.set_anchors_preset(Control.PRESET_CENTER_BOTTOM)
			_crescent_label.offset_left = -220
			_crescent_label.offset_right = 220
			_crescent_label.offset_top = -121
			_crescent_label.horizontal_alignment = HORIZONTAL_ALIGNMENT_CENTER
			_crescent_label.add_theme_color_override("font_color", Color(1.0, 0.79, 0.56))
			_crescent_label.add_theme_color_override("font_outline_color", Color.BLACK)
			_crescent_label.add_theme_constant_override("outline_size", 5)
	if wave_manager:
		wave_manager.connect("kills_changed", _on_kills_changed)
		wave_manager.connect("wave_started", _on_wave_started)
		wave_manager.connect("victory", _on_victory)
		wave_manager.connect("defeat", _on_defeat)
	_on_kills_changed(0)
	var extra := preload("res://src/ui/hud_extra.gd").new()
	extra.hud = self
	extra.wave_manager = wave_manager
	add_child(extra)
	var pause_menu := preload("res://src/ui/pause_menu.gd").new()
	pause_menu.wave_manager = wave_manager
	add_child(pause_menu)
	if wave_manager and wave_manager.server and not wave_manager.server.forge_state().is_empty():
		var forge := preload("res://src/ui/forge_shop.gd").new()
		forge.name = "ForgeShop"
		forge.server = wave_manager.server
		add_child(forge)
	wave_label.text = "Prépare-toi…"
	banner.modulate.a = 0.0
	subtitle.modulate.a = 0.0


func _process(_delta: float) -> void:
	if wave_manager and not _game_over:
		var final_in: float = wave_manager.final_boss_in()
		if final_in >= 0.0:
			wave_label.text = "Boss final dans %d s" % ceili(final_in)
		elif wave_manager.phase == wave_manager.Phase.BOSS:
			wave_label.text = "Boss final" if wave_manager._boss_is_final else "Boss intermédiaire"
		elif wave_manager.phase == wave_manager.Phase.BREAK:
			wave_label.text = "Entre les vagues"
	if _player:
		dash_bar.value = 1.0 - float(_player.call("get_dash_cooldown_ratio"))
		var recast: float = _player.call("skill_recast_ratio")
		skill_bar.value = recast if recast >= 0.0 else 1.0 - float(_player.call("get_skill_cooldown_ratio"))
		skill_label.text = str(_player.call("skill_prompt"))
		if _crescent_label:
			_crescent_label.text = str(_player.call("crescent_prompt"))


func _unhandled_input(event: InputEvent) -> void:
	if _game_over and event.is_action_pressed("ui_cancel"):
		Engine.time_scale = 1.0
		get_tree().change_scene_to_file(HUB_SCENE)
		return
	if _game_over and event.is_action_pressed("ui_accept"):
		Engine.time_scale = 1.0
		get_tree().reload_current_scene()


func _on_health_changed(current: float, maximum: float) -> void:
	health_bar.max_value = maximum
	health_bar.value = current
	health_label.text = "%d / %d" % [ceili(current), ceili(maximum)]


func _on_kills_changed(kills: int) -> void:
	kills_label.text = "Kills : %d" % kills


func _on_wave_started(wave: int, total: int) -> void:
	wave_label.text = "Vague %d / %d" % [wave, total]
	var sub := "Dernière vague avant le boss !" if wave == total else ""
	_show_banner("VAGUE %d" % wave, sub, false)


func _on_victory(time: float, kills: int) -> void:
	_game_over = true
	_show_banner("VICTOIRE", "Temps : %d:%02d   ·   Kills : %d\nEntrée : rejouer   ·   Échap : retour au hub" % [int(time) / 60, int(time) % 60, kills], true)


func _on_defeat(wave: int, kills: int) -> void:
	_game_over = true
	var title := "TEMPS ÉCOULÉ" if wave_manager and str(wave_manager.get("defeat_reason")) == "time" else "K.O."
	_show_banner(title, "Tombé à la vague %d   ·   Kills : %d\nEntrée : rejouer   ·   Échap : retour au hub" % [wave, kills], true)


func _show_banner(title: String, sub: String, persistent: bool) -> void:
	if _banner_tween and _banner_tween.is_valid():
		_banner_tween.kill()
	banner.text = title
	subtitle.text = sub
	banner.pivot_offset = banner.size * 0.5
	banner.scale = Vector2.ONE * 1.5
	banner.modulate.a = 1.0
	subtitle.modulate.a = 1.0
	_banner_tween = create_tween()
	_banner_tween.tween_property(banner, "scale", Vector2.ONE, 0.25) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)
	if not persistent:
		_banner_tween.tween_interval(1.4)
		_banner_tween.tween_property(banner, "modulate:a", 0.0, 0.4)
		_banner_tween.parallel().tween_property(subtitle, "modulate:a", 0.0, 0.4)


func _on_xp_changed(xp: int, needed: int, level: int) -> void:
	level_label.text = "Niveau %d" % level
	xp_bar.max_value = needed
	xp_bar.value = xp


func _on_item_added(item: Dictionary) -> void:
	var item_name := str(item.get("name", "?"))
	if not _item_counts.has(item_name):
		_item_order.append(item_name)
	_item_counts[item_name] = int(_item_counts.get(item_name, 0)) + 1
	var lines: Array[String] = ["Objets :"]
	for n in _item_order:
		var count := int(_item_counts[n])
		lines.append(n + (" x%d" % count if count > 1 else ""))
	items_label.text = "\n".join(lines)
