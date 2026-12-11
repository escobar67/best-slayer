extends VBoxContainer
## Bloc « Maîtrise » de l'écran de fin (GDD Méta-progression, UI Requirements et Game Feel), refait le 2026-12-10 :
## titre de section, gain de PM en grand (il défile), objectifs accomplis un par un (losange d'or, +PM à droite), rang,
## barre qui montre la part gagnée pendant la partie, PM restants avant le rang suivant, bandeau « Débloqué : … ».
## N'apparaît qu'à la fin de partie, jamais en combat. Affichage seul : il lit le bilan fourni et ne modifie rien.
## Exemple : `panel.show_report(ProfileService.last_meta_report)` puis `panel.animate(t, anim)` à chaque image.

const UiThemeScript := preload("res://src/ui/ui_theme.gd")
const View := preload("res://src/ui/meta_ui_model.gd")
const Model := preload("res://src/ui/end_screen_model.gd")
const Parts := preload("res://src/ui/end_screen_parts.gd")

var banner_label: Label
## Gain de PM (« +60 »), défile pendant l'entrée.
var headline_label: Label
var unit_label: Label
## Objectifs accomplis, une ligne par objectif (lignes de `objectives_box`) ; texte complet dans `lines_label`.
var objectives_box: VBoxContainer
var lines_label: Label
var rank_label: Label
var rank_bar: Control
var progress_label: Label
var next_label: Label

## Version serrée (disposition « héros » de l'écran de victoire) : lignes d'objectif plus basses et sans la ligne
## « Encore … avant le Rang », que « 1415 / 1470 PM » dit déjà ; la colonne tient alors au-dessus des boutons.
var compact := false:
	set(v):
		compact = v
		_apply_compact()

var _view: Dictionary = {}


func _init() -> void:
	name = "MetaEndPanel"
	add_theme_constant_override("separation", 4)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	Parts.section(self, tr("end.section_mastery"))
	var head := HBoxContainer.new()
	head.add_theme_constant_override("separation", 14)
	head.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(head)
	headline_label = Parts.label(head, 72, UiThemeScript.GOLD, UiThemeScript.title_font())
	headline_label.add_theme_color_override("font_shadow_color", Color(UiThemeScript.GOLD, 0.45))
	headline_label.add_theme_constant_override("shadow_outline_size", 18)
	headline_label.add_theme_constant_override("shadow_offset_y", 0)
	unit_label = Parts.label(head, 22, Parts.BRASS, Parts.spaced_font(5))
	unit_label.size_flags_vertical = Control.SIZE_SHRINK_END
	unit_label.text = tr("end.pm_unit")
	objectives_box = VBoxContainer.new()
	objectives_box.add_theme_constant_override("separation", 0)
	objectives_box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(objectives_box)
	lines_label = Label.new()   # texte complet (lecture d'écran, tests), jamais affiché
	lines_label.visible = false
	add_child(lines_label)
	var gap := Control.new()
	gap.custom_minimum_size = Vector2(0, 14)
	add_child(gap)
	var row := HBoxContainer.new()
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(row)
	rank_label = Parts.label(row, 24, Color.WHITE, UiThemeScript.title_font())
	rank_label.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	progress_label = Parts.label(row, 19, Color8(174, 184, 194))
	progress_label.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	rank_bar = Parts.RankBar.new()
	add_child(rank_bar)
	next_label = Parts.label(self, 18, UiThemeScript.TEXT_DIM)
	var gap2 := Control.new()
	gap2.custom_minimum_size = Vector2(0, 8)
	add_child(gap2)
	banner_label = Parts.label(self, 22, UiThemeScript.GOLD, UiThemeScript.title_font())
	banner_label.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	visible = false


