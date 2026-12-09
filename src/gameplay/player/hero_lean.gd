extends Node
## Penché du héros dans son mouvement (fil « Casser la monotonie », 2026-12-08 ; présentation locale, ADR-0005).
## Le corps visuel (`Body/Model`) bascule dans le sens de l'accélération : buste en avant à l'élan et pendant la
## course, en arrière au freinage, sur le côté dans les virages. Avant, le héros glissait droit comme un piquet.
##
## Ne touche JAMAIS au joueur simulé ni à `Body` (dont la base sert de direction au dash) : seule la base du nœud
## `Model` change, et le penché précédent est retiré avant d'appliquer le nouveau (les autres écritures du modèle,
## comme la vrille de l'ultime, sont gardées). La vitesse est mesurée par le déplacement réel du joueur à chaque tick
## physique : marche pareil pour le joueur local, un allié en coop ou un bot.
## Réglages : `feedback.json > crowd_variety > hero_lean` (absents ou `enabled` à false = pas de penché).
##
##   var lean := HeroLean.new(); player.add_child(lean); lean.setup(player)

const CrowdVariety := preload("res://src/vfx/crowd_variety.gd")
const GameData := preload("res://src/core/game_data.gd")

var _player: Node3D
var _cfg := {}
var _model: Node3D
var _applied := Basis.IDENTITY
var _lean := Vector2.ZERO
var _last_pos := Vector3.ZERO
var _vel := Vector3.ZERO
var _accel := Vector3.ZERO
var _primed := false


## Branche le penché sur `player` (CharacterBody3D du héros, avec `Body/Model`).
func setup(player: Node3D) -> void:
	_player = player
	_cfg = (CrowdVariety.config(GameData.get_domain("feedback")).get("hero_lean", {}) as Dictionary)
	if _cfg.is_empty() or not bool(_cfg.get("enabled", true)):
		_cfg = {}
		set_physics_process(false)


## Penché courant (rad) : x = avant, y = côté droit. Pour les tests et les captures.
func current() -> Vector2:
	return _lean


func _physics_process(delta: float) -> void:
	if _player == null or not is_instance_valid(_player) or delta <= 0.0:
		return
	var model := _player.get_node_or_null("Body/Model") as Node3D
	if model != _model:
		_model = model   # modèle remplacé (héros du roster, Tripo) : l'ancien penché partait avec l'ancien nœud
		_applied = Basis.IDENTITY
	if _model == null:
		return
	var pos := _player.global_position
	if not _primed:
		_last_pos = pos
		_primed = true
	var vel := (pos - _last_pos) / delta
	vel.y = 0.0
	_last_pos = pos
	var raw_accel := (vel - _vel) / delta
	_vel = vel
	# Le déplacement arrive par ticks : l'accélération brute est filtrée avant de viser un penché
	_accel = _accel.lerp(raw_accel, 1.0 - exp(-float(_cfg.get("accel_smooth", 12.0)) * delta))
	var body := _player.get("body") as Node3D
	if body == null:
		body = _player.get_node_or_null("Body") as Node3D
	var basis_inv := body.global_basis.orthonormalized().inverse() if body != null else Basis.IDENTITY
	var target := CrowdVariety.lean_target(_cfg, basis_inv * _accel, vel.length())
	if _player.get("_dead") == true:
		target = Vector2.ZERO
	elif _player.get("is_attacking") == true:
		target *= float(_cfg.get("attack_mult", 0.4))   # le geste d'attaque porte déjà sa pose
	_lean = _lean.lerp(target, 1.0 - exp(-float(_cfg.get("spring", 10.0)) * delta))
	var lean := lean_basis(_lean)
	_model.basis = lean * _applied.inverse() * _model.basis
	_applied = lean


## Rotation (repère de `Body`) d'un penché `v` (x = avant, y = droite, rad) : pivot aux pieds du modèle.
static func lean_basis(v: Vector2) -> Basis:
	return Basis(Vector3.RIGHT, -v.x) * Basis(Vector3.BACK, -v.y)


func _exit_tree() -> void:
	if is_instance_valid(_model):
		_model.basis = _applied.inverse() * _model.basis
	_applied = Basis.IDENTITY
