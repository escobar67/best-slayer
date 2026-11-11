extends MeshInstance3D
## Barre de vie au-dessus d'un ennemi (GDD HUD de combat R3) : cachée tant qu'il n'a pas été touché,
## toujours visible pour un Élite (réglage `enemy_bars` de `assets/data/hud.json` : "after_hit" ou "always").
## Une traînée blanche montre les dégâts qui viennent d'être infligés.

const Model := preload("res://src/ui/combat_hud_model.gd")
const GameData := preload("res://src/core/game_data.gd")

## Déjà touché au moins une fois
var touched := false
## Élite : barre toujours visible
var elite := false
var mode := "after_hit"

var _fill := 1.0
var _trail := 1.0
var _trail_delay := 0.0


func _ready() -> void:
	mode = str(GameData.get_domain("hud").get("enemy_bars", "after_hit"))
	set_instance_shader_parameter("fill", 1.0)
	set_instance_shader_parameter("trail", 1.0)
	_refresh_visibility()


## Ratio de vie actuel (0..1) : tout ratio sous 1 compte comme un coup reçu.
func set_ratio(ratio: float) -> void:
	_fill = clampf(ratio, 0.0, 1.0)
	if _fill < 1.0:
		touched = true
	set_instance_shader_parameter("fill", _fill)
	_trail_delay = 0.35
	_refresh_visibility()


## Marque l'ennemi comme Élite (barre toujours visible).
func set_elite(on: bool) -> void:
	elite = on
	_refresh_visibility()


func _refresh_visibility() -> void:
	visible = Model.enemy_bar_visible(_fill, touched, elite, mode)


func _process(delta: float) -> void:
	if _trail <= _fill:
		return
	if _trail_delay > 0.0:
		_trail_delay -= delta
		return
	_trail = maxf(_fill, _trail - delta * 0.9)
	set_instance_shader_parameter("trail", _trail)
