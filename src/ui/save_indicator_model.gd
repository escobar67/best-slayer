extends RefCounted
## Modèle pur de l'indicateur de sauvegarde (GDD Profil & sauvegarde : Visual/Audio Requirements, Game Feel).
## Une écriture réussie montre l'icône `icon_seconds` (1 s) ; un échec ou un avis de chargement affiche un message
## clair, non technique, `notice_seconds`. Les messages s'enchaînent dans l'ordre d'arrivée.
## Exemple :
##   var m := SaveIndicatorModel.new(); m.configure(GameData.get_domain("hud"))
##   m.on_saved("match_won"); m.tick(0.5); m.icon_alpha()  # → 1.0

const FAILED_TEXT := "La sauvegarde n'a pas pu être écrite (%s). Ta progression précédente est intacte ; le jeu réessaiera à la prochaine étape."

var icon_seconds := 1.0
var notice_seconds := 5.0
var fade_seconds := 0.25
var _icon_left := 0.0
var _queue: Array[String] = []
var _msg_left := 0.0


## Lit les durées dans le bloc `hud` des données (`save_icon_seconds`, `save_notice_seconds`, `save_fade_seconds`).
func configure(cfg: Dictionary) -> void:
	icon_seconds = maxf(0.1, float(cfg.get("save_icon_seconds", icon_seconds)))
	notice_seconds = maxf(0.5, float(cfg.get("save_notice_seconds", notice_seconds)))
	fade_seconds = clampf(float(cfg.get("save_fade_seconds", fade_seconds)), 0.0, icon_seconds * 0.5)


func on_saved(_reason: String) -> void:
	_icon_left = icon_seconds


func on_failed(reason: String) -> void:
	_push(FAILED_TEXT % reason.strip_edges().trim_suffix(".").to_lower())


func on_notice(text: String) -> void:
	_push(text)


func _push(text: String) -> void:
	if text.strip_edges() == "" or (not _queue.is_empty() and _queue.back() == text):
		return
	_queue.append(text)
	if _queue.size() == 1:
		_msg_left = notice_seconds


func tick(delta: float) -> void:
	_icon_left = maxf(0.0, _icon_left - delta)
	if _queue.is_empty():
		return
	_msg_left -= delta
	if _msg_left <= 0.0:
		_queue.pop_front()
		_msg_left = notice_seconds if not _queue.is_empty() else 0.0


func icon_visible() -> bool:
	return _icon_left > 0.0


## Opacité de l'icône : pleine, puis fondu sur les `fade_seconds` dernières secondes.
func icon_alpha() -> float:
	if _icon_left <= 0.0:
		return 0.0
	return 1.0 if fade_seconds <= 0.0 else clampf(_icon_left / fade_seconds, 0.0, 1.0)


## Message affiché (vide s'il n'y en a pas).
func message() -> String:
	return _queue[0] if not _queue.is_empty() else ""


func message_alpha() -> float:
	if _queue.is_empty():
		return 0.0
	return 1.0 if fade_seconds <= 0.0 else clampf(_msg_left / fade_seconds, 0.0, 1.0)
