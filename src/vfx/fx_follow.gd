extends Node
## Rappel par image pour un effet qui suit un point animé (bouche d'un canon, os d'un modèle). Tourne APRÈS
## l'animation de l'image (`process_priority` élevé) : l'effet colle à la pose affichée, pas à celle de l'image d'avant
## ni à celle du tick physique (cause du laser du Crapaud qui « ne sortait pas toujours de la bouche », 2026-12-10).
##
## Exemple : var f := FxFollow.new(); f.update = func(delta: float) -> void: …; effet.add_child(f)

## Appelé à chaque image avec `delta`.
var update: Callable


func _init() -> void:
	name = "Follow"
	process_priority = 1000


func _process(delta: float) -> void:
	if update.is_valid():
		update.call(delta)
