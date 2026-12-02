extends Node
## Arrivée, mort, réapparition et relève d'un héros (présentation locale, ADR-0005 ; cadrage 2026-11-25, refonte du
## soir après les retours de Juan David sur #102 : « le personnage s'aplatit », « il s'écrase et rebondit »).
## Chaque phase est un VRAI clip de squelette (`HeroSequence`, bibliothèque `seq` du lecteur du héros), cuit depuis
## les poses clés de `assets/data/heroes/<id>.json > entrance`. Le corps visuel (`Body`) n'est jamais mis à l'échelle :
## il ne reçoit qu'un décalage pendant une chute, une émergence ou une glissade (piste `offset`), quand les jambes
## jouent la réception. Ne modifie jamais la simulation : position, PV, collisions et invulnérabilité restent ceux du
## héros ; le verrou des commandes pendant l'arrivée est posé par `Player.begin_entrance`.
##
## Pendant une séquence, l'animateur du héros (`HeroAnimator` ou `RosterAnimator`) est suspendu : les coups reçus ne
## l'interrompent pas (décision de Juan David pour la relève). Arrivée, réapparition et relève rendent la main à la
## locomotion dès que le joueur bouge après `cancel_from` (fraction). Après la mort, le corps reste dans la dernière
## pose du clip jusqu'à la réapparition.
##
## Coop : seul le héros local reçoit les effets complets ; ceux des alliés sont allégés (Feedback R9), sans pilier
## ni éclair. Aucun ralenti (ADR-0005 : pas d'Engine.time_scale en réseau).
##
## Exemple (Player._ready) :
##   var e := HeroEntrance.new(); add_child(e); e.setup(self, body)

const Rules := preload("res://src/gameplay/player/entrance_rules.gd")
const HeroSequence := preload("res://src/gameplay/player/hero_sequence.gd")
const Fx := preload("res://src/core/fx.gd")
const PlayerOutline := preload("res://src/core/player_outline.gd")
const LoadingScreen := preload("res://src/ui/loading_screen.gd")

## Une séquence commence (`phase` : arrival, death, respawn, revive). Écouté par la caméra de séquence du héros local
## (`src/gameplay/camera/sequence_camera.gd`, 2026-11-25).
signal sequence_started(phase: String)

var hero: CharacterBody3D
var body: Node3D

var _cfg: Dictionary = {}
var _phase := ""
var _block: Dictionary = {}
var _time := 0.0
var _length := 0.0
var _fired := {}
var _animator: Node
var _seq: RefCounted
var _installed := {}
## Silhouette vue à travers le décor coupée pendant que le corps est sous le sol (émergence de Brèche) : sinon le
## sol laisse voir un fantôme du héros. Valeurs d'origine gardées ici.
var _xray_saved := {}
## Arrivée retenue sur sa première pose tant que l'écran de chargement couvre l'arène (au plus
## `entrance > wait_loading_max_s`) : sinon la chute se jouait derrière l'écran qui s'efface.
var _waiting := false
var _waited := 0.0
## Vitesse de lecture (1 = normale ; > 1 quand le joueur passe l'arrivée, `hurry`).
var _rate := 1.0


## Branche le nœud sur le héros et son corps visuel. Sans bloc `entrance` dans les données, il reste inactif.
func setup(p_hero: CharacterBody3D, p_body: Node3D) -> void:
	hero = p_hero
	body = p_body
	var data: Variant = hero.get("hero")
	_cfg = (data as Dictionary).get("entrance", {}) if data is Dictionary else {}
	set_process(false)
	if _cfg.is_empty():
		return
	for name: String in ["HeroAnimator", "RosterAnimator"]:
		if hero.has_node(name):
			_animator = hero.get_node(name)
	hero.connect("respawned", _on_respawned)


## Vrai si le héros a des données d'entrée.
func is_active() -> bool:
	return not _cfg.is_empty()


## Vrai pendant qu'une séquence tourne.
func is_playing() -> bool:
	return _phase != ""


## Phase en cours (« » sans séquence).
func current_phase() -> String:
	return _phase


## Temps écoulé (s) dans la séquence en cours.
func time() -> float:
	return _time


## Durée (s) de la phase `phase`, 0 si elle n'existe pas.
func length_of(phase: String) -> float:
	var block := Rules.resolve(_cfg, phase)
	return Rules.duration(block) if not block.is_empty() else 0.0


