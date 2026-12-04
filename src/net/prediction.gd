extends RefCounted
## Prédiction du héros LOCAL de l'invité (ADR-0015 point 6 ; plan multijoueur E19 ; décision de l'essai E18a,
## `prototypes/rejeu-mouvement/README.md`). Le héros de l'invité simule son mouvement au tick même de l'entrée. L'hôte
## renvoie, environ 20 fois par seconde, un ACCUSÉ (`encode_ack`) : le dernier tick d'entrée de l'invité qu'il a
## appliqué, et l'état de son héros après ce tick (position, vitesse, étourdissement, coup du combo, recharge du dash).
##
## **Réconciliation** (`reconcile`) :
## - L'accusé est comparé à la position prédite au même tick. Sous `deadzone_m` (1 cm), l'écart est seulement reporté
##   sur la position actuelle, sans rejeu.
## - Au-delà, un corps fantôme repart de la position confirmée et rejoue les ticks pas encore
##   confirmés : `move_and_slide()` avec les vitesses que le contrôleur avait calculées (piste 1b de l'essai).
## - Pendant un recul décidé chez l'hôte, la vitesse rejouée suit le modèle du recul : décélération de 30 m/s² et
##   gravité, sans entrée.
## - Le héros prend la position rejouée. L'écart est gommé à l'image sous `smooth_max_m` (correction douce). Au-delà,
##   le héros est posé tel quel (saut visible, compté dans `counters.snaps`). Un recul reçu chez l'hôte arrive toujours
##   en retard d'un aller-retour : son écart (souvent près d'un mètre) est gommé jusqu'à `knockback_smooth_max_m` et
##   compté à part (`counters.knockbacks`). Il ressemble à un recul un peu plus rapide, pas à une téléportation.
##
## **Horloge** (`on_depth`) : l'hôte dit combien de trames de l'invité attendent dans son tampon. L'invité accélère ou
## ralentit son compte de ticks d'au plus `dilation_max` (±5 %, jamais Engine.time_scale). Sa trame du tick N arrive
## ainsi un peu avant que l'hôte en ait besoin.
##
## Les dégâts restent décidés par l'hôte : la prédiction ne touche qu'à la position, à la vitesse, à l'étourdissement, au
## coup du combo et à la recharge du dash (recalés par `player.gd > _resync_discrete`).
##
## Exemple : var p := Prediction.new(); p.record(tick, vel_in, floor_before, pos_after)   # à chaque pas du héros
##           var r := p.reconcile(Prediction.decode_ack(bytes), body.global_position)    # à chaque accusé

const NetClock := preload("res://src/net/net_clock.gd")

const DT := 1.0 / 60.0
## Décélération du recul (player.gd > KNOCKBACK_DECEL, GDD Combat F5).
const KNOCKBACK_DECEL := 30.0
## Taille d'un accusé : tick u32, position f32 ×3, vitesse f32 ×3, étourdissement u8, drapeaux u8, profondeur du
## tampon u8 (dixièmes de trame), trames manquées u8, coup du combo + 1 u8 (0 : aucun), recharge du dash en ticks u8,
## recharge de la compétence en ticks u16, blocage restant en ticks u8 (récupération d'une percée ou d'un piqué raté,
## d'une ruée de Brèche, préparation de l'ultime de Sévère et de Brèche : le héros n'avance pas), préparation de l'ultime
## restante + 1 u8 (0 : pas d'ultime en préparation).
const ACK_BYTES := 38
const ACK_FLOOR := 1
const ACK_DEAD := 2
## La percée en cours a touché chez l'hôte (sa récupération et le combo qui suit en dépendent, Demain-9).
const ACK_CONNECTED := 4
## Ticks gardés dans l'historique au plus (2 s) : au-delà, l'accusé est trop vieux pour servir.
const HISTORY_MAX := 120
## Stats qui changent le mouvement ou le rythme des gestes : l'hôte envoie les siennes (objets, forge, pactes,
## niveaux, ralentissements) au héros prédit de l'invité, qui les lit à la place des siennes (`player.gd > stat`).
## Écart de vitesse verticale (m/s) entre l'hôte et l'invité au tick confirmé au-delà duquel le rejeu suit la vitesse
## verticale de l'hôte jusqu'au sol (bond, rebond, recul : décidés chez l'hôte).
const VERTICAL_CARRY_MIN := 1.0
const MOTION_STATS: Array[String] = ["move_speed_mult", "dash_speed_mult", "jump_velocity_mult", "gravity_mult",
	"dash_cooldown_mult", "attack_speed_mult", "skill_cooldown_mult"]

