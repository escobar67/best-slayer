extends CanvasLayer
## Interface du Débordement (GDD multijoueur-pvp.md D2, D5, D6) : en haut, les deux Foreuses (la mienne à gauche, claire ;
## l'adverse à droite, rose), le chronomètre, l'état des Brèches et le débordement de chaque moitié ; en bas à droite, la
## Rancune de mon équipe et le menu des envois (touche « Envois de monstres », B / R3 ; touches 1 à 9 pour envoyer,
## flèches ou croix haut / bas puis Entrée ou A). Bandeaux : Brèche annoncée, ouverte, fermée, mort subite, envoi reçu.
## Lit le directeur du mode (`debordement_director.gd`) ; n'écrit dans la partie que par `request_send`.

const ACTION := &"pvp_sends"

## Ligne d'état des malédictions qui pèsent sur mon équipe (« MAUDITS — Brouillard 12 s »), au-dessus de la Rancune.
var _curse: Label
## Directeur du mode (posé par le directeur de vagues avant l'entrée dans l'arbre).
var director: Node

var _root: Control
var _bars := {}
var _pct := {}
var _overflow := {}
var _clock: Label
var _breach: Label
var _rancune: Label
var _menu: VBoxContainer
var _menu_rows: Array[Label] = []
var _banner: Label
var _banner_t := 0.0
var _menu_open := false
var _cursor := 0
var _font_size := 18
## Part des dégâts au boss commun (moi / eux), visible pendant le combat du centre.
var _boss_share: Label
## Bandeau du haut (Foreuses, horloge) : descendu sous la barre du boss pendant le combat du centre.
var _top: Control


func _ready() -> void:
	layer = 6
	name = "DebordementHud"
	_root = Control.new()
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_root)
	_build_top()
	_build_sends()
	_banner = _label(34, HORIZONTAL_ALIGNMENT_CENTER)
	_banner.set_anchors_preset(Control.PRESET_CENTER_TOP)
	_banner.position = Vector2(-500, 196)   # sous le titre de vague et le chronomètre
	_banner.size = Vector2(1000, 50)
	_banner.visible = false
	_root.add_child(_banner)
	if director != null:
		director.connect("breaches_changed", _on_breaches)
		director.connect("sudden_death_started", func() -> void: _show_banner(tr("MORT SUBITE — le débordement fait double dégâts")))
		director.connect("send_launched", _on_send_launched)
		director.connect("send_resolved", _on_send_resolved)
		director.connect("decided", _on_decided)
		director.connect("curse_changed", _on_curse_changed)
		director.connect("gift_resolved", _on_gift_resolved)
		var cb: Node = director.get("centre_boss")
		if cb != null:
			cb.connect("appeared", _on_boss_appeared)
			cb.connect("defeated", _on_boss_defeated)
			cb.connect("withdrew", func() -> void: _show_banner(tr("Le boss se retire sous terre — personne ne l'emporte"), 3.0))


func _label(size: int, align := HORIZONTAL_ALIGNMENT_LEFT) -> Label:
	var l := Label.new()
	l.add_theme_font_size_override("font_size", size)
	l.add_theme_color_override("font_outline_color", Color(0, 0, 0, 0.85))
	l.add_theme_constant_override("outline_size", 6)
	l.horizontal_alignment = align
	l.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return l


func _bar(color: Color) -> ProgressBar:
	var b := ProgressBar.new()
	b.show_percentage = false
	b.custom_minimum_size = Vector2(300, 16)
	var bg := StyleBoxFlat.new()
	bg.bg_color = Color(0.05, 0.06, 0.08, 0.75)
	bg.border_color = Color(color, 0.6)
	bg.set_border_width_all(1)
	var fill := StyleBoxFlat.new()
	fill.bg_color = color
	b.add_theme_stylebox_override("background", bg)
	b.add_theme_stylebox_override("fill", fill)
	b.max_value = 1.0
	b.value = 1.0
	b.mouse_filter = Control.MOUSE_FILTER_IGNORE
	return b