## Lance `phase` ("arrival", "death", "respawn", "revive"). Renvoie faux si le héros n'a pas de données pour elle ou
## pas de squelette animé.
func play(phase: String) -> bool:
	if _cfg.is_empty() or body == null:
		return false
	var block := Rules.resolve(_cfg, phase)
	if block.is_empty() or not _ensure(phase, block):
		return false
	var anim_player: AnimationPlayer = _animator.call("anim_player")
	_animator.call("suspend")
	_phase = phase
	_block = block
	_length = float(_installed[phase])
	_time = 0.0
	_fired.clear()
	_rate = 1.0
	anim_player.speed_scale = 1.0
	var blend := float(block.get("blend_in", 0.1))
	anim_player.play(HeroSequence.clip_name(phase), blend)
	if blend <= 0.0:
		# Sans fondu, la première pose s'applique tout de suite : sinon une image montrait encore le corps couché
		# en haut de la chute de réapparition
		anim_player.seek(0.0, true)
	_waiting = phase == "arrival" and _loading_screen_up()
	_waited = 0.0
	if _waiting:
		anim_player.speed_scale = 0.0
	set_process(true)
	# Pose seule : les effets de l'instant 0 partent à la première image de `_process`. `play` est souvent appelé
	# pendant le `_ready` de l'arène (`MatchServer.start`), quand son nœud refuse tout `add_child()` (audit du
	# 2026-11-30, arrivée de Brèche au Radôme) ; derrière l'écran de chargement, ils attendent aussi qu'il s'efface.
	_apply(false)
	# Son d'arrivée (2026-11-27) : vaisseau qui descend, joué à la position du héros, uniquement pour l'arrivée
	if phase == "arrival":
		Audio.play("hero_arrival", hero.global_position)
	sequence_started.emit(phase)
	return true


## Vrai tant que l'arrivée est retenue sur sa première pose derrière l'écran de chargement : `Player` ne décompte pas
## encore le verrou des commandes (sinon il s'achevait avant que l'arrivée soit visible).
func is_waiting() -> bool:
	return _phase != "" and _waiting


## Arrivée passée par le joueur : la séquence file jusqu'à sa pose finale en `seconds` s (le corps la rejoint par le
## squelette, sans saut).
func hurry(seconds: float) -> void:
	if _phase == "" or _waiting:
		return
	var left := maxf(_length - _time, 0.0)
	_rate = maxf(left / maxf(seconds, 0.01), 1.0)
	(_animator.call("anim_player") as AnimationPlayer).speed_scale = _rate


## Vrai tant que l'écran de chargement est posé et ne s'efface pas encore.
static func _loading_screen_up() -> bool:
	var screen: Node = LoadingScreen.current
	return screen != null and is_instance_valid(screen) and not bool(screen.get("_closing"))


## Fixe le temps de la séquence en cours à `t` s (captures image par image, `tools/qa/capture_entrance.gd`).
func seek(t: float) -> void:
	if _phase == "":
		return
	_time = clampf(t, 0.0, _length)
	var anim_player: AnimationPlayer = _animator.call("anim_player")
	anim_player.seek(_time, true)
	_apply()


## Cuit le clip de la phase au premier usage (les tests qui créent des héros ne paient rien).
func _ensure(phase: String, block: Dictionary) -> bool:
	if _installed.has(phase):
		return float(_installed[phase]) > 0.0
	if _animator == null or not _animator.has_method("anim_player"):
		return false
	var anim_player: AnimationPlayer = _animator.call("anim_player")
	var found := body.find_children("*", "Skeleton3D", true, false)
	var skeleton: Skeleton3D = found.front() as Skeleton3D if not found.is_empty() else null
	if skeleton == null or anim_player == null:
		_installed[phase] = 0.0
		return false
	if _seq == null:
		_seq = HeroSequence.new(skeleton, anim_player, body, _cfg.get("poses", {}) as Dictionary)
	_installed[phase] = _seq.call("install", phase, block)
	return float(_installed[phase]) > 0.0


func _process(delta: float) -> void:
	if _phase == "":
		set_process(false)
		return
	if _waiting:
		_waited += delta
		if _loading_screen_up() and _waited < float(_cfg.get("wait_loading_max_s", 2.0)):
			return
		_waiting = false
		(_animator.call("anim_player") as AnimationPlayer).speed_scale = 1.0
	_time += delta * _rate
	_apply()
	if _block.has("cancel_from") and _time >= _length * float(_block["cancel_from"]) and _player_moving():
		_finish()
		return
	if _time >= _length:
		_finish()


func _player_moving() -> bool:
	return Vector2(hero.velocity.x, hero.velocity.z).length() > 0.6 or bool(hero.get("is_attacking")) or bool(hero.get("is_dashing"))


## Pose la séquence au temps courant ; `fire` à faux n'émet pas les effets dont l'instant est atteint.
func _apply(fire := true) -> void:
	var offset: Variant = _block.get("offset", [])
	var up := Rules.track(offset, _time, "up", 0.0)
	var back := Rules.track(offset, _time, "back", 0.0)
	body.position = Vector3(0.0, up, 0.0) - _forward() * back
	_hide_xray(up < -0.05)
	var walls: Variant = _block.get("walls", [])
	if walls is Array and not (walls as Array).is_empty() and _animator.has_method("set_walls"):
		_animator.call("set_walls", Rules.track(walls, _time, "spread", 1.0), Rules.track(walls, _time, "drop", 0.0))
	if fire:
		_fire_events(_time / maxf(_length, 0.001))


