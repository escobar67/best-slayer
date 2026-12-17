extends RefCounted
## Jauge d'ultime (GDD Héros & compétences R4, F2) : modèle pur, sans nœud ni interface.
## Gains lus dans `heroes/<id>.json` > `ultimate` : `gain_hit` (par ennemi touché), `gain_kill`, `gain_burst`
## (éclat de ferraille), `gain_interrupt` (préparation ennemie interrompue), `gain_per_5_damage_taken`.
## Plafond `charge_max`. Les coups de l'ultime (étiquettes `ultimate.tags`) ne remplissent pas la jauge.
## La jauge ne se vide jamais seule ; elle est conservée à la mort (le héros ne la remet pas à zéro en mourant)
## et vaut 0 en début de partie (nouvelle instance). Tenue par le serveur (TR-heros-002) : seuls les événements
## de Combat, émis par l'autorité, la remplissent.

signal changed(value: float, maximum: float)
## Émis une seule fois quand la jauge atteint son plafond.
signal filled

## Événements de gain et clé correspondante dans les données.
const GAIN_KEYS := {
	"hit": "gain_hit",
	"kill": "gain_kill",
	"burst": "gain_burst",
	"interrupt": "gain_interrupt",
}
## Tranche de dégâts subis qui rapporte `gain_per_5_damage_taken` (F2).
const DAMAGE_SLICE := 5.0

var charge := 0.0
var max_charge := 100.0
var gains := {}
var damage_gain := 0.0
## Étiquettes des coups de l'ultime du héros (ne remplissent pas la jauge).
var ultimate_tags: Array = []
var _damage_acc := 0.0


## Configure la jauge depuis le bloc `ultimate` d'une fiche de héros. Une clé absente vaut 0 (aucun gain).
func configure(ultimate: Dictionary) -> void:
	max_charge = maxf(float(ultimate.get("charge_max", 100.0)), 1.0)
	gains.clear()
	for event: String in GAIN_KEYS:
		gains[event] = float(ultimate.get(GAIN_KEYS[event], 0.0))
	damage_gain = float(ultimate.get("gain_per_5_damage_taken", 0.0))
	ultimate_tags = (ultimate.get("tags", []) as Array).duplicate()
	charge = minf(charge, max_charge)


## Gain pour `count` occurrences d'un événement (`hit`, `kill`, `burst`, `interrupt`). Renvoie le gain réel.
func gain(event: String, count := 1) -> float:
	return add(float(gains.get(event, 0.0)) * maxi(count, 0))


## Gain d'un événement multiplié par `mult` (Débordement : gains sur les monstres ×`ult_monster_gain_mult`).
func gain_scaled(event: String, mult: float) -> float:
	return add(float(gains.get(event, 0.0)) * maxf(mult, 0.0))


## Gain d'un coup porté : ignoré si son étiquette est celle de l'ultime.
func gain_hit(tag: String) -> float:
	if tag in ultimate_tags:
		return 0.0
	return gain("hit")


## Dégâts subis : +`gain_per_5_damage_taken` par tranche complète de 5, le reste est gardé pour la suite.
func take_damage(amount: float) -> float:
	if amount <= 0.0:
		return 0.0
	_damage_acc += amount
	var slices := floori(_damage_acc / DAMAGE_SLICE)
	_damage_acc -= slices * DAMAGE_SLICE
	return add(damage_gain * slices)


## Ajout brut, plafonné. Renvoie le gain réel.
func add(amount: float) -> float:
	if amount <= 0.0:
		return 0.0
	var before := charge
	charge = minf(charge + amount, max_charge)
	if charge != before:
		changed.emit(charge, max_charge)
		if charge >= max_charge and before < max_charge:
			filled.emit()
	return charge - before


func is_full() -> bool:
	return charge >= max_charge


func ratio() -> float:
	return charge / max_charge


## Vide la jauge si elle est pleine (lancement de l'ultime). Renvoie false sans rien changer sinon.
func consume() -> bool:
	if not is_full():
		return false
	charge = 0.0
	changed.emit(charge, max_charge)
	return true


## Fixe la valeur (reprise d'une partie suspendue), bornée à [0 ; plafond].
func set_charge(value: float) -> void:
	charge = clampf(value, 0.0, max_charge)
	changed.emit(charge, max_charge)


## Fin de partie : jauge à 0 et reliquat de dégâts oublié.
func reset() -> void:
	_damage_acc = 0.0
	set_charge(0.0)
