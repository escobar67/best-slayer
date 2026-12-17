extends RefCounted
## Kills et expérience du héros (GDD Objets & raretés, XP & niveaux F3) : écoute des kills de Combat (pas sur une
## réplique : l'hôte décide), réactions à un kill (charge d'ultime, Lame du Carnage `_item_fx.on_kill`, vampirisme,
## Sablier, réarmement du Second souffle), soin de course de Demain-9, gain d'XP, niveaux et bonus par niveau.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 4) : l'état
## (`xp`, `level`, `health`, `_breath_kills_left`…) reste sur le héros, lu et écrit ici par `_h`. Le héros garde des
## relais (`on_enemy_killed`, `add_xp`, `_apply_level_bonus`, `_on_combat_killed`, `_on_runner_hit`).
##
## Exemple (fait par les orbes d'XP par le héros) :
##   var progress := HeroProgress.new(hero)
##   progress.add_xp(5)   # niveaux gagnés, bonus, son et éclat

const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Écouteur Objets/ultime : un ennemi tué par ce héros (ou ses lames) — Combat.events().killed.
func on_runner_hit(packet: RefCounted, target: Object) -> void:
	if packet.source == _h and not _h._dead and target is Node3D and is_instance_valid(target):
		_h._roster_kit.runner_heal(packet, target)


## Écouteur `Combat.events().killed` : un kill de ce héros déclenche ses réactions (pas sur une réplique).
func on_combat_killed(victim: Object, killer: Object) -> void:
	if _h.replica:
		return   # réplique réseau : charge d'ultime, vampirisme… se décident chez l'hôte (jauge reçue par l'instantané)
	if killer == _h and victim != _h and is_instance_valid(victim) and victim is Node3D:
		on_enemy_killed(victim as Node3D)


## Réactions du héros à un kill (charge d'ultime, vampirisme, sablier)
func on_enemy_killed(_enemy: Node3D) -> void:
	if _h._dead:
		return
	if _h.pvp_team == "":
		_h._ult.gain("kill")
	elif _enemy.get("hero_id") != null:
		_h._hurt_part.rearm_second_wind()   # Débordement (F-P8) : une élimination de héros recharge le Second souffle
	else:
		_h._ult.gain_scaled("kill", float(GameData.get_domain("pvp").get("combat", {}).get("ult_monster_gain_mult", 1.0)))
	_h._item_fx.on_kill(_enemy)   # Lame du Carnage (kill_burst)
	_h._pvp_fx.on_kill(_enemy)   # objets PvP (Relais de la foule, Poche profonde)
	var vampire: int = _h.special_count("vampire_kill")
	if vampire > 0:
		_h.health = minf(_h.health + ItemDB.special_param("vampire_kill", "heal", 2.0) * vampire * _h.pvp_heal_mult(), _h.max_health)
		_h.health_changed.emit(_h.health, _h.max_health)
	var hourglass: int = _h.special_count("hourglass")
	if hourglass > 0:
		var cut := ItemDB.special_param("hourglass", "cooldown_cut", 0.5) * hourglass
		# Plancher de F4 (Contrôleur du héros) pour le dash, audit du 2026-12-04 point 58
		_h._dash_cooldown_left = HeroKit.cooldown_after_cut(_h._dash_cooldown_left, cut, _h._rush_part.floor_left())
		# Le plancher de recharge du héros (Demain-9 : 1 s) vaut aussi pour le Sablier
		_h._skill_cooldown_left = HeroKit.cooldown_after_cut(_h._skill_cooldown_left, cut,
			float(_h.hero.get("skill", {}).get("cooldown_cut_floor", 0.0)))
	if _h._breath_kills_left > 0 and _h.pvp_team == "":   # en PvP : élimination de héros ou délai, pas les monstres
		_h._breath_kills_left = HeroKit.breath_kills_after(_h._breath_kills_left, 1)
		if _h._breath_kills_left == 0:
			# La cape se réarme : éclair doré bref, le joueur sait qu'il a de nouveau un filet
			_h._flash(Color(1.0, 0.85, 0.3))
			Fx.ground_hit(_h.get_parent(), _h.global_position, 1.4, Color(1.0, 0.85, 0.3, 0.85), 0.3)
			_h.combo_cue.emit("second_wind_ready")


## Gain de `amount` XP : niveaux gagnés (bonus, son, voix, éclat), puis XP affichée.
func add_xp(amount: int) -> void:
	if _h._dead:
		return
	var r := XpMath.add_xp(_h.level, _h.xp, amount, _h._progression)
	_h.xp = int(r["xp"])
	for i in int(r["levels_gained"]):
		_h.level += 1
		apply_level_bonus(_h.level)
		Audio.play("level_up")
		Audio.play_voice("hero_level_up", _h.global_position, _h.hero_id)
		Fx.ground_hit(_h.get_parent(), _h.global_position, 3.0, Color(0.4, 0.9, 1.0, 0.9))
		Fx.pillar(_h.get_parent(), _h.global_position, Color(0.45, 0.92, 1.0), 0.8, 6.0, 0.6)
		_h.leveled_up.emit(_h.level)
	_h.xp_changed.emit(_h.xp, _h.xp_needed(), _h.level)


## F3 (XP & niveaux) : bonus fixe par niveau gagné, sous la source « level:<n> ».
func apply_level_bonus(new_level: int) -> void:
	var bonus := XpMath.level_bonus(_h._progression)
	var source := "level:%d" % new_level
	_h.stat_block.add_modifier(&"max_health", "flat", float(bonus["max_health_flat"]), source)
	_h.stat_block.add_modifier(&"damage_mult", "add", float(bonus["damage_add"]), source)