func _build_top() -> void:
	var top := HBoxContainer.new()
	_top = top
	top.set_anchors_preset(Control.PRESET_CENTER_TOP)
	top.position = Vector2(-460, 14)
	top.size = Vector2(920, 70)
	top.add_theme_constant_override("separation", 24)
	top.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(top)
	for side: String in ["mine", "theirs"]:
		var col := VBoxContainer.new()
		col.mouse_filter = Control.MOUSE_FILTER_IGNORE
		var head := _label(_font_size, HORIZONTAL_ALIGNMENT_LEFT if side == "mine" else HORIZONTAL_ALIGNMENT_RIGHT)
		head.text = tr("MA FOREUSE") if side == "mine" else tr("FOREUSE ADVERSE")
		var bar := _bar(Color("#e8f6ff") if side == "mine" else Color("#ff6fd8"))
		bar.fill_mode = ProgressBar.FILL_BEGIN_TO_END if side == "mine" else ProgressBar.FILL_END_TO_BEGIN
		var info := _label(_font_size - 2, head.horizontal_alignment)
		col.add_child(head)
		col.add_child(bar)
		col.add_child(info)
		_bars[side] = bar
		_pct[side] = head
		_overflow[side] = info
		if side == "theirs":
			var mid := VBoxContainer.new()
			mid.custom_minimum_size = Vector2(220, 0)
			mid.mouse_filter = Control.MOUSE_FILTER_IGNORE
			_clock = _label(28, HORIZONTAL_ALIGNMENT_CENTER)
			_breach = _label(_font_size, HORIZONTAL_ALIGNMENT_CENTER)
			mid.add_child(_clock)
			mid.add_child(_breach)
			_boss_share = _label(_font_size - 2, HORIZONTAL_ALIGNMENT_CENTER)
			_boss_share.visible = false
			mid.add_child(_boss_share)
			top.add_child(mid)
		top.add_child(col)


func _build_sends() -> void:
	var box := VBoxContainer.new()
	box.set_anchors_preset(Control.PRESET_BOTTOM_RIGHT)
	box.position = Vector2(-330, -500)   # au-dessus de la barre de compétences (bas droite)
	box.size = Vector2(310, 300)
	box.alignment = BoxContainer.ALIGNMENT_END
	box.mouse_filter = Control.MOUSE_FILTER_IGNORE
	_root.add_child(box)
	_menu = VBoxContainer.new()
	_menu.visible = false
	_menu.mouse_filter = Control.MOUSE_FILTER_IGNORE
	box.add_child(_menu)
	_curse = _label(_font_size + 2, HORIZONTAL_ALIGNMENT_RIGHT)
	_curse.visible = false
	box.add_child(_curse)
	_rancune = _label(_font_size + 2, HORIZONTAL_ALIGNMENT_RIGHT)
	box.add_child(_rancune)


## Clés de traduction (assets/i18n/*.po) des envois et des refus.
const NAMES := {"pack": "pvp.send.pack", "barrage": "pvp.send.barrage", "petards": "pvp.send.petards",
	"wall": "pvp.send.wall", "champion": "pvp.send.champion", "curse_fog": "pvp.send.curse_fog",
	"curse_heavy": "pvp.send.curse_heavy", "gift": "pvp.send.gift", "miniboss": "pvp.send.miniboss"}
const REASONS := {"locked": "pvp.refuse.locked", "funds": "pvp.refuse.funds", "cap": "pvp.refuse.cap", "full": "pvp.refuse.full",
	"cooldown": "pvp.refuse.cooldown", "unknown": "pvp.refuse.unknown", "active": "pvp.refuse.active"}


func _team() -> String:
	return str(director.call("local_team_now")) if director != null else "rouge"


func _process(delta: float) -> void:
	if director == null or not is_instance_valid(director):
		return
	var mine := _team()
	var theirs := "bleu" if mine == "rouge" else "rouge"
	# seuil en vigueur : il baisse pendant la mort subite (`DebordementRules.overflow_threshold`)
	var threshold := ceili(float(director.call("overflow_threshold_now")))
	for side: String in ["mine", "theirs"]:
		var team := mine if side == "mine" else theirs
		var f: Node = director.call("foreuse", team)
		if f == null:
			continue
		var r := float(f.call("ratio"))
		(_bars[side] as ProgressBar).value = r
		(_pct[side] as Label).text = (tr("MA FOREUSE  %d %%") if side == "mine" else tr("%d %%  FOREUSE ADVERSE")) % roundi(r * 100.0)
		var n := float(director.call("weighted_alive", team))
		var over := n > float(threshold)
		(_overflow[side] as Label).text = (tr("DÉBORDE !") + " " if over else "") + tr("%d / %d monstres") % [roundi(n), threshold]
		(_overflow[side] as Label).add_theme_color_override("font_color", Color("#ffb14a") if over else Color(0.85, 0.87, 0.9))
	var t := float(director.call("clock"))
	_clock.text = "%d:%02d" % [int(t) / 60, int(t) % 60]
	var left := float(director.call("breach_seconds_left"))
	if bool(director.call("breach_open")):
		_breach.text = tr("BRÈCHES OUVERTES  %d s") % ceili(left)
		_breach.add_theme_color_override("font_color", Color("#e8f6ff"))
	else:
		var boss_next := int(director.call("next_breach_has_boss")) >= 0
		_breach.text = (tr("Brèches + BOSS dans %d:%02d") if boss_next else tr("Brèches dans %d:%02d")) \
			% [int(left) / 60, int(left) % 60]
		_breach.add_theme_color_override("font_color", Color(0.75, 0.78, 0.82))
	_update_boss_share(mine, theirs)
	_rancune.text = tr("RANCUNE  %d    [B] envois") % int(float(director.call("rancune", mine)))
	_refresh_curse(mine)
	if _menu_open:
		_refresh_menu()
	if _banner_t > 0.0:
		_banner_t -= delta
		_banner.modulate.a = clampf(_banner_t, 0.0, 1.0)
		if _banner_t <= 0.0:
			_banner.visible = false