## Affiche le bilan de `MetaModel.apply_match` ; reste caché si le bilan est vide. État final tout de suite (l'écran de
## fin rejoue ensuite l'entrée avec `animate`).
func show_report(report: Dictionary) -> void:
	_view = Model.mastery(report)
	visible = bool(_view["visible"])
	if not visible:
		return
	for c in objectives_box.get_children():
		objectives_box.remove_child(c)
		c.queue_free()
	var old := View.end_view(report)
	lines_label.text = "\n".join(old["lines"])
	for o: Dictionary in _view["objectives"]:
		_objective_row(str(o["label"]), int(o["pm"]))
	if bool(_view["capped"]):
		var capped := Parts.label(objectives_box, 18, UiThemeScript.TEXT_DIM)
		capped.text = tr("end.pm_capped")
	if (_view["objectives"] as Array).is_empty():
		var none := Parts.label(objectives_box, 20, UiThemeScript.TEXT_DIM)
		none.text = tr("meta.no_objective")
		none.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	rank_label.text = str(_view["rank_text"])
	progress_label.text = str(_view["progress_text"])
	next_label.text = str(_view["next_text"])
	next_label.visible = next_label.text != "" and not compact
	rank_bar.set("before", float(_view["ratio_before"]))
	rank_bar.set("after", float(_view["ratio_after"]))
	banner_label.text = str(old["banner"])
	banner_label.visible = banner_label.text != ""   # l'écran de fin le reprend au centre (hud_end_screen.gd)
	animate(INF, {})


func _objective_row(text: String, pm: int) -> void:
	var row := HBoxContainer.new()
	row.add_theme_constant_override("separation", 14)
	row.custom_minimum_size = Vector2(0, _row_height())
	row.mouse_filter = Control.MOUSE_FILTER_IGNORE
	objectives_box.add_child(row)
	var d := Parts.Diamond.new()
	d.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	row.add_child(d)
	var l := Parts.label(row, 21, UiThemeScript.TEXT)
	l.text = text
	l.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	l.size_flags_vertical = Control.SIZE_SHRINK_CENTER
	l.clip_text = true
	l.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	var v := Parts.label(row, 21, UiThemeScript.GOLD)
	v.text = "+%d" % pm
	v.size_flags_vertical = Control.SIZE_SHRINK_CENTER


## Pose l'état de l'entrée animée au temps `t` (secondes depuis l'apparition) ; `anim` = `hud.json > end_screen_anim`.
## `t` = INF : état final.
func animate(t: float, anim: Dictionary) -> void:
	if _view.is_empty() or not bool(_view.get("visible", false)):
		return
	var count_at := float(anim.get("pm_at", 1.2))
	var count_s := float(anim.get("pm_s", 0.7))
	headline_label.text = "+%d" % int(round(Model.count(float(_view["gained"]), t, count_at, count_s)))
	var obj_at := float(anim.get("objectives_at", 1.4))
	var gap := float(anim.get("objective_gap", 0.28))
	var obj_s := float(anim.get("objective_s", 0.3))
	var i := 0
	for row: Node in objectives_box.get_children():
		var k := Model.step(t, obj_at + gap * i, obj_s)
		(row as CanvasItem).modulate.a = k
		i += 1
	var rank_at := obj_at + gap * i + float(anim.get("rank_delay", 0.1))
	rank_bar.set("progress", Model.step(t, rank_at, float(anim.get("rank_s", 0.7))))
	rank_bar.queue_redraw()
	banner_label.modulate.a = Model.step(t, rank_at + float(anim.get("rank_s", 0.7)), 0.3)


## Fin de l'entrée de ce bloc (secondes), pour savoir quand l'écran est posé.
func end_time(anim: Dictionary) -> float:
	var n := objectives_box.get_child_count()
	return float(anim.get("objectives_at", 1.4)) + float(anim.get("objective_gap", 0.28)) * n \
		+ float(anim.get("rank_delay", 0.1)) + float(anim.get("rank_s", 0.7)) + 0.3


func _row_height() -> float:
	return 34.0 if compact else 44.0


func _apply_compact() -> void:
	if objectives_box == null:
		return
	for row: Control in objectives_box.get_children():
		if row is HBoxContainer:
			row.custom_minimum_size = Vector2(0, _row_height())
	next_label.visible = next_label.text != "" and not compact
