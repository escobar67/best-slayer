extends RefCounted
## Compétence du héros : Lame boomerang du Fantassin (lancer en éventail, rappel, Moulinet-Lame, Estoc chargé
## armé, rattrapage) et départ de la compétence des autres héros (`roster_kit.gd`), invite et recharge du HUD, garde
## d'entraînement de Brèche au hub.
## Sorti de `player.gd` sans changement de comportement (audit AAA 2026-12-09, constat 24, partie 2) : l'état
## (`_boomerangs`, `_skill_cooldown_left`, `_manual_recall`, `_return_cut_ticks`…) reste sur le héros, lu et
## écrit ici par `_h`. Le héros garde des relais (`_use_skill`, `arm_charged_thrust`, `_spawn_boomerang`,
## `_has_boomerang_out`, `get_skill_cooldown_ratio`, `skill_prompt`, `practice_guard_impact`).
##
## Exemple (fait par `player.gd`) :
##   var skill := HeroSkill.new(hero)
##   skill.use()   # appui sur la compétence : lancer, rappel ou compétence du roster

const BoomerangScript := preload("res://src/gameplay/player/boomerang.gd")
const ItemDB := preload("res://src/gameplay/progression/item_database.gd")
const AimRules := preload("res://src/gameplay/player/aim_rules.gd")
const HeroKit := preload("res://src/gameplay/player/hero_kit.gd")
const FantassinFx := preload("res://src/vfx/fantassin_fx.gd")
const AttackRunner := preload("res://src/gameplay/combat/attack_runner.gd")

## Le héros (`player.gd`) : son état est lu et écrit ici.
var _h: CharacterBody3D


func _init(host: CharacterBody3D = null) -> void:
	_h = host


## Appui sur la compétence : refusé par `HeroKit.skill_refusal`, sinon compétence du roster, rappel ou lancer.
func use() -> void:
	var recast: bool = _h._roster_kit.has_recast() if _h._roster_kit else has_boomerang_out()
	if HeroKit.skill_refusal(_h._kit_state({"cooldown_left": _h._skill_cooldown_left, "recast": recast,
			"locked": _h._breche_locked() or _h._severe_casting() or _h._demain_casting() or (_h.hero_id == "breche" and _h.is_dashing)})) != HeroKit.OK:
		return
	_h.break_spawn_guard()   # une compétence qui part est une attaque (P-Réapparition, PvP) ; un appui refusé ne rompt rien
	# La compétence part : charge et piqué s'arrêtent. Le rappel de la lame du Fantassin garde la charge (Estoc chargé armé)
	if _h._roster_kit or not recast:
		_h._moves.cancel()
	if _h._roster_kit:
		var aim: Vector3 = _h.aim_forward()
		_h._roster_kit.use_skill(aim)
		if not recast:
			_h._skill_cooldown_left = _h._skill_cooldown_total()
		_h.skill_used.emit()
		return
	if recast:
		var recalled_primary := false
		for i in _h._boomerangs.size():
			var b = _h._boomerangs[i]
			if is_instance_valid(b):
				var recalled: bool = b.call("recall")
				if i == 0 and recalled:
					_h._manual_recall = true
					recalled_primary = true
		if recalled_primary and _h.special_count("unique_recall_blades") > 0:
			var aim := AimRules.vector(_h.aim_yaw, maxf(_h.aim_pitch, 0.0))   # même hauteur que la lame principale
			var count := int(ItemDB.special_param("unique_recall_blades", "count", 4.0))
			var spread := ItemDB.special_param("unique_recall_blades", "spread_rad", 0.6)
			for i in count:
				var angle := lerpf(-spread * 0.5, spread * 0.5, float(i) / maxf(count - 1, 1))
				spawn_boomerang(aim.rotated(Vector3.UP, angle), false)
		return
	# Lame vers le viseur, en hauteur aussi (un viseur baissé la garde à plat : à 1,1 m elle touche déjà les ennemis au sol)
	var dir := AimRules.vector(_h.aim_yaw, maxf(_h.aim_pitch, 0.0))
	_h._manual_recall = false
	_h.body.rotation.y = _h.aim_yaw
	_h._boomerangs.clear()
	if spin_throw_open():
		spin_throw(dir)
		return
	# « Boomerang Jumeau » et « Lame de renfort » : lames supplémentaires en éventail, sans limite de nombre
	var total: int = 1 + _h.special_count("twin_boomerang") + roundi(_h.stat("blade_count_add"))
	var spread := HeroKit.blade_fan_step(total, ItemDB.special_param("twin_boomerang", "angle_deg", 22.0),
			float(_h.hero.get("skill", {}).get("max_fan_deg", 75.0)))
	for i in total:
		spawn_boomerang(dir.rotated(Vector3.UP, HeroKit.blade_fan_offset(i, spread)), i == 0)
	_h._skill_cooldown_left = _h._skill_cooldown_total()
	_h._rust_cut_left = float(_h.hero.get("passive", {}).get("cooldown_cut_max_per_throw", -1.0))
	Audio.play(_h._attack_sfx("blade_throw", "blade_throw"), _h.global_position)
	if _h.hero_id == "fantassin" and FantassinFx.enabled(_h):
		FantassinFx.blade_throw(_h.get_parent(), _h.global_position + Vector3.UP * 1.1, dir, _h.stat("sword_reach_mult"))
	_h._squash(Vector3(1.15, 0.9, 1.15))
	_h.skill_used.emit()


