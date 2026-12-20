extends CanvasLayer
## Interface du Débordement (GDD multijoueur-pvp.md D2, D5, D6), allégée le 2026-12-17 (HUD PvP v2, liste finale du
## juge extérieur, `/mnt/project-files/hud-pvp-v2/critique.md`) au style du HUD de combat v3 du même écran. Elle
## assemble trois vues dessinées (`src/ui/pvp/`) :
## - `pvp_top_bar.gd` : un seul chrono au centre (horloge, ou grand « 45 s » de Brèche), Fanaux sans titre resserrés
##   vers l'horloge (PV + crémaillère de pression, « +n » quand la moitié déborde), une pastille par joueur dessous,
##   part des dégâts pendant le boss commun ;
## - `pvp_overlay.gd` : Rancune contre les capacités, malédictions près de la barre de vie, repères au-dessus des
##   héros, messages, plaque d'accord d'un allié ;
## - `pvp_sends_menu.gd` : rangée basse des envois sous le réticule (touche « Envois de monstres », B / R3).
## Messages : `pvp_message_feed.gd`, une file par zone d'écran (rien ne se chevauche). Débordement : une ligne courte en
## haut, une fois (anti-rebond `messages.overflow_rearm_s`), puis la crémaillère rouge, le « +n » et le son.
## Équipes : écusson + froid de l'arène = allié, losange + chaud de l'arène = adversaire (`pvp.json > colors`).
## Menu : ← → (ou croix) choisit l'envoi, ↑ ↓ l'affixe du Champion, Entrée / A envoie, 1 à 9 envoie directement.
## Lit le directeur du mode (`debordement_director.gd`) ; n'écrit dans la partie que par `request_send`,
## `confirm_send` et `cancel_pending`. En PvP, masque du HUD de combat ce qui n'a pas de sens ici : numéro de vague,
## panneau des touches, fiches coop.