## Effets aux instants `fx` de la phase (`[{"at": 0.45, "kind": "slam"}, ...]`, fraction de la durée), une fois chacun.
func _fire_events(u: float) -> void:
	var events: Variant = _block.get("fx", [])
	if not (events is Array):
		return
	for i in (events as Array).size():
		var ev: Dictionary = events[i]
		if _fired.has(i) or u < float(ev.get("at", 0.0)):
			continue
		_fired[i] = true
		_effect(str(ev.get("kind", "")))


## Effets des temps forts (2026-11-25 : impacts au sol sans anneau ni fissures, Fx.ground_hit, GDD feedback-et-juice R-F6).
func _effect(kind: String) -> void:
	var parent := hero.get_parent()
	if parent == null or not is_inside_tree():
		return
	var color := Color(str(_cfg.get("color", "#40f2d9")))
	var pos := hero.global_position
	var full: bool = bool(hero.get("is_local")) or not _cfg.get("lighten_allies", true)
	match kind:
		"slam":
			Fx.ground_hit(parent, pos, 3.2, Color(color, 0.9), 0.35)
			if full:
				Fx.nova(parent, pos + Vector3.UP * 0.2, 2.6, color, 8)
		"embers":
			Fx.flame(parent, pos + Vector3.UP * 0.9, color, 0.5, 0.5)
		"rift":
			Fx.ground_hit(parent, pos, 2.4, Color(color, 0.9), 0.5)
			if full:
				Fx.pillar(parent, pos, color, 1.0, 5.0, 0.5)
		"echo":
			Fx.streak(parent, pos + Vector3.UP * 1.0, pos + Vector3.UP * 1.0 - _forward() * 5.0, color, 0.05, 0.25)
		"rise":
			# Relève : lueur au sol et braises qui montent, sans pilier (il cachait le relevé)
			Fx.ground_hit(parent, pos, 2.6, Color(color, 0.8), 0.5)
			if full:
				Fx.flame(parent, pos + Vector3.UP * 0.4, color, 0.45, 0.6)
		"fall":
			Fx.ground_hit(parent, pos, 1.8, Color(color, 0.6), 0.4)
		"dust":
			Fx.ground_hit(parent, pos, 1.4, Color(0.75, 0.72, 0.68, 0.55), 0.3)


func _hide_xray(hide: bool) -> void:
	if hide == not _xray_saved.is_empty():
		return
	var mats: Variant = hero.get("_model_mats")
	if not (mats is Array):
		return
	for mat: Variant in mats:
		var pass_mat := PlayerOutline.xray_pass(mat as BaseMaterial3D)
		if pass_mat == null:
			continue
		if hide:
			_xray_saved[pass_mat] = [pass_mat.get_shader_parameter("fill_alpha"), pass_mat.get_shader_parameter("rim_alpha")]
			pass_mat.set_shader_parameter("fill_alpha", 0.0)
			pass_mat.set_shader_parameter("rim_alpha", 0.0)
		elif _xray_saved.has(pass_mat):
			pass_mat.set_shader_parameter("fill_alpha", _xray_saved[pass_mat][0])
			pass_mat.set_shader_parameter("rim_alpha", _xray_saved[pass_mat][1])
	if not hide:
		_xray_saved.clear()
	elif _xray_saved.is_empty():
		_xray_saved[null] = []   # aucune passe : rien à rendre, mais l'état « caché » est noté


func _forward() -> Vector3:
	var yaw := body.rotation.y
	return Vector3(-sin(yaw), 0.0, -cos(yaw))


func _finish() -> void:
	var was := _phase
	_phase = ""
	set_process(false)
	if _waiting and _animator != null:
		(_animator.call("anim_player") as AnimationPlayer).speed_scale = 1.0
	_waiting = false
	if _rate != 1.0 and _animator != null:
		(_animator.call("anim_player") as AnimationPlayer).speed_scale = 1.0
	_rate = 1.0
	_time = _length
	if was == "death":
		# Corps à terre dans la dernière pose du clip : l'animateur reste suspendu jusqu'à la réapparition
		return
	body.position = Vector3.ZERO
	_hide_xray(false)
	if _animator != null:
		if _animator.has_method("set_walls"):
			_animator.call("set_walls", 1.0, 0.0)
		_animator.call("resume")


## Arrête la séquence et rend la main à l'animateur (réplique relevée sans séquence, tests).
func stop() -> void:
	if _phase == "" and not (_animator != null and bool(_animator.get("suspended"))):
		return
	_phase = "stop"
	_finish()


## Réapparition : « revive » si le héros a été relevé par un allié, sinon « respawn » (solo ou délai en coop).
func _on_respawned() -> void:
	var revived := bool(hero.get("last_respawn_revived"))
	if not play("revive" if revived else "respawn"):
		stop()
