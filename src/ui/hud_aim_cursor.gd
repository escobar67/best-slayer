extends Control
## Curseur de visée discret (GDD HUD de combat R2, idée retenue par Juan David le 2026-12-02) : un petit glyphe ivoire
## posé là où part le prochain coup du héros LOCAL, avec une forme propre à chaque héros (voir `aim_cursor_model.gd`).
## Le glyphe reste droit : la direction du coup est toujours celle de la caméra, donc « vers l'avant » = vers le haut
## de l'écran (une rotation suivant la perspective le couchait sur le côté, capture du 2026-12-02).
## Affichage seulement : il lit `aim_preview()` du héros, ne touche jamais la simulation. Masqué pendant un plan
## cinématique (caméra du héros inactive), la pause, le K.O., l'écran de fin ou si l'option « Curseur de visée » est
## coupée. Réglages : `assets/data/hud.json > aim_cursor`.

const AimModel := preload("res://src/ui/aim_cursor_model.gd")
const GameData := preload("res://src/core/game_data.gd")
const HudScaler := preload("res://src/ui/hud_scaler.gd")

## Écran de fin et réglages de taille : le HUD parent (facultatif).
var hud: Node

var _player: Node3D
var _cfg := {}
var _hud_cfg := {}
var _hero_cfg := {}
var _pos := Vector2.ZERO
var _scale := 1.0
var _alpha := 0.0
var _shown := 0.0
var _finisher := false
var _has_pos := false


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	name = "AimCursor"
	_hud_cfg = GameData.get_domain("hud")
	_cfg = _hud_cfg.get("aim_cursor", {})
	_find_player()


## Héros de CE poste (plan multijoueur E03b) ; recherché de nouveau tant qu'il manque (héros créé après le HUD).
func _find_player() -> void:
	_player = Feedback.local_hero_near(self)
	if _player != null:
		_hero_cfg = AimModel.hero_cfg(_cfg, str(_player.get("hero_id")))


## Vrai si le curseur doit s'afficher cette image (option, héros vivant, caméra du héros active, ni pause ni fin).
func wanted() -> bool:
	if not bool(_cfg.get("enabled", true)) or not bool(Settings.gameplay.get("aim_cursor", true)):
		return false
	if not is_instance_valid(_player):
		_find_player()
	if not is_instance_valid(_player) or not _player.is_inside_tree() or not _player.has_method("aim_preview"):
		return false
	if get_tree().paused or (hud != null and hud.get("end_screen") != null):
		return false
	var cam := get_viewport().get_camera_3d()
	return cam != null and cam == _player.get("camera")


## Opacité affichée (0 – 1, après fondu), pour les tests et les captures.
func shown_alpha() -> float:
	return _alpha * _shown


## Position du glyphe à l'écran (pixels du viewport).
func screen_position() -> Vector2:
	return _pos


func _process(delta: float) -> void:
	var on := wanted()
	var target_alpha := 0.0
	if on:
		var p: Dictionary = _player.call("aim_preview")
		if bool(p.get("dead", false)):
			on = false
		else:
			var cam := get_viewport().get_camera_3d()
			_finisher = bool(p["finisher"])
			var dist := AimModel.distance(_hero_cfg, float(p["reach"]), float(p["convergence"]), _finisher)
			var height := float(_cfg.get("height", 1.0))
			var point := AimModel.world_point(_player.global_position, p["dir"], dist, height)
			if cam.is_position_behind(point):
				on = false
			else:
				var sp := cam.unproject_position(point)
				_pos = AimModel.smooth(_pos, sp, float(_cfg.get("smooth_k", 28.0)), delta, float(_cfg.get("snap_px", 220.0))) \
					if _has_pos else sp
				_has_pos = true
				var hud_scale := float(HudScaler.read(Settings.gameplay, _hud_cfg)["scale"])
				_scale = AimModel.pixel_scale(_hero_cfg, get_viewport().get_visible_rect().size.y, hud_scale, _finisher) \
					* float(_cfg.get("size", 1.0))
				target_alpha = AimModel.target_alpha(_hero_cfg, int(p["step"]), _finisher)
	var fade := maxf(float(_cfg.get("fade_s", 0.15)), 0.001)
	_shown = move_toward(_shown, 1.0 if on else 0.0, delta / fade)
	if on:
		_alpha = move_toward(_alpha, target_alpha, delta / fade)
	if _shown <= 0.0:
		_has_pos = false
	queue_redraw()


func _draw() -> void:
	var a := shown_alpha()
	if a <= 0.01 or not _has_pos:
		return
	# Le HUD peut être mis à l'échelle (taille du HUD) : on dessine dans le repère local d'un point d'écran.
	var local := get_global_transform_with_canvas().affine_inverse() * _pos
	var c: Array = _cfg.get("color", [0.96, 0.93, 0.86])
	var col := Color(float(c[0]), float(c[1]), float(c[2]), a)
	var outline := Color(0.0, 0.0, 0.0, a * float(_cfg.get("outline_alpha", 0.55)))
	var w := float(_cfg.get("width_px", 2.0))
	draw_set_transform(local, 0.0, Vector2(_scale, _scale) / get_global_transform_with_canvas().get_scale())
	var strokes := AimModel.glyph(str(_hero_cfg.get("shape", "arc")), _finisher)
	for s in strokes:
		draw_polyline(s, outline, w + 2.0, true)
	for s in strokes:
		if AimModel.is_filled(s):
			var poly := s.slice(0, s.size() - 1)   # sans le point de fermeture répété
			draw_colored_polygon(poly, col)
		else:
			draw_polyline(s, col, w, true)
	draw_set_transform(Vector2.ZERO)
