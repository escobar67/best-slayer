extends Control
## Flèches de danger hors écran : pointe vers le boss, les ennemis menaçants et les projectiles proches
## qui ne sont pas visibles. Opacité selon la distance ; au plus MAX_ARROWS flèches.

const HudModel := preload("res://src/ui/hud_model.gd")

const MAX_ARROWS := 4
const NEAR := 6.0
const FAR := 26.0
const MARGIN := 44.0

var _player: Node3D
var _arrows: Array = []   # [{pos, angle, alpha, boss}]


func _ready() -> void:
	set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
	mouse_filter = Control.MOUSE_FILTER_IGNORE
	_player = Feedback.local_hero_near(self)   # héros local (plan multijoueur E03b)


func _process(_delta: float) -> void:
	_arrows.clear()
	var cam := get_viewport().get_camera_3d()
	if _player == null or cam == null or get_tree().paused:
		queue_redraw()
		return
	var size := get_viewport_rect().size
	var found: Array = []
	var to_cam := cam.global_transform.affine_inverse()
	for group in ["boss", "enemy", "enemy_projectile"]:
		for n in get_tree().get_nodes_in_group(group):
			var node := n as Node3D
			if node == null or not node.is_inside_tree():
				continue
			var dist := _player.global_position.distance_to(node.global_position)
			if dist > FAR:
				continue
			# Pile dans le plan de la caméra (profondeur nulle) : aucune projection possible (erreur moteur « p.d == 0 »
			# vue en coop, 2026-12-02) ; pas de flèche pour cette image
			if absf((to_cam * node.global_position).z) < 0.001:
				continue
			var behind := cam.is_position_behind(node.global_position)
			var sp := cam.unproject_position(node.global_position)
			if not HudModel.is_offscreen(sp, size, behind):
				continue
			var boss: bool = group == "boss"
			found.append({"dist": dist, "sp": sp, "behind": behind, "boss": boss})
	found.sort_custom(func(a: Dictionary, b: Dictionary) -> bool:
		if a["boss"] != b["boss"]:
			return a["boss"]
		return a["dist"] < b["dist"])
	for f in found.slice(0, MAX_ARROWS):
		var e := HudModel.edge_arrow(f["sp"], size, MARGIN, f["behind"])
		_arrows.append({"pos": e["pos"], "angle": e["angle"], "alpha": maxf(HudModel.danger_alpha(f["dist"], NEAR, FAR), 0.25), "boss": f["boss"]})
	queue_redraw()


## PvP (Débordement) : couleur des flèches de monstres hors champ, posée par `debordement_hud.gd` (encre : l'orange se
## lirait comme la couleur de l'équipe adverse). Alpha 0 = couleurs habituelles.
var pvp_arrow_color := Color(0, 0, 0, 0)


func _draw() -> void:
	for a in _arrows:
		var col := Color(1.0, 0.2, 0.15, a["alpha"]) if a["boss"] else Color(1.0, 0.6, 0.15, a["alpha"])
		col = preload("res://src/core/danger_palette.gd").adapt(col)   # mode daltonien (audit point 37)
		if not a["boss"] and pvp_arrow_color.a > 0.0:
			col = Color(pvp_arrow_color, pvp_arrow_color.a * float(a["alpha"]))
		var p: Vector2 = a["pos"]
		var ang: float = a["angle"]
		var tip := p + Vector2.from_angle(ang) * 18.0
		var l := p + Vector2.from_angle(ang + 2.5) * 16.0
		var r := p + Vector2.from_angle(ang - 2.5) * 16.0
		draw_colored_polygon(PackedVector2Array([tip, l, r]), col)