## Réglages (net.json > prediction_*), voir `configure`.
var deadzone_m := 0.01
var smooth_max_m := 0.5
var knockback_smooth_max_m := 3.0
var buffer_target := 2.0
var dilation_gain := 4.0
var dilation_max := 0.05
## Gravité appliquée pendant un recul ou un blocage rejoué (m/s²) et freinage d'un héros bloqué au sol et en l'air
## (m/s²) : posés par le héros à chaque accusé (ses réglages × multiplicateurs) ; 0 tant qu'il ne l'a pas fait.
var gravity := 0.0
var lock_decel_floor := 0.0
var lock_decel_air := 0.0
## Corps de rejeu (mêmes formes de collision que le héros, calque 0) ; null : rejeu sans collision (tests purs).
var ghost: CharacterBody3D
## Facteur de vitesse du compte de ticks de l'invité (1 ± dilation_max).
var dilation := 1.0
## Mesures (sonde réseau, F3) : accusés reçus, accusés sans tick connu, alignements (départ, réapparition), rejeux,
## corrections douces (> 2 cm), sauts (> smooth_max_m), corrections d'un recul reçu chez l'hôte, écart prédit / confirmé
## (somme, nombre, max), trames manquées chez l'hôte.
var counters := {"acks": 0, "unmatched": 0, "aligned": 0, "replays": 0, "smooth": 0, "snaps": 0, "knockbacks": 0,
	"err_sum": 0.0, "err_n": 0, "err_max": 0.0, "starved": 0}

## [tick, position à la fin du pas, vitesse donnée à move_and_slide, au sol avant le pas, coup du combo (−1 : aucun),
## recharge du dash, recharge de la compétence (ticks), déplacement hors glissement AVANT lui (pas d'un kit), déplacement
## APRÈS lui, blocage restant (ticks), vitesse à la fin du pas, préparation de l'ultime (ticks, −1 : aucune)], du plus
## ancien au plus récent.
var _history: Array = []
## Faux jusqu'au premier accusé apparié : celui-là pose le héros au point d'apparition de l'hôte (alignement de départ,
## ni compté dans l'écart, ni compté comme saut ; de même pour le premier accusé après une réapparition).
var _aligned := false
## L'accusé précédent disait le héros à terre : le suivant qui le dit debout est une réapparition (saut légitime).
var _last_dead := false


## Lit les réglages `prediction_*` et `time_dilation_max` de net.json.
func configure(cfg: Dictionary) -> void:
	deadzone_m = float(cfg.get("prediction_deadzone_m", deadzone_m))
	smooth_max_m = float(cfg.get("prediction_smooth_max_m", smooth_max_m))
	knockback_smooth_max_m = float(cfg.get("prediction_knockback_smooth_max_m", knockback_smooth_max_m))
	buffer_target = float(cfg.get("prediction_buffer_target", buffer_target))
	dilation_gain = float(cfg.get("prediction_dilation_gain", dilation_gain))
	dilation_max = float(cfg.get("time_dilation_max", dilation_max))


## Note le pas du tick `tick` : vitesse donnée à move_and_slide, sol avant le pas, position à la fin du pas, trois états
## discrets comparés à l'hôte (`discrete_at` : coup du combo, recharges du dash et de la compétence) et les déplacements
## hors glissement (`pre` : pas d'un kit avant lui, `post` : après lui), rejoués tels quels.
func record(tick: int, vel_in: Vector3, floor_before: bool, pos_after: Vector3, combo := -1, dash_cd := 0, skill_cd := 0,
		pre := Vector3.ZERO, post := Vector3.ZERO, lock := 0, vel_out := Vector3.ZERO, ult_windup := -1) -> void:
	_history.append([tick, pos_after, vel_in, floor_before, combo, dash_cd, skill_cd, pre, post, lock, vel_out, ult_windup])
	if _history.size() > HISTORY_MAX:
		_history.pop_front()


## Vrai après le premier accusé apparié (héros posé au point d'apparition de l'hôte).
func is_aligned() -> bool:
	return _aligned


## Ticks pas encore confirmés par l'hôte.
func pending() -> int:
	return _history.size()


