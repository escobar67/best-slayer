extends RefCounted
## Chargement de ressources en arrière-plan (`ResourceLoader.load_threaded_*`) : permis ou non sur ce poste.
##
## Sans écran (`--headless` : harnais réseau, tests, serveur dédié), Godot prend le rendu factice. Ses tables de
## maillages et de matières ne sont PAS protégées entre fils (`RendererDummy`, `RID_Owner` non sûr). Un maillage créé
## dans un fil de chargement pendant que le fil principal construit le décor corrompt la table. On l'a vu :
## « Initializing already initialized RID » dans `arena_mesh.gd:26` et `arena_cour.gd`, puis un plantage (signal 11)
## chez l'invité au chargement (harnais, 2026-11-22). Le rendu réel (Forward+, Mobile, Compatibilité) protège ses
## tables : l'arrière-plan y reste permis.
##
## Exemple : if LoadPolicy.threaded_allowed(): ResourceLoader.load_threaded_request(path)


## Vrai si ce poste peut charger en arrière-plan sans risque.
static func threaded_allowed() -> bool:
	return DisplayServer.get_name() != "headless"
