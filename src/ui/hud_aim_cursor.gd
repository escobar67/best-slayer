extends Control
## Viseur fixe type AAA (décision de Juan David du 2026-12-02, qui remplace le curseur flottant de la PR #162 : « le
## viseur doit être fixe, et la complexité du perso vient du fait qu'il faut bien viser ») : au centre exact de l'écran,
## un point et quatre traits ivoire cernés de noir. Tous les coups du héros local partent vers ce que montre son centre,
## en hauteur aussi (`player.gd > _aimed`, `AimRules`). Le même viseur pour tous les héros.
## - il s'écarte à chaque attaque puis se resserre (`spread_px`, `spread_back_s`) ;
## - un ennemi sous le viseur ET à portée du coup de base du héros (`aim_preview().reach` + `target_margin_m`) : quatre
##   petits coins apparaissent autour (`target_*`). Hors portée, le viseur reste neutre (retour de Juan David du 2026-12-02 :
##   « il devrait faire cet effet de visé uniquement si un ennemi est à portée »).
## Trait fin, petit et peu contrasté (même retour : « beaucoup trop épais et pas assez discret ») : `outline_px`.
## Affichage seulement. Masqué pendant un plan cinématique (caméra du héros inactive), la pause, le K.O., l'écran de fin,
## un menu (groupe « ui_modal ») ou si l'option « Viseur » est coupée. Réglages : `assets/data/hud.json > aim_cursor > crosshair`.

