extends RefCounted
## Cycle de vie du héros : arrivée sur l'arène (verrou des commandes en ticks, passage de la séquence), réapparition
## et relève en coop (GDD Multijoueur PVE M3), et état des répliques réseau montré tel que l'hôte le donne (PV, mort et
## relève, invulnérabilité, recharges, jauge d'ultime ; plan multijoueur E10a, E13d, E19).
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 4) : l'état reste
## sur le héros, lu et écrit ici par `_h`. Le héros garde des relais (`begin_entrance`, `respawn`,
## `apply_replica_state`, `apply_replica_status`).
##
## Exemple (fait par MatchServer par le héros) :
##   var life := HeroLife.new(hero)
##   life.respawn(point, 2.0)   # PV pleins, 2 s d'invulnérabilité

const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")
const InputFrame := preload("res://src/gameplay/player/input_frame.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Début de partie (MatchServer) : joue l'arrivée du héros et verrouille ses commandes pendant `entrance.arrival.lock_s`.
## Le verrou réutilise l'étourdissement (pas de déplacement ni d'attaque) ; aucun ennemi n'est là pendant la
## préparation. Tout est en ticks, donc identique chez l'hôte à chaque partie. Sans bloc `entrance` dans les données, ne fait rien.
func begin_entrance() -> void:
	var block: Variant = (_h.hero.get("entrance", {}) as Dictionary).get("arrival", {})
	if not (block is Dictionary) or (block as Dictionary).is_empty() or _h._entrance == null:
		return
	var ticks: int = _h._sec_to_ticks(float((block as Dictionary).get("lock_s", 0.0)))
	_h._stagger_ticks = maxi(_h._stagger_ticks, ticks)
	_h._entrance_lock_ticks = ticks
	_h._entrance.call("play", "arrival")


## Un tick du verrou de l'arrivée : retenu (verrou et immobilité prolongés) tant que l'arrivée attend derrière l'écran
## de chargement ; sinon décompté au même rythme que `_stagger_ticks`. Le joueur local peut passer l'arrivée (attaque
## ou dash, après `feedback.json > sequence_camera > skip > min_s` s de séquence visible) : le verrou tombe à
## `skip > blend_s` s, la séquence du héros file vers sa pose finale et la caméra raccorde dans ce temps.
func tick_entrance_lock(frame: RefCounted) -> void:
	if _h._entrance_lock_ticks <= 0:
		return
	if _h._entrance != null and bool(_h._entrance.call("is_waiting")):
		_h._stagger_ticks = maxi(_h._stagger_ticks, _h._entrance_lock_ticks + 1)   # + 1 : décompté juste après
		return
	var skip: Dictionary = GameData.get_domain("feedback").get("sequence_camera", {}).get("skip", {})
	var shown := float(_h._entrance.call("time")) if _h._entrance != null and str(_h._entrance.call("current_phase")) == "arrival" else 0.0
	var short: int = _h._sec_to_ticks(float(skip.get("blend_s", 0.3)))
	if _h._local_input != null and frame != null and (frame.has(InputFrame.ATTACK) or frame.has(InputFrame.DASH)) \
			and shown >= float(skip.get("min_s", 0.5)) and _h._entrance_lock_ticks > short + 1 and bool(skip.get("enabled", true)):
		_h._entrance_lock_ticks = short + 1
		_h._stagger_ticks = _h._entrance_lock_ticks
		_h._entrance.call("hurry", float(short) / float(Engine.physics_ticks_per_second))
	_h._entrance_lock_ticks -= 1


## Réapparition (MatchServer) : en `at`, `invulnerability` s d'invulnérabilité, `health_ratio` × PV max
## (1 = réapparition ; 0,5 = relevé par un allié en coop, GDD Multijoueur PVE M3).
func respawn(at: Vector3, invulnerability: float, health_ratio := 1.0) -> void:
	_h._dead = false
	_h.last_respawn_revived = health_ratio < 1.0
	_h._moves.cancel(true)
	_h._clear_combo_flags()
	_h._cancel_attack()   # sécurité (audit 2026-12-04, point 21) : aucun coup en cours ne survit à la réapparition
	_h._strike_ticks_left = 0
	_h._dash_buffer = 0
	_h._jump_buffer = 0
	_h._combo_step = -1
	_h.global_position = at
	_h.velocity = Vector3.ZERO
	_h.health = _h.max_health if health_ratio >= 1.0 else _h.max_health * clampf(health_ratio, 0.01, 1.0)
	_h._dash_cooldown_left = 0.0
	_h._skill_cooldown_left = 0.0
	_h._stagger_ticks = 0
	_h._entrance_lock_ticks = 0
	_h._hurt_ticks = _h._sec_to_ticks(invulnerability)
	# Débordement (P-Réapparition, lot 9) : face aux héros, `spawn_invuln_s`, rompue dès que le héros attaque
	_h._duel_invuln_ticks = 0
	_h._spawn_guard_ticks = 0
	_h._pvp_wound_ticks = 0
	if _h.pvp_team != "":
		_h._breath_kills_left = 0        # Second souffle : de nouveau prêt à chaque vie (`last_breath_per_life`)
		_h._breath_pvp_ready_tick = -1
	_h.remove_meta("pvp_controls")   # Ténacité : une nouvelle vie repart sans contrôle récent
	if _h.pvp_team != "":
		var combat: Dictionary = GameData.get_domain("pvp").get("combat", {})
		_h._duel_invuln_ticks = _h._sec_to_ticks(float(combat.get("spawn_invuln_s", invulnerability)))
		if bool(combat.get("spawn_invuln_breaks_on_attack", true)):
			_h._spawn_guard_ticks = maxi(_h._duel_invuln_ticks, _h._hurt_ticks)
	_h.body.visible = true
	_h.health_changed.emit(_h.health, _h.max_health)
	_h.respawned.emit()
	# Sans séquence du héros (HeroEntrance), le pilier de lumière commun ; avec, ses propres effets : le pilier cachait le
	# relevé joué par le squelette (2026-11-25)
	if not _h._sequence_playing():
		Fx.ground_hit(_h.get_parent(), _h.global_position, 3.0, Color(0.6, 0.9, 1.0, 0.9))
		Fx.pillar(_h.get_parent(), _h.global_position, Color(0.6, 0.9, 1.0), 1.4, 9.0, 0.7)


## Réplique (invité réseau, plan multijoueur E10a) : PV, PV max et état « à terre » donnés par l'hôte. Affichage seulement
## (HUD, corps à terre) : ni signal `died`, ni réapparition, ni effet de gameplay. Sans effet hors réplique.
func apply_replica_state(hp: float, hp_max: float, dead: bool) -> void:
	if not _h.replica:
		return
	if hp != _h.health or hp_max != _h.max_health:
		_h.max_health = hp_max
		_h.health = hp
		_h.health_changed.emit(_h.health, _h.max_health)
	if dead != _h._dead:
		_h._dead = dead
		if not dead and hp < hp_max:
			Audio.play("coop_revive", _h.global_position)
		# Même mort et même relève que chez l'hôte, sans signal (2026-11-25 : plus de corps aplati)
		if _h._entrance != null:
			if dead:
				_h._entrance.call("play", "death")
			elif not bool(_h._entrance.call("play", "revive" if hp < hp_max else "respawn")):
				_h._entrance.call("stop")


## Réplique (E13d) : `flags` (SnapshotCodec.HERO_*), jauge d'ultime et recharges de l'hôte (parts de 0 à 1). Le HUD
## de l'invité lit ces valeurs comme en solo ; les autres joueurs voient l'invulnérabilité (clignotement).
func apply_replica_status(flags: int, ult_ratio: float, dash_ratio: float, skill_ratio: float) -> void:
	if not _h.replica:
		return
	_h._net_invulnerable = flags & 16 != 0
	_h._net_blink = flags & 32 != 0
	_h._stealth.net_active = flags & 64 != 0   # SnapshotCodec.HERO_STEALTH (Cape de fumée)
	_h._net_dash_ratio = dash_ratio
	_h._net_skill_ratio = skill_ratio
	var top: float = _h._ult.max_charge
	var charge: float = ult_ratio * top
	if _h.predicted and _h._ult_local_at >= 0 and _h._sim_tick - _h._ult_local_at < _h._ult_grace_ticks and charge > float(_h._ult.charge):
		return   # ultime lancé ici il y a un instant : la jauge encore pleine de l'hôte (pas encore informé) ne revient pas
	# Demi-pas de quantification (la jauge arrive sur 8 bits) : un pas plein, comparé à lui-même, ne passait pas toujours
	# (254/255 restait affiché quand l'hôte était plein, et l'ultime prédit était refusé ici)
	if absf(charge - float(_h._ult.charge)) > top / 510.0:
		_h._ult.set_charge(charge)
		_h.ultimate_changed.emit(float(_h._ult.charge), top)
