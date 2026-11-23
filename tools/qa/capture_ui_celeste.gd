extends SceneTree
## Planche des composants du style d'interface « Céleste + Faille » (2026-11-23), rendue par le jeu lui-même pour la
## comparer à `design/art/concepts/ui_composants_celeste_v1.png` et `ui_hud_faille_organique_v1.png`.
## xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution 1600x900 -s res://tools/qa/capture_ui_celeste.gd -- <fichier.png> [celeste|classique]

const UiTheme := preload("res://src/ui/ui_theme.gd")


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	var out := args[0] if args.size() > 0 else "/tmp/ui_celeste.png"
	UiTheme.set_style(args[1] if args.size() > 1 else "celeste")
	var board := Control.new()
	board.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	root.add_child(board)
	var bg := UiTheme.backdrop("bg_selection_heros", 1.0)
	board.add_child(bg)
	var dim := ColorRect.new()
	dim.color = Color(0.02, 0.02, 0.03, 0.55)
	dim.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	board.add_child(dim)
	# Boutons dans leurs quatre états
	var states := ["normal", "hover", "pressed", "disabled"]
	for i in states.size():
		var b := Button.new()
		b.text = "Lancer une partie"
		b.position = Vector2(60, 60 + i * 74)
		b.size = Vector2(380, 54)
		if states[i] != "normal":
			b.add_theme_stylebox_override("normal", UiTheme.celeste_button(states[i]) if UiTheme.is_celeste() else null)
		b.disabled = states[i] == "disabled"
		board.add_child(b)
	# Panneau
	var panel := PanelContainer.new()
	panel.position = Vector2(500, 50)
	panel.size = Vector2(420, 300)
	board.add_child(panel)
	var col := VBoxContainer.new()
	panel.add_child(col)
	var head := Label.new()
	head.text = "Sévère"
	head.theme_type_variation = &"HeaderLabel"
	col.add_child(head)
	var sub := Label.new()
	sub.text = "Arcaniste · distance"
	sub.add_theme_color_override("font_color", UiTheme.ACCENT)
	col.add_child(sub)
	var body := Label.new()
	body.text = "Souveraine des cendres : elle frappe de loin, plane au-dessus de la mêlée et brûle le sol sous ses ennemis."
	body.autowrap_mode = TextServer.AUTOWRAP_WORD_SMART
	body.custom_minimum_size = Vector2(360, 0)
	col.add_child(body)
	var bar := ProgressBar.new()
	bar.value = 64
	bar.show_percentage = false
	bar.custom_minimum_size = Vector2(0, 8)
	col.add_child(bar)
	var small := Button.new()
	small.text = "Choisir"
	UiTheme.compact_button(small, 18)
	col.add_child(small)
	# Plaques du HUD
	var plates := [[Vector2(980, 50), Vector2(230, 56), "Éliminations  037"], [Vector2(1230, 50), Vector2(320, 70), "Vague 3 / 5    04:26"],
		[Vector2(980, 160), Vector2(560, 74), ""]]
	for k in plates.size():
		var p := PanelContainer.new()
		p.theme_type_variation = &"PlatePanel"
		if UiTheme.is_celeste():
			p.add_theme_stylebox_override("panel", UiTheme.faille_plate(11 + k * 5))
		p.position = plates[k][0]
		p.size = plates[k][1]
		board.add_child(p)
		if str(plates[k][2]) != "":
			var l := Label.new()
			l.text = plates[k][2]
			l.theme_type_variation = &"TechLabel"
			l.add_theme_font_size_override("font_size", 20)
			l.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
			p.add_child(l)
		else:
			var hp := ProgressBar.new()
			hp.value = 82
			hp.show_percentage = false
			hp.add_theme_stylebox_override("fill", UiTheme.bar_fill(Color(0.24, 0.82, 0.5)))
			hp.add_theme_stylebox_override("background", UiTheme.bar_background())
			hp.custom_minimum_size = Vector2(0, 18)
			p.add_child(hp)
	var title := Label.new()
	title.text = "Sélection du héros"
	title.theme_type_variation = &"TitleLabel"
	title.position = Vector2(60, 420)
	board.add_child(title)
	for i in 24:
		await process_frame
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	print("SHOT ", out, " err=", img.save_png(out))
	quit()
