extends RefCounted
## Paquet de dégâts (ADR-0004, GDD Combat & dégâts). Décrit UN coup ; `Combat.apply` le résout.
## `base` est le dégât brut de l'attaque ; `damage_stat` la stat « dégâts » de l'attaquant (multiplicateur) ;
## le critique est tiré par l'appelant (flux `combat`) et `crit_damage` vient de la stat du même nom.

const TYPES: Array[String] = ["physique", "feu", "foudre", "faille"]

var base := 0.0
var type := "physique"
var damage_stat := 1.0
var is_crit := false
var crit_damage := 2.0
## Facteur du héros déjà compris dans `base` (dégâts de compétence) : compté dans la chaîne de dégâts (F1 bis),
## jamais remultiplié. 1 = aucun.
var chain_extra := 1.0
var knockback := 0.0
var origin := Vector3.ZERO
## Nœud source (peut être invalide si l'attaquant est mort entre-temps)
var source: Node = null
## Équipe de l'attaquant : "hero", "enemy" ou "" (neutre : touche tout le monde)
var team := ""
## Touche aussi les alliés (explosion du Pétard)
var friendly_fire := false
## Dégâts de zone (ignorés par le bouclier du Tank)
var area := false
## « Doux » : ni recul, ni invulnérabilité après coup (brûlures, zones persistantes)
var soft := false
## Coup renforcé par une esquive lue (`hero_controller.json > read_dodge`) : rendu comme un coup lourd (Feedback)
var empowered := false
## Coup du combo de base, dont le rythme suit la vitesse d'attaque : en PvP, cette cadence entre dans la Puissance
## (`PvpCombatRules.power_factor`). Faux pour les compétences, ultimes et effets.
var cadenced := false
## Étiquette libre pour les réactions (« finisher », « reflect », « blade », « chain »…)
var tag := ""
## Provenance du coup, utilisée par les exercices du hub.
var combo_link := ""
var recall_charged := false
## Rempli par Combat.apply : dégâts réellement infligés
var final_damage := 0
## Emplacement du héros qui frappe quand `source` n'est pas disponible (coup reçu du réseau chez l'invité) ; 0 = inconnu.
## Sert seulement à l'affichage : chaque joueur ne voit que ses propres chiffres de dégâts (Feedback).
var attacker_slot := 0


static func make(base_damage: float, from: Vector3, kb := 0.0) -> RefCounted:
	var p: RefCounted = (load("res://src/gameplay/combat/damage_packet.gd") as GDScript).new()
	p.base = base_damage
	p.origin = from
	p.knockback = kb
	return p
