extends Node
## Boss commun du centre du Débordement (GDD multijoueur-pvp.md D2 R8, audit `pvp-equilibrage-objets-rancune-2026-12-13.md`
## §3.6). Serveur seul. À l'ouverture des Brèches de `boss_breaches_s` (11:30, 17:30), le boss `centre_boss.boss_id` sort
## dans la fosse ; il ne vise que les héros présents dans la fosse (méta `pvp_zone` = « centre ») et n'en sort pas (les
## barrières ouvertes ne laissent passer que les héros). Les dégâts de chaque équipe sont comptés ; à sa mort, l'équipe qui
## en a fait le plus gagne la Rancune (35 × s(w), rattrapage), une offre de boss par héros et +6 % de Foreuse. À la
## fermeture des Brèches, un boss encore en vie se retire (on le bat dans la fenêtre de 45 s ou pas du tout).
##
## Exemple : var cb := CentreBoss.new(); director.add_child(cb); cb.setup(director)
##   cb.on_breach(true, 690.0)   # ouverture de la Brèche de 11:30 → le boss apparaît

const GameData := preload("res://src/core/game_data.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const Rules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const Eco := preload("res://src/gameplay/pvp/pvp_economy.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")

## Le boss sort : `slot` = index dans `boss_breaches_s`.
signal appeared(boss: Node, slot: int)
## Le boss est battu : `winner` (« » si personne), dégâts par équipe, récompense versée.
signal defeated(winner: String, damage: Dictionary, reward: Dictionary)
## Le boss se retire à la fermeture des Brèches, sans vainqueur.
signal withdrew
## Récompense partielle versée au retrait : Rancune par équipe, au prorata de ses dégâts (`Rules.centre_boss_partial`).
signal partial_rewarded(rancune: Dictionary)

const BOSS_SCENES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
}

var director: Node
var boss: Node3D
## Dégâts infligés au boss en cours, par équipe.
var damage := {"rouge": 0.0, "bleu": 0.0}
var last_team := ""
var _spawned_slots: Array[int] = []
## Douche de lumière froide sur la fosse tant que le boss y est (mise en scène du combat du centre).
var _spot: SpotLight3D


## Branche le boss commun sur le directeur du Débordement.
func setup(p_director: Node) -> void:
	director = p_director
	name = "CentreBoss"
	Combat.events().damage_taken.connect(_on_damage)


func _exit_tree() -> void:
	if Combat.events().damage_taken.is_connected(_on_damage):
		Combat.events().damage_taken.disconnect(_on_damage)


func alive() -> bool:
	return is_instance_valid(boss) and not bool(boss.get("is_dead"))


## Appelé par le directeur à chaque changement des Brèches (et une fois par seconde, pour une partie reprise en cours de
## Brèche) : `opens_at` = début de la Brèche ouverte.
func on_breach(open: bool, opens_at: float) -> void:
	if not open:
		if alive():
			_withdraw()
		return
	var slot := Rules.centre_boss_slot(opens_at, director.get("deb"))
	if slot < 0 or _spawned_slots.has(slot) or alive():
		return
	_spawned_slots.append(slot)
	_spawn(slot)


func _spawn(slot: int) -> void:
	var deb: Dictionary = director.get("deb")
	var c: Dictionary = deb.get("centre_boss", {})
	var boss_id := str(c.get("boss_id", "contremaitre"))
	var path := str(BOSS_SCENES.get(boss_id, ""))
	if path == "" or not ResourceLoader.exists(path):
		push_error("Boss commun introuvable : " + boss_id)
		return
	var wm: Node = director.get("wave_manager")
	var layout: Dictionary = director.get("layout")
	var w := maxi(int(wm.get("current_wave")), 1)
	var hp := Rules.centre_boss_hp(WaveComposer.health_multiplier(w, wm.get("cfg"), 1), deb)
	boss = (load(path) as PackedScene).instantiate() as Node3D
	boss.set_meta("pvp_zone", "centre")
	boss.set_meta("pvp_centre", true)
	boss.set("arena_edge", float(layout.get("pit_radius", 11.0)) * float(c.get("edge_share", 0.7)))
	wm.add_child(boss)
	if boss is CollisionObject3D:
		(boss as CollisionObject3D).collision_mask |= Rules.ENEMY_ONLY_LAYER   # barrières de la fosse ouvertes : bloqué
	boss.global_position = Vector3(0.0, 0.3, 0.0)
	# PV fixés par la formule du mode (pas d'échelle coop : les deux équipes se le disputent)
	boss.set("max_health", hp)
	boss.set("health", hp)
	if boss.has_signal("boss_health_changed"):
		boss.emit_signal("boss_health_changed", hp, hp)
	damage = {"rouge": 0.0, "bleu": 0.0}
	last_team = ""
	boss.connect("died", _on_died)
	if wm.has_signal("boss_spawned"):
		wm.emit_signal("boss_spawned", boss)   # barre de boss du HUD
	Audio.play("boss_spawn", boss.global_position)
	_light(true)
	appeared.emit(boss, slot)