const GameData := preload("res://src/core/game_data.gd")
const Roster := preload("res://src/gameplay/player/hero_roster.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Model := preload("res://src/ui/pvp/pvp_hud_model.gd")
const Feed := preload("res://src/ui/pvp/pvp_message_feed.gd")
const TopBar := preload("res://src/ui/pvp/pvp_top_bar.gd")
const Overlay := preload("res://src/ui/pvp/pvp_overlay.gd")
const SendsMenu := preload("res://src/ui/pvp/pvp_sends_menu.gd")
const Guide := preload("res://src/ui/pvp/pvp_guide_model.gd")

const ACTION := &"pvp_sends"
## Clés de traduction (assets/i18n/*.po) des envois et des refus.
const NAMES := {"pack": "pvp.send.pack", "barrage": "pvp.send.barrage", "petards": "pvp.send.petards",
	"wall": "pvp.send.wall", "champion": "pvp.send.champion", "curse_fog": "pvp.send.curse_fog",
	"curse_heavy": "pvp.send.curse_heavy", "gift": "pvp.send.gift", "miniboss": "pvp.send.miniboss"}
## Nœuds du HUD de combat masqués en PvP (enfants de sa racine `HudRoot`).
const HIDDEN_ROOT_NODES := ["ControlsPlate", "WaveRule", "WaveVeil", "HudAllies"]

## Directeur du mode (posé par le directeur de vagues avant l'entrée dans l'arbre).
var director: Node
## Réglages `hud.json > pvp_hud`.
var cfg: Dictionary = {}
## File des messages par zone (lue par les tests).
var feed: RefCounted
var top: Control
var overlay: Control
var menu: Control

var _root: Control
var _menu_open := false
var _cursor := 0
var _affix := ""
var _enemy_over := false
var _mine_over := false
## Dernière entrée vue : manette (vrai) ou clavier (faux) ; choisit le libellé des touches affichées.
var _pad := false
var _marker_t := 0.0
var _markers: Array = []
var _quiet_t := 0.0
## Première partie guidée (lot 8) : consignes montrées une seule fois par profil (`pvp_guide_model.gd`).
var guide: RefCounted
## Horloge du mode à la dernière annonce d'un mini-boss dans MA moitié (−INF = jamais) : déclenche sa consigne.
var _miniboss_in_t := -INF
## Horloge du mode à laquelle ce mini-boss sort de terre (−INF = aucun en route) : compte à rebours du bandeau.
var _miniboss_due := -INF
## Sons du mode (lot 8) : secondes avant le prochain avertisseur de Fanal, et seuil de PV déjà signalé.
var _danger_t := 0.0
var _low_hp_warned := false
## Horloge du HUD (s) et dernières annonces du débordement (la nôtre, la leur) : anti-rebond de la ligne.
var _hud_t := 0.0
var _announce_bottom := 0.0   # bas des annonces du HUD de combat (« VAGUE 1 »…), lissé : les lignes du centre passent dessous
var _overflow_shown := -INF
var _enemy_overflow_shown := -INF


func _ready() -> void:
	layer = 6
	name = "DebordementHud"
	if GameData.get_state() == GameData.State.NOT_LOADED:
		GameData.load_all()
	cfg = GameData.get_domain("hud").get("pvp_hud", {})
	feed = Feed.new(cfg.get("messages", {}))
	_root = Control.new()
	_root.name = "Root"
	_root.set_anchors_preset(Control.PRESET_FULL_RECT)
	_root.mouse_filter = Control.MOUSE_FILTER_IGNORE
	add_child(_root)
	overlay = Overlay.new()
	overlay.set("cfg", cfg)
	overlay.set("feed", feed)
	_root.add_child(overlay)
	top = TopBar.new()
	top.set("cfg", cfg)
	_root.add_child(top)
	menu = SendsMenu.new()
	menu.set("cfg", cfg)
	_root.add_child(menu)
	if director == null:
		return
	director.connect("breaches_changed", _on_breaches)
	director.connect("sudden_death_started", func() -> void:
		feed.call("push", "sudden", tr("pvp.msg.sudden"), tr("pvp.msg.sudden_sub")))
	director.connect("send_launched", _on_send_launched)
	director.connect("send_resolved", _on_send_resolved)
	director.connect("decided", _on_decided)
	director.connect("curse_changed", _on_curse_changed)
	director.connect("gift_resolved", _on_gift_resolved)
	director.connect("send_pending_changed", _on_pending_changed)
	director.connect("send_affix_announced", _on_affix_announced)
	if director.has_signal("miniboss_incoming"):
		director.connect("miniboss_incoming", _on_miniboss_incoming)
	var profile := get_node_or_null("/root/ProfileService")
	guide = Guide.new(cfg.get("guide", {}), profile.call("guides_seen") if profile != null else [])
	director.connect("rancune_gained", func(team: String, amount: float) -> void:
		if team == _team():
			overlay.call("show_gain", amount))
	var cb: Node = director.get("centre_boss")
	if cb != null:
		cb.connect("appeared", _on_boss_appeared)
		cb.connect("defeated", _on_boss_defeated)
		cb.connect("withdrew", func() -> void: feed.call("push", "boss", tr("pvp.msg.boss_withdrew")))


func _team() -> String:
	return str(director.call("local_team_now")) if director != null else "rouge"


func _send_name(kind: String) -> String:
	return tr(str(NAMES.get(kind, kind)))


func _colors() -> Dictionary:
	var mine := _team()
	return {"ally": Color(str(director.call("team_color", mine))), "enemy": Color(str(director.call("team_color", Rules.other(mine))))}


func _local_hero() -> Node3D:
	var server: Node = director.get("server")
	if not is_instance_valid(server):
		return null
	for h: Variant in server.call("heroes"):
		if is_instance_valid(h) and bool((h as Node).get("is_local")):
			return h as Node3D
	return null


func _local_slot() -> int:
	var h := _local_hero()
	return int(h.get("slot")) if h != null and h.get("slot") != null else 0


func _process(delta: float) -> void:
	if director == null or not is_instance_valid(director):
		return
	_fit_root()
	var mine := _team()
	var theirs := Rules.other(mine)
	var colors := _colors()
	var deb: Dictionary = director.get("deb")
	var threshold := float(director.call("overflow_threshold_now"))
	var sides := {}
	for side: String in ["mine", "theirs"]:
		var team := mine if side == "mine" else theirs
		var f: Node = director.call("fanal", team)
		sides[side] = {"ratio": float(f.call("ratio")) if is_instance_valid(f) else 0.0,
			"notches": Rules.pressure_notches(float(director.call("weighted_alive", team)), threshold, deb)}
	var cb: Node = director.get("centre_boss")
	var boss_on := cb != null and bool(cb.call("alive"))
	var dmg: Dictionary = cb.get("damage") if boss_on else {}
	var t := float(director.call("clock"))
	_hud_t += delta
	var roster := _roster(mine)
	top.set("state", {"clock": t, "sudden": bool(director.get("sudden")), "breach_open": bool(director.call("breach_open")),
		"breach_warn": bool((director.get("_breach") as Dictionary).get("warn", false)),
		"breach_left": float(director.call("breach_seconds_left")), "boss_next": int(director.call("next_breach_has_boss")),
		"boss_on": boss_on, "boss_share": Model.boss_share(float(dmg.get(mine, 0.0)), float(dmg.get(theirs, 0.0))),
		"boss_touched": float(dmg.get(mine, 0.0)) + float(dmg.get(theirs, 0.0)) > 0.0,
		"mine": sides["mine"], "theirs": sides["theirs"], "ally": colors["ally"], "enemy": colors["enemy"],
		"compact": 1.0 if boss_on else 0.0, "roster": roster})
	_update_overflow(sides)
	_update_danger(delta, float((sides["mine"] as Dictionary)["ratio"]))
	_update_miniboss_banner(t)
	var pending: Dictionary = director.call("pending_send", mine)
	var entries := _entries(mine, deb)
	var bank := float(director.call("rancune", mine))
	_update_guide(delta, {"clock": t, "pressure": float(director.call("pressure", mine)),
		"affordable": entries.any(func(e: Dictionary) -> bool: return bool(e.get("ok", false))),
		"breach_open": bool(director.call("breach_open")), "boss_on": boss_on, "sudden": bool(director.get("sudden")),
		"miniboss_in": t - _miniboss_in_t < float((cfg.get("guide", {}) as Dictionary).get("miniboss_window_s", 6.0)),
		"busy": bool(director.get("finished"))})
	_marker_t -= delta
	if _marker_t <= 0.0:
		_marker_t = float((cfg.get("markers", {}) as Dictionary).get("refresh_s", 0.1))
		_refresh_visibility()
	var combat := _combat_rects()
	var slide := float((cfg.get("messages", {}) as Dictionary).get("announce_slide_px_s", 400.0))
	_announce_bottom = move_toward(_announce_bottom, float(combat["announce_bottom"]), slide * delta)
	overlay.set("state", {"rancune": bank, "next": Model.next_cost(entries, t), "key": _key_label(), "curses": _curse_chips(mine),
		"affordable": entries.any(func(e: Dictionary) -> bool: return bool(e.get("ok", false))),
		"menu_open": _menu_open, "ally": colors["ally"], "enemy": colors["enemy"],
		"markers": _marker_points(mine), "breach_open": bool(director.call("breach_open")),
		"stack_bottom": float(top.call("stack_bottom")), "compact": 1.0 if boss_on else 0.0,
		"confirm": _confirm_state(pending, t), "skills_rect": combat["skills"], "vitals_rect": combat["vitals"],
		"menu_top": (menu.call("bounds") as Rect2).position.y if _menu_open else 0.0, "announce_bottom": _announce_bottom})
	_cursor = clampi(_cursor, 0, maxi(entries.size() - 1, 0))
	menu.set("entries", entries)
	menu.set("cursor", _cursor)
	menu.set("affix", selected_affix())
	menu.set("now", t)
	menu.set("rancune", bank)
	menu.set("cold", colors["ally"])
	menu.set("warm", colors["enemy"])
	menu.set("hints", {"send": _send_key(), "affix": tr("pvp.key.affix")})
	menu.set("pending_left", maxf(float(pending.get("until", t)) - t, 0.0) if not pending.is_empty() else 0.0)
	var open_s := maxf(float((cfg.get("menu", {}) as Dictionary).get("open_s", 0.18)), 0.01)
	menu.set("open_amount", move_toward(float(menu.get("open_amount")), 1.0 if _menu_open else 0.0, delta / open_s))
	menu.queue_redraw()
	feed.call("tick", delta)
	_quiet_t -= delta
	if _quiet_t <= 0.0:
		_quiet_t = 0.5
		_quiet_combat_hud()


## Les vues sont dessinées pour un écran de `ref_height_px` (1080) de haut : la racine est mise à l'échelle de la
## fenêtre, pour que rien ne se chevauche à 900 px ni ne flotte à 1440 px.
func _fit_root() -> void:
	var view := get_viewport().get_visible_rect().size
	var k := maxf(view.y / maxf(float(cfg.get("ref_height_px", 1080.0)), 1.0), 0.01)
	if float(cfg.get("ref_height_px", 0.0)) <= 0.0:
		k = 1.0   # 0 = même échelle que le HUD de combat (défaut)
	_root.set_anchors_preset(Control.PRESET_TOP_LEFT)
	_root.scale = Vector2(k, k)
	_root.position = Vector2.ZERO
	_root.size = view / k
	for c: Control in [overlay, top, menu]:
		c.set_anchors_preset(Control.PRESET_TOP_LEFT)
		c.position = Vector2.ZERO
		c.size = _root.size


## Entrées du menu du directeur, avec le nom, l'effet en une ligne et les libellés d'affixe (textes traduits).
func _entries(team: String, deb: Dictionary) -> Array:
	var out: Array = director.call("menu_entries", team)
	var affix_data: Dictionary = (GameData.get_domain("enemies").get("elite", {}) as Dictionary).get("affixes", {})
	for e: Dictionary in out:
		var kind := str(e["kind"])
		e["name"] = _send_name(kind)
		var labels := {}
		for a: Variant in e.get("affixes", []):
			labels[str(a)] = tr(str((affix_data.get(str(a), {}) as Dictionary).get("label", str(a))))
		e["affix_labels"] = labels
		e["effect"] = _effect(kind, e, deb, labels)
	return out


func _effect(kind: String, e: Dictionary, deb: Dictionary, labels: Dictionary) -> String:
	var curse: Dictionary = (deb.get("curses", {}) as Dictionary).get(kind, {})
	var gift: Dictionary = deb.get("gift", {})
	return tr("pvp.effect." + kind).format({"n": int(e.get("units", 0)), "s": int(float(curse.get("duration_s", gift.get("fuse_s", 0.0)))),
		"pct": roundi((1.0 - float(curse.get("move_mult", 1.0))) * 100.0), "affix": str(labels.get(selected_affix(), "")),
		"petards": int(gift.get("petards", 0))})


## Affixe choisi pour le Champion (le premier permis tant que le joueur n'a rien choisi).
func selected_affix() -> String:
	return Rules.send_affix("champion", _affix, director.get("deb")) if director != null else ""


func _key_label() -> String:
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.has_method("binding_label"):
		return str(settings.call("binding_label", String(ACTION), "kb"))
	return "B"


## Malédictions qui pèsent sur mon équipe : [{kind, text}] (« Brouillard  12 s »), posées près de la barre de vie.
func _curse_chips(mine: String) -> Array:
	var out: Array = []
	for kind: String in ["curse_fog", "curse_heavy"]:
		if bool(director.call("curse_active", mine, kind)):
			out.append({"kind": kind, "text": tr("pvp.hud.curse_chip").format({"curse": _send_name(kind),
				"s": ceili(float(director.call("curse_seconds_left", mine, kind)))})})
	return out


## Places du HUD de combat (dans le repère de la racine du HUD PvP) : biseau de la capacité la plus à gauche et barre
## de vie. Rect2() quand le HUD de combat n'est pas là (les vues prennent alors leur place par défaut).
func _combat_rects() -> Dictionary:
	var out := {"skills": Rect2(), "vitals": Rect2(), "announce_bottom": 0.0}
	var hud := get_parent().get_node_or_null(^"HUD") if get_parent() != null else null
	if hud == null:
		return out
	var k := maxf(_root.scale.x, 0.01)
	var icons: Variant = hud.get("icons")
	if icons is Dictionary:
		var best := Rect2()
		for ic: Variant in (icons as Dictionary).values():
			if ic is Control and (ic as Control).is_visible_in_tree():
				var gr := (ic as Control).get_global_rect()
				if gr.size.x > 1.0 and (best.size.x <= 0.0 or gr.position.x < best.position.x):
					best = Rect2(gr.position / k, Vector2(gr.size.x, gr.size.x) / k)   # le biseau est carré, la touche dessous
		out["skills"] = best
	var bar := hud.get("health_bar") as Control
	if bar != null and bar.is_visible_in_tree():
		var gr := bar.get_global_rect()
		out["vitals"] = Rect2(gr.position / k, gr.size / k)
	# annonces affichées par le HUD de combat (vague, boss…) : lues, jamais déplacées (le HUD solo ne change pas)
	if hud.has_method("announce_rows"):
		for row: Dictionary in hud.call("announce_rows"):
			for key: String in ["plate", "sub"]:
				var c := row.get(key) as Control
				if c != null and c.is_visible_in_tree() and c.modulate.a > 0.05 and (key == "plate" or (c as Label).text != ""):
					out["announce_bottom"] = maxf(float(out["announce_bottom"]), c.get_global_rect().end.y / k)
	return out


## Première partie guidée : la consigne que le modèle rend s'affiche dans la zone « guide » (colonne de gauche), un
## son discret l'accompagne, et son drapeau part au profil tout de suite (elle ne reviendra plus, même si la partie
## est quittée avant la fin).
func _update_guide(delta: float, ctx: Dictionary) -> void:
	if guide == null or bool(guide.call("done")):
		return
	var hint: Dictionary = guide.call("tick", delta, ctx)
	if hint.is_empty():
		return
	var e: Dictionary = feed.call("push", "guide", guide_text(hint), tr("pvp.guide.title"), {"id": str(hint.get("id", ""))})
	if not e.is_empty() and float(hint.get("seconds", 0.0)) > 0.0:
		e["seconds"] = float(hint["seconds"])   # durée propre à la consigne
		e["left"] = float(hint["seconds"])
	_play(str((cfg.get("guide", {}) as Dictionary).get("sound", "")))
	var profile := get_node_or_null("/root/ProfileService")
	if profile != null:
		profile.call("mark_guide_seen", Guide.flag_of(str(hint.get("id", ""))))


## Texte d'une consigne : sa clé de traduction, avec {key} = la touche du menu des envois (clavier ou manette).
func guide_text(hint: Dictionary) -> String:
	return tr(str(hint.get("text", ""))).format({"key": _menu_key()})


## Touche du menu des envois selon la dernière entrée vue (clavier ou manette).
func _menu_key() -> String:
	var settings := get_node_or_null("/root/Settings")
	if settings != null and settings.has_method("binding_label"):
		var label := str(settings.call("binding_label", String(ACTION), "pad" if _pad else "kb"))
		if label != "":
			return label
	return _key_label()


func _play(sound: String) -> void:
	if sound != "":
		Audio.play(sound)


## Fanal en danger (lot 8) : avertisseur quand notre moitié se met à déborder, répété toutes les `danger_repeat_s`
## tant qu'elle déborde, et une fois quand le Fanal passe sous `danger_hp_ratio` de ses PV.
func _update_danger(delta: float, hp_ratio: float) -> void:
	var c: Dictionary = cfg.get("sounds", {})
	_danger_t -= delta
	var low := hp_ratio > 0.0 and hp_ratio <= float(c.get("danger_hp_ratio", 0.25))
	if (_mine_over and _danger_t <= 0.0) or (low and not _low_hp_warned):
		_danger_t = maxf(float(c.get("danger_repeat_s", 6.0)), 1.0)
		_play(str(c.get("danger", "")))
	_low_hp_warned = low
	if not _mine_over:
		_danger_t = minf(_danger_t, 0.0)   # prête pour le prochain débordement


## Débordement : une ligne courte en haut (`messages.kinds.overflow`, 2 s), une seule fois tant que la pression oscille
## autour du seuil (`messages.overflow_rearm_s`) ; ensuite la crémaillère rouge, le « +n » et le son de danger restent.
## Pas de bandeau au centre ni de liseré rouge : celui-ci se confondait avec l'alerte de vie basse du HUD de combat.
func _update_overflow(sides: Dictionary) -> void:
	var n: Dictionary = (sides["mine"] as Dictionary)["notches"]
	var over := bool(n["overflowing"])
	var rearm := float((cfg.get("messages", {}) as Dictionary).get("overflow_rearm_s", 12.0))
	if Model.overflow_line_due(over, _mine_over, _hud_t, _overflow_shown, rearm):
		_overflow_shown = _hud_t
		feed.call("push", "overflow", tr("pvp.msg.overflow_line"), "", {"tone": "alert"})
	_mine_over = over
	var their_over := bool(((sides["theirs"] as Dictionary)["notches"] as Dictionary)["overflowing"])
	if Model.overflow_line_due(their_over, _enemy_over, _hud_t, _enemy_overflow_shown, rearm):
		_enemy_overflow_shown = _hud_t
		feed.call("push", "enemy_overflow", tr("pvp.msg.enemy_overflow"), "", {"tone": "enemy"})
	_enemy_over = their_over


## Vrai si l'envoi en attente `pending` a été demandé par un allié (c'est à ce poste de confirmer).
func _asked_by_ally(pending: Dictionary) -> bool:
	return not pending.is_empty() and int(pending["by"]) != 0 and int(pending["by"]) != _local_slot()


## Demande de confirmation à afficher au centre bas ({} si aucune) : texte, touche (seulement si c'est à ce poste de
## confirmer) et part du temps restant.
func _confirm_state(pending: Dictionary, t: float) -> Dictionary:
	if pending.is_empty():
		return {}
	var span := maxf(float(pending["until"]) - float(pending["asked_at"]), 0.01)
	var ask := _asked_by_ally(pending)
	return {"text": tr("pvp.msg.confirm_ask" if ask else "pvp.msg.confirm_wait").format({"send": _send_name(str(pending["kind"]))}),
		"key": _send_key() if ask else "", "ratio": clampf((float(pending["until"]) - t) / span, 0.0, 1.0)}


## Libellé de la touche « envoyer / confirmer » selon le périphérique qui vient de servir.
func _send_key() -> String:
	return tr("pvp.key.pad_send") if _pad else tr("pvp.key.kb_send")


func _roster(mine: String) -> Array:
	var server: Node = director.get("server")
	var rows: Array = []
	if not is_instance_valid(server):
		return rows
	var local := _local_hero()
	for ally: bool in [true, false]:
		for h: Variant in server.call("heroes"):
			if not is_instance_valid(h) or h == local:
				continue
			var team := str((h as Node).get("pvp_team"))
			if team == "" or (team == mine) != ally:
				continue
			rows.append({"name": _hero_name(h as Node), "ally": ally, "down": bool((h as Node).get("_dead")),
				"ratio": float((h as Node).get("health")) / maxf(float((h as Node).get("max_health")), 1.0)})
	return rows


## Nom court d'une pastille : le héros seul (le côté et la forme disent déjà l'équipe).
func _hero_name(h: Node) -> String:
	return str(Roster.data(str(h.get("hero_id"))).get("name", h.get("hero_id")))


func _hero_tag(h: Node) -> String:
	return tr("hud.ally.tag").format({"slot": int(h.get("slot")),
		"hero": str(Roster.data(str(h.get("hero_id"))).get("name", h.get("hero_id")))})


## Dix fois par seconde : héros à repérer ({hero, ally, name}) ; un adversaire que le décor cache est retiré (pas de
## vue à travers les murs, GDD D6 équité), un allié reste repéré.
func _refresh_visibility() -> void:
	_markers.clear()
	var server: Node = director.get("server")
	var cam := get_viewport().get_camera_3d()
	if not is_instance_valid(server) or cam == null:
		return
	var m: Dictionary = cfg.get("markers", {})
	var mine := _team()
	var local := _local_hero()
	var space := cam.get_world_3d().direct_space_state if cam.get_world_3d() != null else null
	for h: Variant in server.call("heroes"):
		if not is_instance_valid(h) or h == local or bool((h as Node).get("_dead")):
			continue
		var team := str((h as Node).get("pvp_team"))
		if team == "":
			continue
		if team != mine and local != null and (h as Node).has_method("hidden_from") and bool((h as Node).call("hidden_from", local)):
			continue   # P-Furtif (Cape de fumée) : ni losange ni barre de vie d'un adversaire furtif hors de portée
		var head := (h as Node3D).global_position + Vector3(0.0, float(m.get("height_m", 2.55)), 0.0)
		if team != mine and space != null:
			var q := PhysicsRayQueryParameters3D.create(cam.global_position, head - Vector3(0.0, 1.2, 0.0), int(m.get("occlusion_mask", 1)))
			var exclude: Array[RID] = []
			for body: Variant in [h, local]:
				if body is CollisionObject3D:
					exclude.append((body as CollisionObject3D).get_rid())
			q.exclude = exclude
			var hit := space.intersect_ray(q)
			if not hit.is_empty() and not (hit.get("collider") is CharacterBody3D):
				continue
		_markers.append({"hero": h, "ally": team == mine, "name": _hero_tag(h as Node)})


func _marker_points(_mine: String) -> Array:
	var out: Array = []
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return out
	var m: Dictionary = cfg.get("markers", {})
	var margin := float(m.get("margin_px", 48.0))
	var view := _root.size
	for e: Dictionary in _markers:
		var h: Variant = e["hero"]
		if not is_instance_valid(h):
			continue
		var head := (h as Node3D).global_position + Vector3(0.0, float(m.get("height_m", 2.55)), 0.0)
		if cam.is_position_behind(head):
			continue
		var p := cam.unproject_position(head) / maxf(_root.scale.x, 0.01)
		if p.x < -margin or p.x > view.x + margin or p.y < -margin or p.y > view.y + margin:
			continue
		out.append({"pos": Vector2(clampf(p.x, margin, view.x - margin), clampf(p.y, margin, view.y - margin)),
			"ally": e["ally"], "name": e["name"],
			"ratio": float((h as Node).get("health")) / maxf(float((h as Node).get("max_health")), 1.0)})
	return out


## En PvP, le HUD de combat se tait là où il parlerait d'autre chose : numéro de vague (« Vague 1 / 999 » : valeur de
## partie sans fin), panneau des touches, fiches coop (remplacées par les fiches d'équipe) et noms 3D des héros.
func _quiet_combat_hud() -> void:
	var hud := get_parent().get_node_or_null(^"HUD") if get_parent() != null else null
	if hud == null:
		return
	var wave := hud.get("wave_label") as CanvasItem
	if wave != null:
		wave.visible = false
		wave.self_modulate.a = 0.0   # le mode boss du HUD de combat le rallume : il reste transparent
	# chronomètre du HUD de combat (« reste 0:51 ») et alerte coop « allié à terre » : l'horloge du mode et les fiches
	# d'équipe les remplacent (même place en haut au centre)
	for child: Node in hud.find_children("*", "", true, false) + hud.get_parent().get_children():
		for prop: String in ["_clock", "_allies_label"]:
			var label := child.get(prop) as CanvasItem
			if label != null:
				label.self_modulate.a = 0.0
	var root := hud.get("root") as Node
	for n: String in HIDDEN_ROOT_NODES:
		var node := (root.find_child(n, true, false) if root != null else null) as CanvasItem
		if node == null:
			node = hud.find_child(n, true, false) as CanvasItem
		if node != null:
			node.visible = false
			node.set_process(false)
	# flèches des monstres hors champ : en encre, l'orange se lirait comme la couleur de l'adversaire
	for child: Node in hud.find_children("*", "", true, false):
		if child.get("pvp_arrow_color") != null:
			child.set("pvp_arrow_color", Color(Color(str(cfg.get("ink", "#ede6d6"))), float(cfg.get("arrow_alpha", 0.8))))
	var server: Node = director.get("server")
	if is_instance_valid(server):
		for h: Variant in server.call("heroes"):
			var tag := (h as Node).get_node_or_null("AllyTag") as Node3D if is_instance_valid(h) else null
			if tag != null:
				tag.visible = false


# --- Menu d'envois ---------------------------------------------------------------------------------

## Ouvre ou ferme le menu d'envois.
func open_menu(on: bool) -> void:
	_menu_open = on


func is_menu_open() -> bool:
	return _menu_open


## Déplace le curseur de `step` envois (en boucle).
func move_cursor(step: int) -> void:
	_cursor = Model.cycle(_cursor, step, (director.call("menu_entries", _team()) as Array).size())


## Change l'affixe du Champion de `step` crans (en boucle) ; sans effet si l'envoi choisi n'a pas d'affixe.
func cycle_affix(step: int) -> void:
	var entries: Array = director.call("menu_entries", _team())
	if _cursor < 0 or _cursor >= entries.size():
		return
	var affixes: Array = (entries[_cursor] as Dictionary).get("affixes", [])
	if affixes.is_empty():
		return
	_affix = str(affixes[Model.cycle(affixes.find(selected_affix()), step, affixes.size())])


## Demande l'envoi choisi (ou confirme celui qu'un allié a demandé).
func send_selected() -> void:
	_send_index(_cursor)


func _send_index(i: int) -> void:
	var team := _team()
	var slot := _local_slot()
	var pending: Dictionary = director.call("pending_send", team)
	if not pending.is_empty() and int(pending["by"]) != slot and int(pending["by"]) != 0:
		director.call("confirm_send", team, slot)
		return
	var entries: Array = director.call("menu_entries", team)
	if i < 0 or i >= entries.size():
		return
	var kind := str((entries[i] as Dictionary)["kind"])
	director.call("request_send", team, kind, selected_affix() if kind == "champion" else "", slot)


func _unhandled_input(event: InputEvent) -> void:
	if director == null or event.is_echo():
		return
	if event is InputEventJoypadButton or (event is InputEventJoypadMotion and absf((event as InputEventJoypadMotion).axis_value) > 0.5):
		_pad = true
	elif event is InputEventKey or event is InputEventMouseButton:
		_pad = false
	# confirmation d'un allié : Entrée / A répond menu FERMÉ aussi (D5 : il n'a que quelques secondes)
	if _asked_by_ally(director.call("pending_send", _team())) and _is_send_press(event):
		director.call("confirm_send", _team(), _local_slot())
		get_viewport().set_input_as_handled()
		return
	if InputMap.has_action(ACTION) and event.is_action_pressed(ACTION):
		open_menu(not _menu_open)
		get_viewport().set_input_as_handled()
		return
	if not _menu_open:
		return
	var handled := true
	if event is InputEventKey and event.pressed:
		var k := (event as InputEventKey).physical_keycode
		if k >= KEY_1 and k <= KEY_9:
			_cursor = int(k - KEY_1)
			_send_index(_cursor)
		elif k == KEY_LEFT:
			move_cursor(-1)
		elif k == KEY_RIGHT:
			move_cursor(1)
		elif k == KEY_UP:
			cycle_affix(-1)
		elif k == KEY_DOWN:
			cycle_affix(1)
		elif k == KEY_ENTER or k == KEY_KP_ENTER:
			send_selected()
		elif k == KEY_ESCAPE:
			open_menu(false)
		else:
			handled = false
	elif event is InputEventJoypadButton and event.pressed:
		match (event as InputEventJoypadButton).button_index:
			JOY_BUTTON_DPAD_LEFT:
				move_cursor(-1)
			JOY_BUTTON_DPAD_RIGHT:
				move_cursor(1)
			JOY_BUTTON_DPAD_UP:
				cycle_affix(-1)
			JOY_BUTTON_DPAD_DOWN:
				cycle_affix(1)
			JOY_BUTTON_A:
				send_selected()
			JOY_BUTTON_B:
				open_menu(false)
			_:
				handled = false
	else:
		handled = false
	if handled:
		get_viewport().set_input_as_handled()


func _is_send_press(event: InputEvent) -> bool:
	if event is InputEventKey and event.pressed:
		var k := (event as InputEventKey).physical_keycode
		return k == KEY_ENTER or k == KEY_KP_ENTER
	return event is InputEventJoypadButton and event.pressed and (event as InputEventJoypadButton).button_index == JOY_BUTTON_A


# --- Messages --------------------------------------------------------------------------------------

func _on_breaches(open: bool, warn: bool) -> void:
	if open:
		feed.call("push", "breach_open", tr("pvp.msg.breach_open"))
	elif warn:
		var s := int(float(((director.get("deb") as Dictionary).get("breaches", {}) as Dictionary).get("warn_s", 10.0)))
		feed.call("push", "breach_warn", tr("pvp.msg.breach_warn").format({"s": s}))
	else:
		feed.call("push", "breach_closed", tr("pvp.msg.breach_closed"))


func _on_send_launched(team: String, kind: String, units: int) -> void:
	var name_k := _send_name(kind)
	if team == _team():
		feed.call("push", "send_out", tr("pvp.msg.send_out").format({"send": name_k}), "", {"tone": "ally"})
	elif kind == "gift":
		feed.call("push", "gift", tr("pvp.msg.gift_in"), "", {"tone": "enemy"})
	elif units > 0 and kind != "champion" and not Rules.send_is_miniboss(kind, director.get("deb")):
		feed.call("push", "send_in", tr("pvp.msg.send_in").format({"send": name_k, "n": units}), "", {"tone": "enemy"})
	if team != _team():
		_play(str((cfg.get("sounds", {}) as Dictionary).get("send_in", "")))   # envoi reçu, quel qu'il soit


## Mini-boss annoncé (lot 8) : bandeau sous l'horloge pour l'équipe visée (l'effet 3D montre où), et sa consigne.
func _on_miniboss_incoming(_sender: String, target: String, _pos: Vector3, delay_s: float) -> void:
	if target != _team():
		return
	_miniboss_in_t = float(director.call("clock"))
	_miniboss_due = _miniboss_in_t + delay_s
	_update_miniboss_banner(_miniboss_in_t)


## Bandeau du mini-boss : le compte à rebours suit l'horloge, et le bandeau tombe quand le monstre sort de terre.
func _update_miniboss_banner(t: float) -> void:
	if _miniboss_due == -INF:
		return
	if t >= _miniboss_due:
		_miniboss_due = -INF
		feed.call("remove_kind", "miniboss_in")
		return
	feed.call("hold", "miniboss_in", tr("pvp.msg.miniboss_in").format({"s": maxi(ceili(_miniboss_due - t), 1)}), "",
		{"tone": "enemy"})


## Champion : l'affixe est annoncé aux deux équipes (D5).
func _on_affix_announced(team: String, kind: String, affix: String) -> void:
	var data: Dictionary = (GameData.get_domain("enemies").get("elite", {}) as Dictionary).get("affixes", {})
	var label := tr(str((data.get(affix, {}) as Dictionary).get("label", affix)))
	if team != _team():
		feed.call("push", "send_in", tr("pvp.msg.champion_in").format({"send": _send_name(kind), "affix": label}), "", {"tone": "enemy"})
	else:
		feed.call("push", "send_out", tr("pvp.msg.champion_out").format({"send": _send_name(kind), "affix": label}), "", {"tone": "ally"})


func _on_send_resolved(team: String, kind: String, ok: bool, reason: String) -> void:
	if ok or team != _team():
		return
	feed.call("push", "refusal", tr("pvp.msg.refused").format({"send": _send_name(kind), "reason": tr(Model.reason_key(reason))}))


func _on_pending_changed(_team_name: String, _pending: Dictionary) -> void:
	pass   # la demande suit `pending_send` à chaque image (`_confirm_state`) : barre de temps exacte


func _on_boss_appeared(boss: Node, _slot: int) -> void:
	var data: Dictionary = boss.get("boss")
	feed.call("push", "boss", tr("pvp.msg.boss_appeared").format({"boss": tr(str(data.get("name", "hud.boss")))}))


func _on_boss_defeated(winner: String, _damage: Dictionary, reward: Dictionary) -> void:
	if winner == "":
		return
	if winner == _team():
		feed.call("push", "boss", tr("pvp.msg.boss_won").format({"rancune": int(float(reward.get("rancune", 0.0))),
			"repair": roundi(100.0 * float(reward.get("repair", 0.0)))}), "", {"tone": "ally"})
	else:
		feed.call("push", "boss", tr("pvp.msg.boss_lost"), "", {"tone": "enemy"})


func _on_decided(winner: String, _reason: String) -> void:
	feed.call("clear")
	open_menu(false)
	if winner == "":
		feed.call("push", "decided", tr("pvp.msg.draw"))
	elif winner == _team():
		feed.call("push", "decided", tr("pvp.msg.victory"), tr("pvp.msg.victory_sub"), {"tone": "ally"})
	else:
		feed.call("push", "decided", tr("pvp.msg.defeat"), tr("pvp.msg.defeat_sub"), {"tone": "enemy"})


## Malédiction posée sur mon équipe : message « Maudits par l'adversaire ».
func _on_curse_changed(team: String, kind: String, active: bool, _sender: String) -> void:
	if team == _team() and active:
		feed.call("push", "curse", tr("pvp.msg.cursed").format({"curse": _send_name(kind)}), "", {"tone": "enemy"})


## Cadeau ouvert ou explosé chez mon équipe.
func _on_gift_resolved(team: String, outcome: Dictionary, exploded: bool) -> void:
	if team != _team():
		return
	if exploded:
		feed.call("push", "gift", tr("pvp.msg.gift_exploded"), "", {"tone": "enemy"})
	elif outcome.has("gold"):
		feed.call("push", "gift", tr("pvp.msg.gift_gold").format({"n": int(outcome["gold"])}), "", {"tone": "ally"})
	else:
		feed.call("push", "gift", tr("pvp.msg.gift_petards").format({"n": int(outcome.get("petards", 0))}), "", {"tone": "enemy"})
