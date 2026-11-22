extends RefCounted
## État des marques de Rouille qu'UN Fantassin a posées sur UN ennemi (passif « Rouille mordante », GDD Héros &
## compétences CA-03, CA-04, CA-12 ; plan multijoueur E07). Logique pure, sans affichage : deux Fantassins sur le même
## ennemi ont chacun le leur, et chacun n'arrache que ses propres marques. Le `Label3D` (`rust_marks.gd`) ne fait
## qu'afficher l'état du héros local. Copiable (`to_dict`) pour l'instantané réseau (J1).
## Exemple : `st.add_mark(3, 3); st.tick(1.0 / 60.0); st.take_all()` → 1.

## Marques posées (0 à `max_marks`).
var count := 0
## Plafond actuel (3 de base, plus les augments).
var max_marks := 3
## Nombre de marques à partir duquel la lame déclenche l'éclat de ferraille.
var burst_at := 3
## Durée de vie des marques sans nouveau coup, en secondes (`passive.mark_duration`).
var duration := 4.0
## Temps restant avant que les marques tombent, en secondes.
var left := 0.0


## Pose une marque (plafond `limit`, seuil d'éclat `burst_threshold`, −1 = le plafond) et rafraîchit la durée.
func add_mark(limit: int, burst_threshold: int = -1) -> void:
	max_marks = maxi(limit, 1)
	burst_at = burst_threshold if burst_threshold > 0 else max_marks
	count = mini(count + 1, max_marks)
	left = duration


## Arrache toutes les marques ; renvoie leur nombre.
func take_all() -> int:
	var n := count
	count = 0
	return n


## Avance d'un pas de simulation (`delta` secondes) ; renvoie vrai si les marques viennent de tomber.
func tick(delta: float) -> bool:
	if count <= 0:
		return false
	left -= delta
	if left <= 0.0:
		count = 0
		return true
	return false


func to_dict() -> Dictionary:
	return {"count": count, "max": max_marks, "burst": burst_at, "left": left}