func _light(on: bool) -> void:
	var c: Dictionary = (director.get("deb") as Dictionary).get("centre_boss", {})
	if _spot == null:
		_spot = SpotLight3D.new()
		_spot.name = "LumiereFosse"
		_spot.light_color = Color(str(c.get("spot_color", "#cfe3ff")))
		_spot.spot_range = 26.0
		_spot.spot_angle = float(c.get("spot_angle_deg", 32.0))
		_spot.shadow_enabled = true
		_spot.light_energy = 0.0
		(director.get("wave_manager") as Node).add_child(_spot)
		_spot.global_position = Vector3(0.0, 18.0, 0.0)
		_spot.look_at(Vector3(0.0, 0.0, 0.01), Vector3.FORWARD)
	var t := _spot.create_tween()
	t.tween_property(_spot, "light_energy", float(c.get("spot_energy", 6.0)) if on else 0.0, 1.2 if on else 2.0)


func _on_damage(packet: RefCounted, target: Object) -> void:
	if target != boss or not alive():
		return
	var team: String = director.call("team_of", packet.get("source"))
	if team == "":
		return
	damage[team] = float(damage[team]) + float(packet.get("final_damage"))
	last_team = team


func _on_died(_b: Node) -> void:
	var deb: Dictionary = director.get("deb")
	var winner := Rules.centre_boss_winner(damage, last_team, deb)
	var reward := {}
	if winner != "":
		reward = _reward(winner, deb)
	boss = null
	_light(false)
	defeated.emit(winner, damage.duplicate(), reward)


func _pay_partial(boss_max_hp: float) -> void:
	var deb: Dictionary = director.get("deb")
	var w := maxi(int((director.get("wave_manager") as Node).get("current_wave")), 1)
	var paid := Rules.centre_boss_partial(damage, boss_max_hp, Eco.scale(w, director.get("waves_cfg")), deb)
	var bank: Dictionary = (director.get("state") as RefCounted).get("rancune")
	var any := false
	for team: String in paid:
		if float(paid[team]) > 0.0:
			bank[team] = float(bank[team]) + float(paid[team])
			any = true
	if any:
		partial_rewarded.emit(paid)


## Verse la récompense à `winner` : Rancune (rattrapage), offre de boss pour chacun de ses héros, réparation de sa Foreuse.
func _reward(winner: String, deb: Dictionary) -> Dictionary:
	var state: RefCounted = director.get("state")
	var wm: Node = director.get("wave_manager")
	var w := maxi(int(wm.get("current_wave")), 1)
	var fr: Node = director.call("foreuse", "rouge")
	var fb: Node = director.call("foreuse", "bleu")
	var lead := 0.0
	if fr != null and fb != null:
		lead = Eco.lead_index(float(fr.call("ratio")) * 100.0, float(fb.call("ratio")) * 100.0,
			float(director.call("_avg_level", "rouge")), float(director.call("_avg_level", "bleu")), deb)
		if winner == "bleu":
			lead = -lead
	var tier := int((state.get("tier") as Dictionary).get(winner, 0))
	var reward := Rules.centre_boss_reward(Eco.scale(w, director.get("waves_cfg")), tier, lead, deb)
	var bank: Dictionary = state.get("rancune")
	bank[winner] = float(bank[winner]) + float(reward["rancune"])
	var f: Node = director.call("foreuse", winner)
	if f != null and float(reward["repair"]) > 0.0:
		f.call("repair", float(reward["repair"]))
	var server: Node = director.get("server")
	if is_instance_valid(server):
		for h: Node in director.call("_team_heroes", winner, false):
			server.call("reserve_offer", int(server.call("slot_of_hero", h)), true)
	return reward


## Fermeture des Brèches : le boss encore en vie se retire (il rentre sous terre), sans vainqueur. Chaque équipe touche
## une part de la Rancune du boss au prorata de ses dégâts (`centre_boss.partial_rancune_mult`) ; ni réparation ni offre.
func _withdraw() -> void:
	var b := boss
	boss = null
	_pay_partial(float(b.get("max_health")) if b.get("max_health") != null else 0.0)
	if b.is_connected("died", _on_died):
		b.disconnect("died", _on_died)
	b.set_physics_process(false)
	b.set_process(false)
	b.remove_from_group("boss")
	b.remove_from_group("enemy")
	var t := b.create_tween()
	var s := float((director.get("deb").get("centre_boss", {}) as Dictionary).get("vanish_s", 0.8))
	t.tween_property(b, "global_position:y", b.global_position.y - 6.0, s).set_ease(Tween.EASE_IN)
	t.tween_callback(b.queue_free)
	_light(false)
	withdrew.emit()