## [coup du combo, recharge du dash, recharge de la compétence, blocage, préparation de l'ultime] notés au tick `tick`
## ([] : tick inconnu). Comparés à l'accusé de l'hôte : un geste
## refusé ou décalé chez lui (trame fusionnée, coup reçu, ultime) décale le combo pour toute la suite des coups.
func discrete_at(tick: int) -> Array:
	for e: Array in _history:
		if int(e[0]) == tick:
			return [int(e[4]), int(e[5]), int(e[6]), int(e[9]), int(e[11])]
	return []


## Après un recalage des états discrets au tick `tick` : décale ce qui a été noté à ce tick et après lui (coup du combo
## de `combo_delta` modulo `combo_len`, recharges de `dash_delta` et `skill_delta`). Un accusé suivant (même tick quand le
## héros de l'hôte attend, ou plus récent) ne recale donc pas deux fois.
func shift_discrete(tick: int, combo_delta: int, combo_len: int, dash_delta: int, skill_delta := 0, lock_delta := 0) -> void:
	for e: Array in _history:
		if int(e[0]) < tick:
			continue
		if combo_delta != 0 and combo_len > 0:
			e[4] = posmod(posmod(int(e[4]), combo_len) + combo_delta, combo_len)
		e[5] = maxi(int(e[5]) + dash_delta, 0)
		e[6] = maxi(int(e[6]) + skill_delta, 0)
		e[9] = maxi(int(e[9]) + lock_delta, 0)


## Après un ultime recalé au tick `tick` (lancé en retard ici, ou arrêté) : l'historique à partir de ce tick ne le
## compare plus à l'hôte (sinon chaque accusé suivant le relancerait).
func mark_ult(tick: int) -> void:
	for e: Array in _history:
		if int(e[0]) >= tick:
			e[11] = -2   # recalé : ni « préparation » ni « rien »


## Position prédite au tick `tick` (null : tick inconnu).
func predicted_at(tick: int) -> Variant:
	for e: Array in _history:
		if int(e[0]) == tick:
			return e[1]
	return null