## Moulinet-Lame (audit des héros 2026-12-05, §3.2 n° 3 ; `combos > spin_throw`) : vrai pendant les ticks actifs du
## Moulinet et les `late_ticks` ticks suivants.
func spin_throw_open() -> bool:
	var c: Dictionary = _h.hero.get("combos", {}).get("spin_throw", {})
	if c.is_empty() or not _h.is_attacking or _h._variant != "pause" or _h.hero_id != "fantassin":
		return false
	if _h._attack_runner.phase == AttackRunner.Phase.ACTIVE:
		return true
	return _h._attack_runner.phase == AttackRunner.Phase.RECOVERY \
		and int(_h._attack_runner.phases[2]) - _h._attack_runner.ticks_left() < int(c.get("late_ticks", 6))


## Lance `blades` lames en cercle autour du héros (dégâts et portée réduits) ; la première est la lame principale.
func spin_throw(dir: Vector3) -> void:
	var c: Dictionary = _h.hero["combos"]["spin_throw"]
	var count := maxi(int(c.get("blades", 8)), 1)
	var flat := Vector3(dir.x, 0.0, dir.z).normalized()
	for i in count:
		spawn_boomerang(flat.rotated(Vector3.UP, TAU * float(i) / float(count)), i == 0)
		var blade: Node3D = _h._boomerangs[_h._boomerangs.size() - 1]
		blade.set("damage", float(blade.get("damage")) * float(c.get("damage_mult", 0.5)))
		blade.set("max_distance", float(c.get("range", 6.0)) * _h.stat("blade_range_mult"))
	_h._skill_cooldown_left = _h._skill_cooldown_total()
	_h._rust_cut_left = float(_h.hero.get("passive", {}).get("cooldown_cut_max_per_throw", -1.0))
	Audio.play(_h._attack_sfx("blade_throw", "blade_throw"), _h.global_position)
	if FantassinFx.enabled(_h):
		FantassinFx.moulinet(_h.get_parent(), _h.global_position, flat, float(c.get("range", 6.0)) * 0.5, _h.stat("sword_reach_mult"))
	_h.combo_cue.emit("spin_throw")
	_h.skill_used.emit()


## Estoc chargé armé (audit des héros 2026-12-05, §3.2 n° 4 ; `combos > armed_thrust`) : appelé au relâchement de
## l'Estoc chargé. Dans la fenêtre de rappel, le bonus de rappel est multiplié et le début de la ruée est invulnérable.
func arm_charged_thrust() -> bool:
	var c: Dictionary = _h.hero.get("combos", {}).get("armed_thrust", {})
	if c.is_empty() or _h._return_cut_ticks <= 0:
		return false
	_h._consume_return_cut()
	_h._return_cut_mult = float(c.get("bonus_mult", 2.0))
	_h._lunge_invuln_pending = int(c.get("invulnerable_ticks", 4))   # converti par `start_lunge`, qui connaît la durée
	_h.combo_cue.emit("armed_thrust")
	return true


