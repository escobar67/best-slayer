extends RefCounted
## Effet de verrouillage du héros (bouton « Choisir ») : un éclat radial à la couleur du héros sur la scène, qui
## s'ouvre puis s'éteint en 0,5 s. Visuel seulement ; réduit en mode photosensibilité (au plus 35 % d'intensité,
## aucun flash plein écran) ; l'information passe aussi par le son `hero_lock`.

static func play(host: Control, color: Color) -> void:
	var settings := host.get_node_or_null("/root/Settings")
	var g: Dictionary = settings.get("gameplay") if settings != null and settings.get("gameplay") is Dictionary else {}
	var power := 0.35 if bool(g.get("photosensitive", false)) else 1.0
	var gradient := Gradient.new()
	gradient.offsets = PackedFloat32Array([0.0, 0.45, 1.0])
	gradient.colors = PackedColorArray([Color(1, 1, 1, 0.55), Color(color.lerp(Color.WHITE, 0.4), 0.22), Color(color, 0.0)])
	var tex := GradientTexture2D.new()
	tex.gradient = gradient
	tex.fill = GradientTexture2D.FILL_RADIAL
	tex.fill_from = Vector2(0.5, 0.55)
	tex.fill_to = Vector2(1.0, 0.55)
	tex.width = 256
	tex.height = 256
	var flash := TextureRect.new()
	flash.texture = tex
	flash.name = "LockFlash"
	flash.mouse_filter = Control.MOUSE_FILTER_IGNORE
	flash.expand_mode = TextureRect.EXPAND_IGNORE_SIZE
	flash.stretch_mode = TextureRect.STRETCH_SCALE
	flash.set_anchors_preset(Control.PRESET_FULL_RECT)
	flash.pivot_offset = host.size * 0.5
	flash.scale = Vector2(0.55, 0.55)
	flash.modulate.a = 0.0
	host.add_child(flash)
	var tween := host.create_tween().set_parallel(true).set_trans(Tween.TRANS_CUBIC).set_ease(Tween.EASE_OUT)
	tween.tween_property(flash, "scale", Vector2(1.5, 1.5), 0.55)
	tween.tween_property(flash, "modulate:a", power, 0.08)
	tween.tween_property(flash, "modulate:a", 0.0, 0.45).set_delay(0.08)
	tween.chain().tween_callback(flash.queue_free)
