extends RefCounted
## Point d'entrée UNIQUE des dégâts (ADR-0004, GDD Combat & dégâts F1).
## Toute entité qui peut être touchée expose :
##   combat_profile() -> {"armor": float (points), "resist": {type: 0..1}, "invulnerable": bool, "dead": bool, "team": String}
##   on_damage(final: int, packet) -> void      (perte de PV, recul, réactions)
##   incoming_multiplier(packet) -> float       (facultatif : bouclier, étourdissement…)
##   on_hit_evaded(packet) -> void              (facultatif : coup ignoré par invulnérabilité, esquive lue)
## Les invulnérabilités sont vérifiées ICI, jamais par l'attaquant.

const CombatMath := preload("res://src/gameplay/combat/combat_math.gd")
const DamagePacket := preload("res://src/gameplay/combat/damage_packet.gd")
const Rng := preload("res://src/core/rng.gd")
const CombatEvents := preload("res://src/gameplay/combat/combat_events.gd")
const AreaCover := preload("res://src/gameplay/combat/area_cover.gd")
const GameData := preload("res://src/core/game_data.gd")
const PvpHeroCombat := preload("res://src/gameplay/pvp/pvp_hero_combat.gd")

static var _events: RefCounted
## Partie qui fige le combat une fois close (`MatchServer.end_match`) : plus aucun coup ne s'applique tant qu'elle est
## dans l'arbre et finie. Référence faible : une partie libérée (scène changée, test terminé) ne fige plus rien.
static var _halted_by: WeakRef


## Fige le combat tant que la partie `server` est finie (`is_over()`) et dans l'arbre. Appelé par `MatchServer.end_match` :
## après la victoire, les ennemis restants frappaient encore le héros derrière l'écran de fin (retour du 2026-12-10).
static func halt_for(server: Node) -> void:
	_halted_by = weakref(server) if server != null else null


## Vrai si le combat est figé : une partie close est encore en cours d'affichage.
static func halted() -> bool:
	if _halted_by == null:
		return false
	var s: Object = _halted_by.get_ref()
	if s == null or not (s is Node) or not (s as Node).is_inside_tree() or not s.has_method("is_over"):
		return false
	return bool(s.call("is_over"))


## Bus d'événements de combat (unique pour le processus).
static func events() -> RefCounted:
	if _events == null:
		_events = CombatEvents.new()
		_rebind_feedback()
	return _events


## Émetteur recréé (script de Combat rechargé) : Feedback s'y rebranche tout de suite, sans attendre sa prochaine
## image. Un coup porté dans la même image restait sinon sans recul ni chiffre (CI, hit_common_recoil_test, 2026-12-10).
static func _rebind_feedback() -> void:
	var tree := Engine.get_main_loop() as SceneTree
	if tree == null or tree.root == null:
		return
	var feedback := tree.root.get_node_or_null("Feedback")
	if feedback != null and feedback.has_method("_bind_combat_events"):
		feedback.call("_bind_combat_events")


