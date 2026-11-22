extends CanvasLayer
## Écran F3 du réseau (ADR-0015 point 13 ; plan multijoueur E17) : rôle, ping, perte, débits, taille des instantanés,
## entités, empreintes identiques ou différentes. Affichage seulement (règle UI) : lit `NetSession.net_stats`, mis à jour
## chaque seconde. F3 l'affiche ou le cache (outil de test, caché au départ). Créé par NetSession au départ d'une partie
## en réseau, libéré à la fin de la session.

const LAYER := 90

var session: Node
var _label: Label


func _ready() -> void:
	layer = LAYER
	_label = Label.new()
	_label.name = "NetStats"
	_label.position = Vector2(16, 120)
	_label.add_theme_font_size_override("font_size", 16)
	_label.add_theme_color_override("font_outline_color", Color.BLACK)
	_label.add_theme_constant_override("outline_size", 4)
	add_child(_label)
	visible = false
	if is_instance_valid(session) and session.has_signal("stats_updated"):
		session.connect("stats_updated", _show)


func _unhandled_input(event: InputEvent) -> void:
	var key := event as InputEventKey
	if key != null and key.pressed and not key.echo and key.keycode == KEY_F3:
		visible = not visible
		get_viewport().set_input_as_handled()


func _show(stats: Dictionary) -> void:
	if _label != null:
		_label.text = text_for(stats)


## Texte de l'écran pour les mesures `stats` (NetSession.net_stats), traduit (assets/i18n/fr.po, clés `net.f3.*`).
## Pure.
static func text_for(stats: Dictionary) -> String:
	var t := func(key: String) -> String: return TranslationServer.translate(key)
	var lines: Array[String] = [str(t.call("net.f3.link")) % [str(stats.get("role", "?")), int(stats.get("rtt_ms", 0)),
		float(stats.get("loss", 0.0)) * 100.0],
		str(t.call("net.f3.rates")) % [float(stats.get("down_Bps", 0)) / 1000.0, float(stats.get("up_Bps", 0)) / 1000.0,
		float(stats.get("event_Bps", 0)) / 1000.0],
		str(t.call("net.f3.snapshots")) % [int(stats.get("snaps_per_s", 0)), int(stats.get("snap_bytes", 0)),
		int(stats.get("entities", 0))]]
	if stats.has("hash_ok"):
		lines.append(str(t.call("net.f3.hashes")) % [int(stats["hash_ok"]), int(stats.get("hash_diff", 0)),
			int(stats.get("old", 0))])
	if stats.get("pred") is Dictionary:
		var pr: Dictionary = stats["pred"]
		lines.append(str(t.call("net.f3.prediction")) % [float(pr.get("err_mean_cm", 0.0)), int(pr.get("smooth", 0)),
			int(pr.get("snaps", 0)), float(pr.get("dilation", 1.0))])
	return "\n".join(lines)
