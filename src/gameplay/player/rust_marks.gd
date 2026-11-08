extends Label3D
## Marques de Rouille posées par le combo du Fantassin (passif « Rouille mordante »).
## Affichées au-dessus de l'ennemi ; disparaissent après `duration` secondes sans nouveau coup.

var count := 0
var duration := 4.0
var _left := 0.0


func _ready() -> void:
	billboard = BaseMaterial3D.BILLBOARD_ENABLED
	no_depth_test = true
	pixel_size = 0.012
	font_size = 40
	outline_size = 10
	modulate = Color(1.0, 0.55, 0.15)
	_refresh()


func add_mark(max_marks: int) -> void:
	count = mini(count + 1, max_marks)
	_left = duration
	_refresh()


func take_all() -> int:
	var n := count
	count = 0
	_refresh()
	return n


func _process(delta: float) -> void:
	if count <= 0:
		return
	_left -= delta
	if _left <= 0.0:
		count = 0
		_refresh()


func _refresh() -> void:
	text = "ROUILLE " + "I".repeat(count)
	visible = count > 0