func _refresh_menu() -> void:
	var entries: Array = director.call("menu_entries", _team())
	while _menu_rows.size() < entries.size():
		var l := _label(_font_size, HORIZONTAL_ALIGNMENT_RIGHT)
		_menu.add_child(l)
		_menu_rows.append(l)
	_cursor = clampi(_cursor, 0, maxi(entries.size() - 1, 0))
	var t := float(director.call("clock"))
	for i in _menu_rows.size():
		var row := _menu_rows[i]
		row.visible = i < entries.size()
		if not row.visible:
			continue
		var e: Dictionary = entries[i]
		var name_k := tr(str(NAMES.get(str(e["kind"]), str(e["kind"]))))
		var label := tr("%d. %s ×%d — %d") % [i + 1, name_k, int(e["units"]), int(e["price"])] if int(e["units"]) > 0 \
			else tr("%d. %s — %d") % [i + 1, name_k, int(e["price"])]
		if str(e["reason"]) == "active":
			label += "  " + tr(str(REASONS["active"]))
		if str(e["reason"]) == "locked":
			var wait := maxf(0.0, float(e["unlock_s"]) - t)
			label += tr("  (dans %d:%02d)") % [int(wait) / 60, int(wait) % 60]
		row.text = ("▶ " if i == _cursor else "") + label
		row.add_theme_color_override("font_color", Color("#e8f6ff") if bool(e["ok"]) else Color(0.55, 0.57, 0.6))


func _unhandled_input(event: InputEvent) -> void:
	if director == null or event.is_echo():
		return
	if InputMap.has_action(ACTION) and event.is_action_pressed(ACTION):
		_menu_open = not _menu_open
		_menu.visible = _menu_open
		get_viewport().set_input_as_handled()
		return
	if not _menu_open:
		return
	if event is InputEventKey and event.pressed:
		var k := (event as InputEventKey).physical_keycode
		if k >= KEY_1 and k <= KEY_9:
			_send_index(int(k - KEY_1))
			get_viewport().set_input_as_handled()
		elif k == KEY_UP:
			_cursor -= 1
			get_viewport().set_input_as_handled()
		elif k == KEY_DOWN:
			_cursor += 1
			get_viewport().set_input_as_handled()
		elif k == KEY_ENTER or k == KEY_KP_ENTER:
			_send_index(_cursor)
			get_viewport().set_input_as_handled()
	elif event is InputEventJoypadButton and event.pressed:
		var b := (event as InputEventJoypadButton).button_index
		if b == JOY_BUTTON_DPAD_UP:
			_cursor -= 1
		elif b == JOY_BUTTON_DPAD_DOWN:
			_cursor += 1
		elif b == JOY_BUTTON_A:
			_send_index(_cursor)
		else:
			return
		get_viewport().set_input_as_handled()


func _send_index(i: int) -> void:
	var entries: Array = director.call("menu_entries", _team())
	if i < 0 or i >= entries.size():
		return
	director.call("request_send", _team(), str((entries[i] as Dictionary)["kind"]))


func _show_banner(text: String, seconds := 3.0) -> void:
	_banner.text = tr(text)
	_banner.visible = true
	_banner_t = seconds
	_banner.modulate.a = 1.0


func _on_breaches(open: bool, warn: bool) -> void:
	if open:
		_show_banner(tr("LES BRÈCHES S'OUVRENT — envahissez, défendez !"))
	elif warn:
		_show_banner(tr("Brèches dans 10 secondes"))
	else:
		_show_banner(tr("Brèches fermées — retour dans votre moitié"))


