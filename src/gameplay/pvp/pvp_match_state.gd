extends RefCounted
## État économique d'une partie de Débordement : Rancune de chaque équipe, envois récents, monstres envoyés vivants, palier de
## rattrapage et prime. Les règles chiffrées sont dans `pvp_economy.gd` ; cette classe tient les compteurs et applique les
## refus (pas ouvert, plafond, Rancune insuffisante). Logique pure, pilotée par le serveur : ne crée aucun monstre.
##
## Exemple : var m := PvpMatchState.new(cfg, waves)
##   m.add_kill("rouge", 2.0, false, 1.5)            # un Faucheur tué en 1,5 s
##   var r := m.try_send("rouge", "pack", 120.0, 3)  # {"ok": true, "price": 8, "units": 4} ou {"ok": false, "reason": "..."}

const Eco := preload("res://src/gameplay/pvp/pvp_economy.gd")

var cfg: Dictionary
var waves: Dictionary
## Rancune par équipe.
var rancune := {"rouge": 0.0, "bleu": 0.0}
## Rancune propre gagnée (hors primes) sur les 60 dernières secondes : [temps, montant].
var _income: Dictionary = {"rouge": [], "bleu": []}
var _bounty: Dictionary = {"rouge": [], "bleu": []}
## Envois récents par équipe (temps en s) et monstres envoyés encore vivants chez l'adversaire.
var _sends: Dictionary = {"rouge": [], "bleu": []}
var sent_alive := {"rouge": 0, "bleu": 0}
## Palier de rattrapage de chaque équipe (0, 1, 2).
var tier := {"rouge": 0, "bleu": 0}
var _clock := 0.0


func _init(p_cfg: Dictionary, p_waves: Dictionary) -> void:
	cfg = p_cfg
	waves = p_waves


## Fait avancer l'horloge de partie (secondes).
func advance_clock(now_s: float) -> void:
	_clock = now_s


func _window_sum(list: Array) -> float:
	var total := 0.0
	for e: Array in list:
		if _clock - float(e[0]) < 60.0:
			total += float(e[1])
	return total


## Un monstre natif tué par `team` : Rancune de base avec fraîcheur.
func add_kill(team: String, xp: float, elite: bool, age_s: float) -> void:
	var gain := Eco.kill_rancune(xp, elite, age_s, cfg)
	rancune[team] = float(rancune[team]) + gain
	(_income[team] as Array).append([_clock, gain])


## Une vague vidée par `team` : bonus de vague propre sur la somme de ses kills.
func add_clean_wave(team: String, kill_sum: float, cleared_after_s: float) -> void:
	var gain := Eco.clean_wave_bonus(kill_sum, cleared_after_s, cfg)
	if gain > 0.0:
		rancune[team] = float(rancune[team]) + gain
		(_income[team] as Array).append([_clock, gain])


## Monstres que pose l'envoi `kind` à la vague `wave` : 0 pour une malédiction ou le cadeau (hors plafonds de vivants).
func send_monsters(kind: String, wave: int) -> int:
	if (cfg.get("curses", {}) as Dictionary).has(kind) or kind == "gift":
		return 0
	return Eco.send_units(kind, wave, cfg, waves) if (cfg.get("send_units", {}) as Dictionary).has(kind) else 1


## Motif de refus de l'envoi `kind` de `team` s'il était demandé maintenant, « » s'il partirait : "locked", "cap",
## "full", "funds" (mêmes contrôles et même ordre que `try_send` ; le menu d'envois s'en sert pour griser une ligne).
func send_refusal(team: String, kind: String, now_s: float, wave: int, room := -1) -> String:
	if not Eco.send_unlocked(kind, now_s, cfg):
		return "locked"
	var units := send_monsters(kind, wave)
	var other := "bleu" if team == "rouge" else "rouge"
	if not Eco.send_allowed(_sends[team], now_s, int(sent_alive[other]) + units, cfg):
		return "cap"
	if not Eco.send_fits(units, room):
		return "full"
	if float(rancune[team]) < float(Eco.send_price(kind, wave, cfg, waves)):
		return "funds"
	return ""


## Tentative d'envoi de `kind` par `team` à la vague `wave` (le temps est celui de `advance_clock`).
## Refus : "locked" (pas ouvert), "cap" (envois par minute ou envoyés vivants), "full" (CA-P17 : la moitié adverse n'a
## plus `units` places sous son plafond de vivants ; `room` = places libres, −1 = non vérifié), "funds" (Rancune
## insuffisante). Un refus ne débite jamais la Rancune.
func try_send(team: String, kind: String, now_s: float, wave: int, room := -1) -> Dictionary:
	_clock = now_s
	var refusal := send_refusal(team, kind, now_s, wave, room)
	if refusal != "":
		return {"ok": false, "reason": refusal}
	var price := Eco.send_price(kind, wave, cfg, waves)
	var units := send_monsters(kind, wave)
	var other := "bleu" if team == "rouge" else "rouge"
	rancune[team] = float(rancune[team]) - float(price)
	(_sends[team] as Array).append(now_s)
	sent_alive[other] = int(sent_alive[other]) + units
	return {"ok": true, "price": price, "units": units, "tier": int(tier[team])}


## Un monstre envoyé par `sender` vient de mourir ; si `killer_team` est l'équipe visée et que l'envoi était renforcé, elle
## touche la prime de rattrapage (bornée). Retourne la prime versée.
func on_sent_killed(sender: String, price_share: float, sender_tier: int) -> float:
	var victim := "bleu" if sender == "rouge" else "rouge"
	sent_alive[victim] = maxi(int(sent_alive[victim]) - 1, 0)
	var paid := Eco.bounty(sender_tier, price_share, _window_sum(_bounty[victim]), _window_sum(_income[victim]), cfg)
	if paid > 0.0:
		rancune[victim] = float(rancune[victim]) + paid
		(_bounty[victim] as Array).append([_clock, paid])
	return paid


## Un monstre envoyé par `sender` a quitté la partie sans être tué (Pétard qui explose seul, retrait, envoi annulé) :
## il libère sa place dans le plafond d'envoyés vivants, sans prime.
func release_sent(sender: String) -> void:
	var victim := "bleu" if sender == "rouge" else "rouge"
	sent_alive[victim] = maxi(int(sent_alive[victim]) - 1, 0)


## Met à jour les paliers de rattrapage depuis les PV des Foreuses (en %) et les niveaux moyens.
func update_tiers(core_rouge: float, core_bleu: float, level_rouge: float, level_bleu: float) -> void:
	var d := Eco.lead_index(core_rouge, core_bleu, level_rouge, level_bleu, cfg)
	tier["rouge"] = Eco.lead_tier(d, int(tier["rouge"]), cfg)
	tier["bleu"] = Eco.lead_tier(-d, int(tier["bleu"]), cfg)
