extends Node
## Animations du héros (présentation locale, ADR-0005) : choisit le clip du modèle animé selon l'état du héros.
## Aucune logique de jeu ici : il lit l'état et les signaux du héros, ne modifie rien.
## Clips attendus (Mixamo) : idle, run, attack_1..3, throw, dash, jump, hit, death.

const BLEND := 0.1
## Durée visée à l'écran pour chaque action ponctuelle (s) : les clips Mixamo sont accélérés pour tenir dedans.
const ACTION_TIME := {"attack_1": 0.42, "attack_2": 0.42, "attack_3": 0.6, "throw": 0.45, "dash": 0.22, "hit": 0.3}

var hero: CharacterBody3D
var player: AnimationPlayer
var _lock_left := 0.0
var _current := ""
var _last_health := -1.0


func setup(p_hero: CharacterBody3D, model: Node) -> void:
	hero = p_hero
	player = model.find_child("AnimationPlayer", true, false) as AnimationPlayer
	if player == null:
		return
	for loop_name in ["idle", "run"]:
		if player.has_animation(loop_name):
			player.get_animation(loop_name).loop_mode = Animation.LOOP_LINEAR
	hero.connect("attacked", func(step: int) -> void: _action("attack_%d" % clampi(step + 1, 1, 3)))
	hero.connect("skill_used", func() -> void: _action("throw"))
	hero.connect("dashed", func(_d: Vector3) -> void: _action("dash"))
	hero.connect("jumped", func() -> void: _play("jump", 1.2))
	hero.connect("died", func() -> void: _lock_left = INF; _play("death", 1.0))
	hero.connect("respawned", func() -> void: _lock_left = 0.0; _current = "")
	hero.connect("health_changed", _on_health)


func _on_health(current: float, _maximum: float) -> void:
	if _last_health >= 0.0 and current < _last_health and current > 0.0:
		_action("hit")
	_last_health = current


func _action(clip: String) -> void:
	if player == null or not player.has_animation(clip):
		return
	var t: float = ACTION_TIME.get(clip, 0.4)
	_lock_left = t
	_current = ""
	_play(clip, player.get_animation(clip).length / t)


func _play(clip: String, speed: float) -> void:
	if player == null or not player.has_animation(clip):
		return
	if clip == _current and player.is_playing():
		player.speed_scale = speed
		return
	_current = clip
	player.play(clip, BLEND)
	player.speed_scale = speed


func _process(delta: float) -> void:
	if player == null or hero == null:
		return
	if _lock_left > 0.0:
		_lock_left -= delta
		return
	var v := Vector2(hero.velocity.x, hero.velocity.z).length()
	if not hero.is_on_floor():
		if _current != "jump":
			_play("jump", 1.0)
	elif v > 0.6:
		_play("run", clampf(v / 7.0, 0.6, 1.6))
	else:
		_play("idle", 1.0)
