extends RefCounted
## Jauge de déséquilibre d'un boss (GDD Boss scriptés R6, F2, R10). Logique pure, en ticks (ADR-0006).
##
## Gains par coup qui touche : normal +1, finisher +8, lame +3 (+6 dans le dos : angle > 120° avec l'avant du boss),
## projectile renvoyé +25, orbe géant renvoyé +35 ; gains propres aux autres kits par étiquette (`tag_gains`, audit du
## 2026-12-04 point 8 : Brèche, Sévère et Demain-9 n'avaient que +1). Seuil `threshold × (1 + per_extra × (N − 1))`.
## Jauge pleine → Étourdi `stun_time` s, dégâts reçus × `damage_taken_mult`, puis jauge à 0.
## Hors Étourdi et **hors attaque** (aucun coup reçu depuis `decay_delay` s), la jauge baisse de `decay_per_s`
## par seconde. Pendant l'Étourdi, les coups ne remplissent rien.
##
## Exemple :
##   var st := BossStagger.new(bosses["stagger"], heroes, bosses["coop"]["stagger_per_extra_hero"])
##   if st.add_hit("finisher", false): enter_stunned()
##   if st.tick(): stun_is_over()

const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")

var threshold := 100.0
var value := 0.0
var decay_per_tick := 5.0 / 60.0
## Ticks sans coup reçu avant que la jauge recommence à baisser (R6 « hors attaque »)
var decay_delay_ticks := 60
var _ticks_since_hit := 1 << 30
var stun_ticks := 180
var damage_taken_mult := 1.25
var back_angle_deg := 120.0
var gains: Dictionary = {}
## Gains par étiquette des autres kits ({étiquette: gain}, `bosses.json > stagger > tag_gains`)
var tag_gains: Dictionary = {}
## Ticks d'étourdissement restants (0 = pas étourdi)
var stun_left := 0


func _init(cfg: Dictionary = {}, heroes: int = 1, per_extra_hero: float = 0.5) -> void:
	threshold = threshold_for(float(cfg.get("threshold", 100.0)), per_extra_hero, heroes)
	decay_per_tick = float(cfg.get("decay_per_s", 5.0)) / float(BossRules.TICKS_PER_SECOND)
	stun_ticks = BossRules.to_ticks(float(cfg.get("stun_time", 3.0)))
	decay_delay_ticks = BossRules.to_ticks(float(cfg.get("decay_delay", 1.0)))
	damage_taken_mult = float(cfg.get("damage_taken_mult", 1.25))
	back_angle_deg = float(cfg.get("back_angle_deg", 120.0))
	gains = {
		"normal": float(cfg.get("gain_normal", 1.0)),
		"finisher": float(cfg.get("gain_finisher", 8.0)),
		"blade": float(cfg.get("gain_blade", 3.0)),
		"blade_back": float(cfg.get("gain_blade_back", cfg.get("gain_blade_rear", 6.0))),
		"reflect": float(cfg.get("gain_reflect", 25.0)),
		"reflect_giant": float(cfg.get("gain_reflect_giant", cfg.get("gain_giant_reflect", 35.0))),
	}
	tag_gains = (cfg.get("tag_gains", {}) as Dictionary).duplicate()


## F2 / R10 : seuil de la jauge pour N héros.
static func threshold_for(base: float, per_extra_hero: float, heroes: int) -> float:
	return base * (1.0 + per_extra_hero * float(maxi(heroes, 1) - 1))


## Vrai si `origin` (point d'impact) est dans le dos du boss : angle > `angle_deg` avec son avant.
static func is_back_hit(boss_forward: Vector3, boss_pos: Vector3, origin: Vector3, angle_deg: float) -> bool:
	var to_hit := origin - boss_pos
	to_hit.y = 0.0
	var fwd := boss_forward
	fwd.y = 0.0
	if to_hit.length_squared() < 0.0001 or fwd.length_squared() < 0.0001:
		return false
	return rad_to_deg(fwd.normalized().angle_to(to_hit.normalized())) > angle_deg


## Gain pour une étiquette de coup (« finisher », « blade », « blade_ult », « reflect », « reflect_giant », puis
## `tag_gains` : « remparts », « braise », « retour_marque »…). Étiquette inconnue : gain normal.
func gain_for(tag: String, from_back: bool) -> float:
	match tag:
		"finisher":
			return gains["finisher"]
		"blade", "blade_ult":
			return gains["blade_back"] if from_back else gains["blade"]
		"reflect":
			return gains["reflect"]
		"reflect_giant", "giant_reflect":
			return gains["reflect_giant"]
	return float(tag_gains.get(tag, gains["normal"]))


func is_stunned() -> bool:
	return stun_left > 0


## Multiplicateur des dégâts reçus (×1,25 pendant l'Étourdi).
func taken_mult() -> float:
	return damage_taken_mult if is_stunned() else 1.0


## Ajoute le gain d'un coup. Renvoie true si ce coup vient de remplir la jauge (début de l'Étourdi).
func add_hit(tag: String, from_back: bool = false) -> bool:
	if is_stunned():
		return false
	_ticks_since_hit = 0
	value = minf(value + gain_for(tag, from_back), threshold)
	if value >= threshold:
		stun_left = stun_ticks
		return true
	return false


## Ajoute un gain direct (œuf brisé…). Compte comme un coup pour le délai de décroissance.
## Renvoie true si la jauge vient de se remplir (début de l'Étourdi).
func add_amount(amount: float) -> bool:
	if is_stunned() or amount <= 0.0:
		return false
	_ticks_since_hit = 0
	value = minf(value + amount, threshold)
	if value >= threshold:
		stun_left = stun_ticks
		return true
	return false


## Avance d'un tick. Renvoie true au tick où l'Étourdi se termine (la jauge revient alors à 0).
func tick(allow_decay := true) -> bool:
	if is_stunned():
		stun_left -= 1
		if stun_left <= 0:
			stun_left = 0
			value = 0.0
			return true
		return false
	_ticks_since_hit += 1
	if allow_decay and _ticks_since_hit > decay_delay_ticks:
		value = maxf(value - decay_per_tick, 0.0)
	return false
