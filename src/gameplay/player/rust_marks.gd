extends Label3D
## Marques de Rouille posées par le combo du Fantassin (passif « Rouille mordante »).
## Affichées au-dessus de l'ennemi en losanges compacts (◆ posée, ◇ libre) pour ne pas recouvrir les chiffres de
## dégâts des ennemis voisins ; disparaissent après `duration` secondes sans nouveau coup.

var count := 0
var max_marks := 3
var duration := 4.0
## Nombre de marques à partir duquel la lame déclenche l'éclat de ferraille (le signe passe au blanc chaud).
var burst_at := 3
var _left := 0.0


func _ready() -> void:
	billboard = BaseMaterial3D.BILLBOARD_ENABLED
	no_depth_test = true
	pixel_size = 0.01
	font_size = 24
	outline_size = 8
	modulate = Color(1.0, 0.55, 0.15)
	_refresh()


func add_mark(limit: int, burst_threshold: int = -1) -> void:
	max_marks = maxi(limit, 1)
	burst_at = burst_threshold if burst_threshold > 0 else max_marks
	count = mini(count + 1, max_marks)
	_left = duration
	_refresh()


func take_all() -> int:
	var n := count
	count = 0
	_refresh()
	return n


## Durée des marques comptée au tick de simulation (60 Hz), pas à l'image affichée (audit 2026-11-13) : l'arrachement
## par la lame en dépend, il ne doit pas changer avec la fréquence d'images.
func _physics_process(delta: float) -> void:
	if count <= 0:
		return
	_left -= delta
	if _left <= 0.0:
		count = 0
		_refresh()


func _refresh() -> void:
	text = "◆".repeat(count) + "◇".repeat(maxi(max_marks - count, 0))
	# Marques au complet : la prochaine lame déclenche l'éclat de ferraille, le signe passe au blanc chaud
	modulate = Color(1.0, 0.85, 0.55) if count >= burst_at else Color(1.0, 0.55, 0.15)
	visible = count > 0