func _on_send_launched(team: String, kind: String, units: int) -> void:
	var name_k := tr(str(NAMES.get(kind, kind)))
	if team == _team():
		_show_banner(tr("%s envoyé chez l'adversaire") % name_k, 2.0)
	elif kind == "gift":
		_show_banner(tr("Un cadeau de l'adversaire est arrivé chez vous…"), 3.0)
	elif units <= 0:
		pass   # malédiction : bandeau de `_on_curse_changed`
	else:
		_show_banner(tr("L'adversaire vous envoie : %s ×%d") % [name_k, units], 2.5)


func _on_send_resolved(team: String, kind: String, ok: bool, reason: String) -> void:
	if ok or team != _team():
		return
	_show_banner(tr(str(NAMES.get(kind, kind))) + " : " + tr(str(REASONS.get(reason, reason))), 1.5)


func _update_boss_share(mine: String, theirs: String) -> void:
	var cb: Node = director.get("centre_boss")
	var on := cb != null and bool(cb.call("alive"))
	_boss_share.visible = on
	if _top != null:
		_top.position.y = move_toward(_top.position.y, 104.0 if on else 14.0, 12.0)
	if not on:
		return
	var dmg: Dictionary = cb.get("damage")
	var total := maxf(float(dmg.get(mine, 0.0)) + float(dmg.get(theirs, 0.0)), 1.0)
	var me := roundi(100.0 * float(dmg.get(mine, 0.0)) / total)
	_boss_share.text = tr("BOSS  nous %d %%  ·  eux %d %%") % [me, 100 - me if float(dmg.get(theirs, 0.0)) > 0.0 else 0]
	_boss_share.add_theme_color_override("font_color", Color("#e8f6ff") if me >= 50 else Color("#ff6fd8"))


func _on_boss_appeared(boss: Node, _slot: int) -> void:
	var data: Dictionary = boss.get("boss")
	_show_banner(tr("%s surgit dans la fosse — le plus de dégâts l'emporte") % tr(str(data.get("name", "hud.boss"))), 4.0)


func _on_boss_defeated(winner: String, _damage: Dictionary, reward: Dictionary) -> void:
	if winner == "":
		return
	if winner == _team():
		_show_banner(tr("BOSS REMPORTÉ  +%d Rancune · offre de boss · Foreuse +%d %%")
			% [int(float(reward.get("rancune", 0.0))), roundi(100.0 * float(reward.get("repair", 0.0)))], 4.0)
	else:
		_show_banner(tr("L'adversaire remporte le boss"), 3.0)


func _on_decided(winner: String, _reason: String) -> void:
	if winner == "":
		_show_banner(tr("ÉGALITÉ"), 6.0)
	else:
		_show_banner(tr("VICTOIRE") if winner == _team() else tr("DÉFAITE — votre Foreuse est tombée"), 6.0)


## Malédiction posée ou levée : bandeau « Maudits par l'adversaire » chez l'équipe visée.
func _on_curse_changed(team: String, kind: String, active: bool, _sender: String) -> void:
	if team != _team():
		return
	if active:
		_show_banner(tr("Maudits par l'adversaire : %s") % tr(str(NAMES.get(kind, kind))), 3.0)


func _refresh_curse(mine: String) -> void:
	var parts: Array[String] = []
	for kind: String in ["curse_fog", "curse_heavy"]:
		if bool(director.call("curse_active", mine, kind)):
			parts.append(tr("%s %d s") % [tr(str(NAMES.get(kind, kind))), ceili(float(director.call("curse_seconds_left", mine, kind)))])
	_curse.visible = not parts.is_empty()
	if _curse.visible:
		_curse.text = tr("MAUDITS — %s") % "  ·  ".join(parts)
		_curse.add_theme_color_override("font_color", Color(str(director.call("team_color", "bleu" if mine == "rouge" else "rouge"))))


## Cadeau ouvert ou explosé chez mon équipe.
func _on_gift_resolved(team: String, outcome: Dictionary, exploded: bool) -> void:
	if team != _team():
		return
	if exploded:
		_show_banner(tr("Le cadeau ignoré a explosé !"), 2.5)
	elif outcome.has("gold"):
		_show_banner(tr("Cadeau : +%d or") % int(outcome["gold"]), 2.5)
	else:
		_show_banner(tr("Cadeau piégé : %d Pétards !") % int(outcome.get("petards", 0)), 2.5)
