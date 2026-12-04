extends RefCounted
## Taille (75 – 125 %) et opacité (50 – 100 %) du HUD de combat (GDD HUD de combat R8 ; ADR-0014 §1).
## Chaque élément est mis à l'échelle autour du point de l'écran auquel il est ancré : un élément du coin haut
## gauche grandit vers le bas et la droite, un élément du bas centre grandit vers le haut, etc. Rien ne sort de
## l'écran et les ancrages restent aux coins (16:9, 16:10, 21:9).
## Exemple : `HudScaler.apply(hud, hud.root, HudScaler.read(Settings.gameplay, GameData.get_domain("hud")))`

const Model := preload("res://src/ui/combat_hud_model.gd")
## Méta d'un contrôle exclu (écran de fin, menus) : ni échelle ni opacité.
const FIXED_META := "hud_fixed"
## Méta d'un contrôle mis à l'échelle mais dont l'opacité est animée ailleurs (bannières).
const KEEP_ALPHA_META := "hud_keep_alpha"


## Réglages joueur bornés par les données : {scale, opacity}. `gameplay` = Settings.gameplay, `cfg` = hud.json.
static func read(gameplay: Dictionary, cfg: Dictionary) -> Dictionary:
	var s := float(gameplay.get("hud_scale", cfg.get("hud_scale_default", 1.0)))
	var o := float(gameplay.get("hud_opacity", cfg.get("hud_opacity_default", 1.0)))
	return {
		"scale": Model.clamp_setting(s, float(cfg.get("hud_scale_min", 0.75)), float(cfg.get("hud_scale_max", 1.25))),
		"opacity": Model.clamp_setting(o, float(cfg.get("hud_opacity_min", 0.5)), float(cfg.get("hud_opacity_max", 1.0))),
	}


## Point d'ancrage à l'écran d'un contrôle (milieu de ses ancres), en pixels.
static func anchor_point(anchors: Rect2, viewport: Vector2) -> Vector2:
	# anchors : position = (gauche, haut), end = (droite, bas)
	return Vector2(viewport.x * (anchors.position.x + anchors.end.x) * 0.5,
		viewport.y * (anchors.position.y + anchors.end.y) * 0.5)


## Pivot local (pixels, avant échelle) qui fait grandir le contrôle depuis son point d'ancrage.
static func pivot_for(anchors: Rect2, control_position: Vector2, viewport: Vector2) -> Vector2:
	return anchor_point(anchors, viewport) - control_position


## Rectangle à l'écran d'un contrôle de position `pos`, taille `size`, mis à l'échelle `s` autour du pivot `pivot`.
static func scaled_rect(pos: Vector2, size: Vector2, pivot: Vector2, s: float) -> Rect2:
	var origin := pos + pivot - pivot * s
	return Rect2(origin, size * s)


## Un calque plein écran (illustration, panneau de boutique, menu) n'est pas un élément du HUD : jamais mis à l'échelle.
static func is_full_screen(c: Control) -> bool:
	return is_zero_approx(c.anchor_left) and is_zero_approx(c.anchor_top) \
		and is_equal_approx(c.anchor_right, 1.0) and is_equal_approx(c.anchor_bottom, 1.0)


## Applique taille et opacité aux enfants directs du HUD et à sa racine `root`.
static func apply(hud: CanvasLayer, root: Control, settings: Dictionary) -> void:
	var s := float(settings.get("scale", 1.0))
	var o := float(settings.get("opacity", 1.0))
	var viewport := hud.get_viewport().get_visible_rect().size
	if root != null:
		var r := Model.scaled_root(viewport, s)
		root.set_anchors_preset(Control.PRESET_TOP_LEFT)
		root.position = Vector2.ZERO
		root.size = r["size"]
		root.scale = r["scale"]
	for c in scaled_children(hud, root):
		var anchors := Rect2(Vector2(c.anchor_left, c.anchor_top), Vector2.ZERO)
		anchors.end = Vector2(c.anchor_right, c.anchor_bottom)
		c.pivot_offset = pivot_for(anchors, c.position, viewport)
		c.scale = Vector2(s, s)
	apply_opacity(hud, root, o)


## Éléments directs du HUD mis à l'échelle (hors racine, contrôles fixes et calques plein écran).
static func scaled_children(hud: CanvasLayer, root: Control) -> Array[Control]:
	var out: Array[Control] = []
	for child in hud.get_children():
		var c := child as Control
		if c == null or c == root or c.has_meta(FIXED_META) or is_full_screen(c):
			continue
		out.append(c)
	return out


## Opacité `o` seule (sans recalcul d'échelle) : racine et éléments directs, sauf ceux à fondu propre (bannières).
## Sert aussi au fondu du HUD sous l'écran d'amélioration (audit point 42), appelé à chaque image du fondu.
static func apply_opacity(hud: CanvasLayer, root: Control, o: float) -> void:
	if root != null:
		root.modulate.a = o
	for c in scaled_children(hud, root):
		if not c.has_meta(KEEP_ALPHA_META):
			c.modulate.a = o