## Résout et applique le paquet. Renvoie les dégâts infligés (0 = coup ignoré).
static func apply(packet: RefCounted, target: Object) -> int:
	packet.final_damage = 0
	if not Rng.is_authority():
		if packet.base > 0.0 and target != null and is_instance_valid(target):
			events().hit_predicted.emit(packet, target)   # mesure seulement : rien n'est appliqué chez l'invité
		return 0  # le serveur seul applique les dégâts (GDD Combat CA-11)
	if halted():
		return 0  # partie finie : plus aucun dégât, ni au héros ni aux ennemis
	if packet.base <= 0.0:
		return 0  # CA-01 : une base nulle n'émet aucun événement
	if target == null or not is_instance_valid(target) or not target.has_method("combat_profile"):
		return 0
	var profile: Dictionary = target.call("combat_profile")
	# Débordement : deux héros d'équipes de PvP différentes se touchent, même si leurs paquets portent la même équipe « hero »
	var duel := PvpHeroCombat.is_duel(packet, target)
	var ally: bool = packet.team != "" and packet.team == str(profile.get("team", "")) and not packet.friendly_fire and not duel
	# Débordement (lot 9) : face à un héros adverse, la cible donne son invulnérabilité propre au duel (dash borné,
	# réapparition rompue par une attaque… `HeroHurt.invulnerable_to_heroes`) ; absente hors PvP
	var invulnerable := bool(profile.get("invulnerable_duel", profile.get("invulnerable", false))) if duel else bool(profile.get("invulnerable", false))
	if not CombatMath.can_be_hit(invulnerable, bool(profile.get("dead", false)), ally):
		# Coup évité par invulnérabilité (dash) : la cible peut y réagir (esquive au dernier moment du héros)
		if not ally and not bool(profile.get("dead", false)) and target.has_method("on_hit_evaded"):
			target.call("on_hit_evaded", packet)
		return 0
	# Couvert : une zone d'effet ne traverse pas le décor (GDD Combat, cas limites ; `enemies.json > ai > area_cover`)
	if packet.area and AreaCover.blocks(packet, target):
		return 0
	var mult := 1.0
	if target.has_method("incoming_multiplier"):
		mult = float(target.call("incoming_multiplier", packet))
	# Attaquant qui module ses propres coups selon la cible (objets PvP du héros : `outgoing_multiplier`)
	var src: Variant = packet.source
	if is_instance_valid(src) and (src as Object).has_method("outgoing_multiplier"):
		mult *= float((src as Object).call("outgoing_multiplier", packet, target))
	var resist := float((profile.get("resist", {}) as Dictionary).get(packet.type, 0.0))
	# Débordement : critique contre un héros adverse amorti (×1,5 au lieu de ×2 ; `pvp.json > combat.crit_damage_ratio`)
	var crit_damage: float = PvpHeroCombat.duel_crit_damage(packet.crit_damage) if duel else packet.crit_damage
	var damage_stat: float = packet.damage_stat
	if duel:
		# Puissance PvP (F-E1) à la place de la stat de dégâts du PvE ; chance de critique bornée (F-E2) : un critique
		# tiré au-dessus de `crit_chance_max` est retiré au prorata, dans le flux `combat` du serveur
		damage_stat = PvpHeroCombat.duel_damage_stat(packet)
		var keep := PvpHeroCombat.crit_keep_chance(packet)
		if packet.is_crit and keep < 1.0 and not roll_crit(keep):
			packet.is_crit = false
	if not duel and packet.team == "hero":
		# F1 bis : la chaîne des multiplicateurs du héros (dégâts × critique × compétence) est compressée au-dessus
		# de `stats.json > damage_chain.free_until` ; les faiblesses de la cible (`mult`) restent hors chaîne
		var chain := damage_stat * (crit_damage if packet.is_crit else 1.0) * maxf(packet.chain_extra, 0.0)
		var cfg: Dictionary = GameData.get_domain("stats").get("damage_chain", {})
		mult *= CombatMath.chain_factor(chain, float(cfg.get("free_until", 0.0)), float(cfg.get("soft_cap", 0.0)))
	var final := CombatMath.resolve_damage(packet.base * mult, damage_stat, packet.is_crit,
			crit_damage, resist, float(profile.get("armor", 0.0)), packet.type == "physique")
	if duel and final > 0:
		# la couche PvP part du dégât flottant (pas de l'entier arrondi, qui gonflerait les petits paquets)
		var exact := CombatMath.resolve_damage_exact(packet.base * mult, damage_stat, packet.is_crit, crit_damage, resist,
				float(profile.get("armor", 0.0)), packet.type == "physique")
		final = PvpHeroCombat.final_damage(packet, target, exact, PvpHeroCombat.match_tick(target))
		if final <= 0:
			PvpHeroCombat.show_capped(packet, target)   # coup avalé par le plafond : l'attaquant le voit
	if final <= 0:
		return 0
	packet.final_damage = final
	target.call("on_damage", final, packet)
	var ev := events()
	# La cible peut n'en retirer qu'une partie (boss arrêté à un seuil de phase) : un coup qui ne retire rien ne
	# « touche » pas (pas de jauge d'ultime ni d'effets au toucher ; audit 2026-12-04 point 7)
	if int(packet.final_damage) > 0:
		ev.hit_landed.emit(packet, target)
	ev.damage_taken.emit(packet, target)
	if packet.is_crit:
		ev.crit.emit(packet, target)
	if is_instance_valid(target) and bool((target.call("combat_profile") as Dictionary).get("dead", false)):
		ev.killed.emit(target, packet.source)   # le drapeau de mort était faux avant ce coup : émis une seule fois
	return int(packet.final_damage)


## Raccourci : construit un paquet et l'applique. `opts` : type, damage_stat, is_crit, crit_damage, source,
## team, friendly_fire, area, soft, tag.
static func hit(target: Object, base: float, from: Vector3, knockback := 0.0, opts: Dictionary = {}) -> int:
	var p: RefCounted = DamagePacket.make(base, from, knockback)
	for key: String in opts:
		p.set(key, opts[key])
	return apply(p, target)


## Tirage du critique dans le flux `combat` (serveur seulement).
static func roll_crit(chance: float) -> bool:
	if chance <= 0.0:
		return false
	# Hors partie (hub, Cour) ou hors serveur, il n'y a pas de flux : pas de critique plutôt qu'une erreur
	var stream := Rng.stream("combat") if Rng.is_authority() and Rng.get_state() == Rng.State.SEEDED else null
	return stream != null and stream.chance(chance)