## Lance une lame boomerang vers `dir` ; la lame principale (`primary`) cache la croix du dos et rend la recharge au rattrapage.
func spawn_boomerang(dir: Vector3, primary: bool) -> void:
	var boomerang := BoomerangScript.new() as Node3D
	boomerang.set("thrower", _h)
	boomerang.set("direction", dir)
	boomerang.set("damage", _h.skill_damage * _h.stat("skill_damage_mult"))
	boomerang.set("chain_extra", _h.stat("skill_damage_mult"))
	boomerang.set("max_distance", _h.skill_range * _h.stat("blade_range_mult"))
	boomerang.set("return_damage_mult", _h.stat("blade_return_mult"))
	_h.get_parent().add_child(boomerang)
	boomerang.global_position = _h.global_position + Vector3(0.0, 1.1, 0.0) + dir * 0.8
	if primary:
		boomerang.connect("caught", on_boomerang_caught)
		# La croix quitte le dos du Fantassin pendant le vol (bible §5)
		set_back_blades_visible(false)
		# Méthode liée, pas de fonction anonyme qui capture le héros : la connexion meurt avec lui (audit point 73)
		boomerang.tree_exited.connect(set_back_blades_visible.bind(true))
	_h._boomerangs.append(boomerang)


## Montre ou cache la croix de lames du dos du Fantassin.
func set_back_blades_visible(on: bool) -> void:
	if not _h.is_inside_tree():
		return
	var model := _h.get_node_or_null("Body/Model")   # ancien ou nouveau modèle (le chemin du squelette diffère)
	var blades := model.find_child("Lames", true, false) as Node3D if model != null else null
	if blades:
		blades.visible = on


## Vrai tant qu'une lame lancée est en vol.
func has_boomerang_out() -> bool:
	for b in _h._boomerangs:
		if is_instance_valid(b) and not b.is_queued_for_deletion():
			return true
	return false


## Lame principale rattrapée : recharge rendue, et après un rappel, fenêtre de la Tranche de retour.
func on_boomerang_caught() -> void:
	Audio.play(_h._attack_sfx("blade_catch", "blade_catch"), _h.global_position)
	if _h.hero_id == "fantassin" and FantassinFx.enabled(_h):
		FantassinFx.blade_catch(_h.get_parent(), _h.global_position + Vector3.UP * 1.2)
	_h._skill_cooldown_left *= 1.0 - _h.skill_catch_refund
	if bool(_h._hero_light().get("body_flash_on_catch", true)):
		_h._flash(_h.HERO_ENERGY)
	if _h._manual_recall and not _h._dead:
		_h._return_cut_ticks = int(_h.hero.get("skill", {}).get("return_cut_ticks", 18))
		_h._pulse_sword(3.5)
		_h.combo_cue.emit("return_cut_ready")
	_h._manual_recall = false


## Part de recharge restante de la compétence (0 à 1, HUD) ; 1 tant qu'une lame vole.
func cooldown_ratio() -> float:
	if _h.replica and not _h.predicted and _h._net_skill_ratio >= 0.0:
		return _h._net_skill_ratio
	if has_boomerang_out():
		return 1.0
	return _h._skill_cooldown_left / _h._skill_cooldown_total()


## Texte de l'invite de la compétence (HUD).
func prompt() -> String:
	if _h._roster_kit and _h._roster_kit.has_recast():
		return _h.tr("Lancer les remparts") if _h.hero_id == "breche" else _h.tr("Retour")
	if _h.hero_id == "fantassin" and has_boomerang_out():
		return _h.tr("Rappeler la lame")
	return str(_h.hero.get("skill", {}).get("name", _h.tr("Lame")))


## Hub : coup du mannequin encaissé par la garde de Brèche (vrai si encaissé).
func practice_guard_impact() -> bool:
	if not _h.hub_mode or _h.hero_id != "breche" or _h._roster_kit.guard_left <= 0.0:
		return false
	_h._roster_kit.store_impact(8.0)
	Audio.play(_h._attack_sfx("parry", "shield_block"), _h.global_position)
	return true