## Applique l'accusé `ack` (forme de `decode_ack`) ; `current` : position actuelle du héros. Renvoie {} si rien ne
## change, sinon {"pos" (position rejouée), "vel" (vitesse au bout du rejeu), "stagger" (ticks d'étourdissement
## restants, 0 si aucun), "err" (écart au tick confirmé), "move" (déplacement imposé au héros), "snap" (vrai au-delà de
## smooth_max_m, ou de knockback_smooth_max_m pendant un recul ou un élan vertical de l'hôte), "replayed" (ticks rejoués),
## "carried" (vrai si le rejeu a suivi la vitesse verticale de l'hôte : le héros doit la reprendre)}.
func reconcile(ack: Dictionary, current: Vector3) -> Dictionary:
	counters["acks"] = int(counters["acks"]) + 1
	var t := int(ack.get("tick", -1))
	while not _history.is_empty() and int(_history[0][0]) < t:
		_history.pop_front()
	if _history.is_empty() or int(_history[0][0]) != t:
		counters["unmatched"] = int(counters["unmatched"]) + 1   # accusé d'un tick que l'invité n'a pas (ou plus)
		return {}
	var base: Array = _history[0]
	var confirmed: Vector3 = ack["pos"]
	var err: Vector3 = confirmed - (base[1] as Vector3)
	var dead := int(ack.get("flags", 0)) & ACK_DEAD != 0
	var first := not _aligned or (_last_dead and not dead)   # départ, ou réapparition chez l'hôte : un saut voulu
	_aligned = true
	_last_dead = dead
	if not first:
		counters["err_sum"] = float(counters["err_sum"]) + err.length()
		counters["err_n"] = int(counters["err_n"]) + 1
		counters["err_max"] = maxf(float(counters["err_max"]), err.length())
	base[1] = confirmed
	var stagger := int(ack.get("stagger", 0))
	var knocked := stagger > 0
	# Blocage décidé chez l'hôte (percée ratée, piqué raté…) que l'invité n'avait pas, ou pas aussi long : rejoué au modèle
	var lock := int(ack.get("lock", 0))
	if lock <= int(base[9]):
		lock = 0
	# Élan vertical décidé chez l'hôte (bond de l'ultime, recul, rebond) : rejoué en chute libre jusqu'au sol
	var host_vy: Vector3 = ack.get("vel", Vector3.ZERO)
	var carry_vy := absf(host_vy.y - (base[10] as Vector3).y) > VERTICAL_CARRY_MIN
	var carried := carry_vy
	if err.length() < deadzone_m and not knocked and lock <= 0 and not carry_vy:
		if err.length() < 0.0005:
			return {}
		# Petit écart (reste d'un rejeu contre un obstacle, arrondi) : décalé sans rejeu, sinon il resterait pour toujours
		for i in range(1, _history.size()):
			_history[i][1] = (_history[i][1] as Vector3) + err
		return {"pos": current + err, "vel": ack.get("vel", Vector3.ZERO), "stagger": 0, "err": err, "move": err,
			"snap": false, "replayed": 0}
	counters["replays"] = int(counters["replays"]) + 1
	var p := confirmed
	var v: Vector3 = ack.get("vel", Vector3.ZERO)
	var on_floor := int(ack.get("flags", 0)) & ACK_FLOOR != 0
	var use_ghost := ghost != null and is_instance_valid(ghost) and ghost.is_inside_tree()
	if use_ghost:
		ghost.global_position = p
		ghost.velocity = Vector3.ZERO
		if on_floor:
			ghost.apply_floor_snap()
	for i in range(1, _history.size()):
		var e: Array = _history[i]
		var vin: Vector3 = e[2]
		stagger = maxi(stagger - 1, 0)
		lock = maxi(lock - 1, 0)
		if stagger > 0:
			# Recul décidé chez l'hôte : aucune entrée, décélération du recul et gravité (player.gd > _process_movement)
			var h := Vector3(v.x, 0.0, v.z).move_toward(Vector3.ZERO, KNOCKBACK_DECEL * DT)
			vin = Vector3(h.x, v.y if on_floor else v.y - gravity * DT, h.z)
		elif lock > 0:
			# Bloqué chez l'hôte : vitesse voulue nulle, freinage du contrôleur au sol ou en l'air, gravité
			var hl := Vector3(v.x, 0.0, v.z).move_toward(Vector3.ZERO, (lock_decel_floor if on_floor else lock_decel_air) * DT)
			vin = Vector3(hl.x, v.y if on_floor else v.y - gravity * DT, hl.z)
		elif carry_vy and not on_floor:
			# En l'air : l'élan de l'hôte, sous la gravité, jusqu'au sol. L'horizontale aussi : les vitesses notées ici
			# étaient celles d'un geste que l'hôte n'a pas fait (piqué prédit sans rebond, ou l'inverse)
			vin = Vector3(v.x, v.y - gravity * DT, v.z)
			e[2] = vin   # gardée : l'accusé suivant rejoue ce tick avec la même vitesse
		elif carry_vy:
			carry_vy = false   # posé : la suite reprend les vitesses notées ici
		var pre: Vector3 = e[7]
		var post: Vector3 = e[8]
		if use_ghost:
			if pre != Vector3.ZERO:
				ghost.move_and_collide(pre)   # pas d'un kit (Aller-retour de Demain-9), contre les murs comme à l'origine
			ghost.velocity = vin
			ghost.move_and_slide()
			ghost.global_position += post
			p = ghost.global_position
			v = ghost.velocity
			on_floor = ghost.is_on_floor()
		else:
			p += pre + vin * DT + post
			v = vin
		e[1] = p
		e[10] = v   # vitesse rejouée : l'accusé suivant compare l'élan de l'hôte à celle-ci, pas à l'ancienne prédiction
	var move := p - current
	# Élan vertical décidé chez l'hôte (rebond du piqué de Demain-9 sur un ennemi, bond) : comme un recul, il arrive un
	# aller-retour en retard et son écart est gommé au lieu d'être posé d'un coup (retour du test coop du 2026-12-03)
	var snap := move.length() > (knockback_smooth_max_m if knocked or carried else smooth_max_m)
	if first:
		counters["aligned"] = int(counters["aligned"]) + 1   # départ ou réapparition : point de l'hôte, pas une erreur
	elif (knocked or carried) and move.length() > smooth_max_m:
		counters["knockbacks"] = int(counters["knockbacks"]) + 1
	elif snap:
		counters["snaps"] = int(counters["snaps"]) + 1
	elif move.length() > 0.02:
		counters["smooth"] = int(counters["smooth"]) + 1
	return {"pos": p, "vel": v, "stagger": stagger, "err": err, "move": move, "snap": snap,
		"replayed": _history.size() - 1, "carried": carried}


