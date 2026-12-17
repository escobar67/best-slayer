extends RefCounted
## Passif Emprise du Fantassin (GDD Héros & compétences) : marques posées par les coups, arrachées par la lame
## (dégâts bonus, recharge rendue, soin de Consumé), éclat quand elles sont au maximum, et présentation des touches
## de lame (son, arrêt sur image).
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 2) : l'état
## (`_rust_cut_left`, `_burst_gain_lock_ticks`, `_ult`…) reste sur le héros, lu et écrit ici par `_h`. Le héros
## garde des relais (`_rust_label`, `rust_marks_on`, `_add_rust`, `blade_rust`, `rust_rip`, `on_blade_hit`) pour
## la lame, le miroir réseau des marques, les combos et les tests.
##
## Exemple (fait par `player.gd` et `boomerang.gd`) :
##   var rust := HeroEmprise.new(hero)
##   rust.add(enemy)                       # un coup du Fantassin pose une marque
##   var bonus := rust.blade_rust(enemy, false)   # la lame arrache les marques

const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const Fx := preload("res://src/core/fx.gd")
const RustMarksScript := preload("res://src/gameplay/player/rust_marks.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D
## Dernier arrêt sur image donné par une lame de la Tempête (ms), espacé par `blade_ult_hitstop_gap_s`.
var blade_ult_stop_ms := -100000


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Marques de CE Fantassin sur `enemy` (plan multijoueur E07, GDD Héros & compétences CA-12) : un nœud par héros,
## « RustMarks » pour le joueur 1 (et hors partie), « RustMarks<emplacement> » pour les autres ; seules celles du héros
## local sont affichées. Deux Fantassins sur le même ennemi gardent ainsi chacun leurs marques.
func marks_label(enemy: Node3D, create: bool) -> Label3D:
	var node_name: String = RustMarksScript.node_name_for(_h.slot)
	var label := enemy.get_node_or_null(node_name) as Label3D
	if label == null and create:
		label = RustMarksScript.attach(enemy, node_name, _h.slot, _h.is_local,
			float(_h.hero.get("passive", {}).get("mark_duration", 4.0)))
	return label


## Marques d'Emprise posées par ce héros sur `enemy` (0 sans marque).
func marks_on(enemy: Node3D) -> int:
	var label := marks_label(enemy, false) if is_instance_valid(enemy) else null
	return int(label.get("count")) if label != null else 0


## Pose `count` marques d'Emprise sur `enemy` (Fantassin seulement, vrais ennemis vivants).
func add(enemy: Node3D, count := 1) -> void:
	# Marques d’Emprise : uniquement sur de vrais ennemis (pas le mannequin du hub)
	if _h.hero_id != "fantassin" or not is_instance_valid(enemy) or not enemy.is_in_group("enemy") or enemy.get("is_dead") == true:
		return
	var label := marks_label(enemy, true)
	var base_marks := int(_h.hero.get("passive", {}).get("max_marks", 3))
	for i in maxi(count, 1):
		label.call("add_mark", base_marks + int(_h.stat("rust_marks_add")), base_marks)


## Touche de lame (boomerang) : arrache l’Emprise ; pendant la Tempête dévorante, le légendaire « Tempête
## d’Emprise » les arrache puis les repose (`special_params.storm_rust.marks`).
func blade_rust(enemy: Node3D, from_ult: bool) -> float:
	if from_ult and _h.special_count("storm_rust") > 0:
		var bonus := rip(enemy, false)
		add(enemy, int(ItemDB.special_param("storm_rust", "marks", 3.0)))
		return bonus
	return rip(enemy, not from_ult)


## Appelé par la lame quand elle touche : arrache les marques et renvoie les dégâts bonus.
func rip(enemy: Node3D, reduce_cooldown: bool) -> float:
	var label := marks_label(enemy, false)
	if label == null:
		return 0.0
	var marks := int(label.call("take_all"))
	if marks <= 0:
		return 0.0
	var p: Dictionary = _h.hero.get("passive", {})
	# Consumé (audit des héros 2026-12-05) : il dévore l'énergie arrachée, `passive.heal_per_mark` PV par marque
	var heal: float = float(p.get("heal_per_mark", 0.0)) * marks * _h.pvp_heal_mult()
	if heal > 0.0 and not _h._dead and _h.health < _h.max_health:
		_h.health = minf(_h.health + heal, _h.max_health)
		_h.health_changed.emit(_h.health, _h.max_health)
	if reduce_cooldown:
		# Plafond par lancer (`passive.cooldown_cut_max_per_throw`) : un groupe très marqué ne rend pas la lame aussitôt
		var cut := HeroKit.capped_cut(float(p.get("cooldown_cut_per_mark", 0.3)) * marks, _h._rust_cut_left)
		if _h._rust_cut_left >= 0.0:
			_h._rust_cut_left -= cut
		_h._skill_cooldown_left = maxf(_h._skill_cooldown_left - cut, 0.0)
	var new_fx := FantassinFx.enabled(_h)
	if new_fx:
		# Emprise arrachée : la brume de l'ennemi file vers le Fantassin qui la dévore
		FantassinFx.emprise_rip(_h.get_parent(), enemy.global_position, marks, _h)
	if _h._attack_sfx("emprise_rip") != "":
		Audio.play(_h._attack_sfx("emprise_rip"), enemy.global_position)
	if not new_fx:
		Fx.ground_hit(_h.get_parent(), enemy.global_position + Vector3(0, 0.1, 0), 0.6 + 0.3 * marks, Color(_h.HERO_ENERGY, 0.9), 0.2)
	if marks >= int(p.get("max_marks", 3)):
		# L'Emprise éclate autour de l'ennemi
		var radius := float(p.get("burst_radius", 2.5))
		var burst := float(p.get("burst_damage", 16.0))
		var others := HitQuery.disc(_h.get_world_3d(), enemy.global_position, radius, HitQuery.LAYER_ENEMY, [_h, enemy])
		for other in others:
			Combat.hit(other, burst, enemy.global_position, 4.0, _h._hero_opts({"area": true, "tag": "rust_burst"}))
		if new_fx:
			FantassinFx.emprise_burst(_h.get_parent(), enemy.global_position, radius)
		else:
			Fx.ground_hit(_h.get_parent(), enemy.global_position, radius, Color(_h.HERO_ENERGY.lightened(0.3), 0.95))
		if _h._attack_sfx("emprise_burst") != "":
			Audio.play(_h._attack_sfx("emprise_burst"), enemy.global_position)
		_h.add_shake(0.3)
		# Audit des héros 2026-12-05 : un éclat dans le vide ne charge plus l'ultime (un ultime toutes les 18 s sur un boss)
		if _h._burst_gain_lock_ticks <= 0 and not others.is_empty():
			_h._ult.gain("burst")
	return float(p.get("rip_damage_per_mark", 12.0)) * marks * _h.stat("skill_damage_mult")


## La lame (ou l'ultime) a touché un ennemi. La jauge est remplie par `_on_hit_landed_for_ult` (tous les coups).
## Lame boomerang qui touche (revue AAA du 2026-11-25) : elle était muette et sans arrêt sur image. Son de touche du
## héros et arrêt léger ; les lames de la Tempête (ultime) donnent un arrêt lourd, au plus une fois par
## `blade_ult_hitstop_gap_s` (`feedback.json`), le budget par seconde faisant le reste. Présentation seulement.
func on_blade_hit(from_ult: bool) -> void:
	if _h._attack_sfx("impact") != "":
		Audio.play(_h._attack_sfx("impact"), _h.global_position)
	if not from_ult:
		_h._hit_stop(Feedback.ms("hit"))
		return
	var now := Time.get_ticks_msec()
	if now - blade_ult_stop_ms >= int(float(Feedback.cfg.get("blade_ult_hitstop_gap_s", 0.35)) * 1000.0):
		blade_ult_stop_ms = now
		_h._hit_stop(Feedback.ms("heavy"))