const GameData := preload("res://src/core/game_data.gd")
const HudScaler := preload("res://src/ui/hud_scaler.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

## Écran de fin et réglages de taille : le HUD parent (facultatif).
var hud: Node

var _player: Node3D
var _cfg := {}
var _xh := {}
var _hud_cfg := {}
var _alpha := 0.0
var _spread := 0.0
var _spread_hold := 0.0
var _target := 0.0
var _scale := 1.0


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	name = "AimCursor"
	_hud_cfg = GameData.get_domain("hud")
	_cfg = _hud_cfg.get("aim_cursor", {})
	_xh = _cfg.get("crosshair", {})
	_find_player()


## Héros de CE poste (plan multijoueur E03b) ; recherché de nouveau tant qu'il manque (héros créé après le HUD).
func _find_player() -> void:
	_player = Feedback.local_hero_near(self)
	if _player != null and _player.has_signal("attacked") and not _player.is_connected("attacked", _on_attacked):
		_player.connect("attacked", _on_attacked)


func _on_attacked(_step: int = 0) -> void:
	_spread = 1.0
	_spread_hold = float(_xh.get("spread_hold_s", 0.08))


## Vrai si le viseur doit s'afficher cette image (option, héros vivant, caméra du héros active, ni pause ni fin).
func wanted() -> bool:
	if not bool(_cfg.get("enabled", true)) or not bool(Settings.gameplay.get("aim_cursor", true)):
		return false
	if not is_instance_valid(_player):
		_find_player()
	if not is_instance_valid(_player) or not _player.is_inside_tree():
		return false
	if bool(_player.get("_dead")):
		return false
	if get_tree().paused or (hud != null and hud.get("end_screen") != null):
		return false
	for modal in get_tree().get_nodes_in_group(&"ui_modal"):   # forge, étal, options : pas de viseur sur un menu
		if modal is CanvasItem and (modal as CanvasItem).is_visible_in_tree():
			return false
	var cam := get_viewport().get_camera_3d()
	return cam != null and cam == _player.get("camera")


## Opacité affichée (0 – 1, après fondu), pour les tests et les captures.
func shown_alpha() -> float:
	return _alpha


## Position du viseur à l'écran (pixels du viewport) : toujours le centre.
func screen_position() -> Vector2:
	return get_viewport().get_visible_rect().size * 0.5


## Vrai si un ennemi est sous le viseur (coins affichés).
func on_target() -> bool:
	return _target > 0.5


func _process(delta: float) -> void:
	var on := wanted()
	var fade := maxf(float(_cfg.get("fade_s", 0.15)), 0.001)
	_alpha = move_toward(_alpha, float(_xh.get("alpha", 0.9)) if on else 0.0, delta / fade)
	_spread_hold -= delta
	if _spread_hold <= 0.0:   # écart tenu un instant (sinon invisible : relecture du 2026-12-02), puis retour
		_spread = move_toward(_spread, 0.0, delta / maxf(float(_xh.get("spread_back_s", 0.15)), 0.001))
	var over := on and _enemy_under()
	_target = move_toward(_target, 1.0 if over else 0.0, delta / maxf(float(_xh.get("target_fade_s", 0.08)), 0.001))
	var hud_scale := float(HudScaler.read(Settings.gameplay, _hud_cfg)["scale"])
	_scale = get_viewport().get_visible_rect().size.y / 1080.0 * hud_scale * float(_cfg.get("size", 1.0))
	queue_redraw()


## Rayon du centre de l'écran : premier obstacle ou ennemi touché ; vrai seulement si c'est un ennemi à portée du coup
## de base du héros (mesurée depuis le héros, pas depuis la caméra).
func _enemy_under() -> bool:
	var cam := get_viewport().get_camera_3d()
	if cam == null:
		return false
	var from := cam.global_position
	var to := from - cam.global_basis.z * float(_xh.get("target_range_m", 40.0))   # plafond du rayon
	var ray := PhysicsRayQueryParameters3D.create(from, to, 1 | HitQuery.LAYER_ENEMY,
		[(_player as CollisionObject3D).get_rid()] if _player is CollisionObject3D else [])
	var hit := cam.get_world_3d().direct_space_state.intersect_ray(ray)
	var body: Variant = hit.get("collider")
	if not (body is Node and ((body as Node).is_in_group(&"enemy") or (body as Node).is_in_group(&"boss"))):
		return false
	return _player.global_position.distance_to(hit["position"]) <= _reach() + float(_xh.get("target_margin_m", 0.5))


## Portée du prochain coup de base du héros (Brèche : remparts, Fantassin : épée rallongée), lue dans `aim_preview`.
func _reach() -> float:
	if _player.has_method("aim_preview"):
		return float((_player.call("aim_preview") as Dictionary).get("reach", 3.0))
	return float(_player.get("attack_range")) if _player.get("attack_range") != null else 3.0


func _draw() -> void:
	if _alpha <= 0.01:
		return
	var center := get_global_transform_with_canvas().affine_inverse() * screen_position()
	var k := _scale / get_global_transform_with_canvas().get_scale().y
	var c: Array = _cfg.get("color", [0.96, 0.93, 0.86])
	var col := Color(float(c[0]), float(c[1]), float(c[2]), _alpha)
	var dark := Color(0.0, 0.0, 0.0, _alpha * float(_xh.get("outline_alpha", _cfg.get("outline_alpha", 0.9))))
	var o := float(_xh.get("outline_px", 1.5)) * k   # liseré sombre de chaque côté du trait
	var w := float(_xh.get("width_px", 3.0)) * k
	var gap := (float(_xh.get("gap_px", 9.0)) + float(_xh.get("spread_px", 9.0)) * _spread) * k
	var arm := float(_xh.get("tick_px", 12.0)) * k
	var dot := float(_xh.get("dot_px", 2.5)) * k
	draw_circle(center, dot + o, dark)
	draw_circle(center, dot, col)
	for d: Vector2 in [Vector2.UP, Vector2.DOWN, Vector2.LEFT, Vector2.RIGHT]:
		var a := center + d * gap
		var b := center + d * (gap + arm)
		draw_line(a - d * o, b + d * o, dark, w + 2.0 * o, true)
		draw_line(a, b, col, w, true)
	if _target > 0.01:
		# Ennemi sous le viseur : quatre coins autour, en fondu
		var r := float(_xh.get("target_px", 30.0)) * k
		var leg := r * 0.45
		var ta := _target * float(_xh.get("target_alpha", 1.0))
		var tc := Color(col, col.a * ta)
		var td := Color(dark, dark.a * ta)
		var tw := float(_xh.get("target_width_px", 4.0)) * k
		for s: Vector2 in [Vector2(-1, -1), Vector2(1, -1), Vector2(1, 1), Vector2(-1, 1)]:
			var corner := center + s * r
			var pts := PackedVector2Array([corner - Vector2(0, s.y * leg), corner, corner - Vector2(s.x * leg, 0)])
			draw_polyline(pts, td, tw + 2.0 * o, true)
			draw_polyline(pts, tc, tw, true)