## Profondeur moyenne `depth` du tampon de l'hôte (trames en attente après son tick) et trames manquées `starved`
## depuis l'accusé précédent : met à jour `dilation`. Renvoie la nouvelle valeur.
func on_depth(depth: float, starved: int) -> float:
	# Une trame manquée n'écarte plus l'hôte de la prédiction (son héros attend) : elle est comptée, mais seule la
	# profondeur moyenne règle l'avance. Forcer l'accélération à chaque manque remplissait le tampon jusqu'aux fusions
	# (trames fusionnées = appuis décalés d'un tick chez l'hôte, mesuré au harnais le 2026-11-22).
	counters["starved"] = int(counters["starved"]) + starved
	var error := buffer_target - depth
	# NetClock.dilation : 1 % par tick d'écart ; `dilation_gain` (4) : une trame d'écart = 4 % (≈ 25 ticks pour la rattraper)
	dilation = NetClock.dilation(error * dilation_gain, dilation_max)
	return dilation


## Écart moyen prédit / confirmé (m) sur les accusés reçus.
func mean_error() -> float:
	return float(counters["err_sum"]) / maxf(float(counters["err_n"]), 1.0)


## Accusé de l'hôte pour un invité. `tick` : dernier tick d'entrée de l'invité appliqué ; `pos`, `vel` : héros après ce
## tick ; `stagger` : ticks d'étourdissement restants ; `flags` : ACK_* ; `depth` : trames en attente (moyenne) ;
## `starved` : ticks sans trame depuis l'accusé précédent ; `combo` : coup du combo en cours (−1 : aucun) ; `dash_cd`,
## `skill_cd` : recharges restantes du dash et de la compétence en ticks ; `lock` : ticks où le héros reste bloqué ;
## `ult_windup` : préparation de l'ultime restante en ticks (−1 : aucune). Pure.
static func encode_ack(tick: int, pos: Vector3, vel: Vector3, stagger: int, flags: int, depth: float,
		starved: int, combo := -1, dash_cd := 0, skill_cd := 0, lock := 0, ult_windup := -1) -> PackedByteArray:
	var out := PackedByteArray()
	out.resize(ACK_BYTES)
	out.encode_u32(0, tick & 0xFFFFFFFF)
	for i in 3:
		out.encode_float(4 + i * 4, pos[i] if is_finite(pos[i]) else 0.0)
		out.encode_float(16 + i * 4, vel[i] if is_finite(vel[i]) else 0.0)
	out[28] = clampi(stagger, 0, 255)
	out[29] = flags & 0xFF
	out[30] = clampi(roundi(depth * 10.0), 0, 255)
	out[31] = clampi(starved, 0, 255)
	out[32] = clampi(combo + 1, 0, 255)
	out[33] = clampi(dash_cd, 0, 255)
	out.encode_u16(34, clampi(skill_cd, 0, 65535))
	out[36] = clampi(lock, 0, 255)
	out[37] = 0 if ult_windup < 0 else clampi(ult_windup + 1, 1, 255)
	return out


## Accusé lu : {"tick", "pos", "vel", "stagger", "flags", "depth", "starved", "combo", "dash_cd", "skill_cd", "lock",
## "ultw"} ; {} si la taille est fausse ou une valeur n'est pas finie. Pure.
static func decode_ack(bytes: PackedByteArray) -> Dictionary:
	if bytes.size() != ACK_BYTES:
		return {}
	var pos := Vector3(bytes.decode_float(4), bytes.decode_float(8), bytes.decode_float(12))
	var vel := Vector3(bytes.decode_float(16), bytes.decode_float(20), bytes.decode_float(24))
	if not (pos.is_finite() and vel.is_finite()):
		return {}
	return {"tick": int(bytes.decode_u32(0)), "pos": pos, "vel": vel, "stagger": int(bytes[28]), "flags": int(bytes[29]),
		"depth": float(bytes[30]) / 10.0, "starved": int(bytes[31]), "combo": int(bytes[32]) - 1, "dash_cd": int(bytes[33]),
		"skill_cd": int(bytes.decode_u16(34)), "lock": int(bytes[36]), "ultw": int(bytes[37]) - 1}


## Écart visuel restant après un tick : `offset` × `keep` (sous 1 mm : 0). Pure.
static func decay_offset(offset: Vector3, keep: float) -> Vector3:
	var o := offset * clampf(keep, 0.0, 1.0)
	return Vector3.ZERO if o.length() < 0.001 else o
