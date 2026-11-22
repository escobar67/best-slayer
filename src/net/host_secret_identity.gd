extends RefCounted
## Identité d'un joueur en ENet (ADR-0016 point 4, `PlayerIdentity` ; plan multijoueur E11b) : à l'acceptation, l'hôte
## tire pour l'emplacement un SECRET DE 128 BITS avec le générateur cryptographique de Godot
## (`Crypto.generate_random_bytes(16)`), JAMAIS avec `Rng` (flux déterministes réservés au gameplay, ADR-0007), et
## l'envoie au seul invité concerné dans la réponse d'authentification. Se reconnecter = présenter (emplacement,
## secret). Le secret vaut pour la partie en cours seulement et n'est jamais diffusé aux autres joueurs.
## Ni l'identifiant de pair de Godot (il change à chaque connexion) ni une valeur choisie par le client ne servent
## d'identité. Sous Steam, une autre implémentation (`SteamIdentity`) prendra le SteamID de la connexion.
##
## Exemple :
##   var identity := HostSecretIdentity.new()
##   var secret := identity.issue(2)          # 16 octets, à envoyer au seul invité de l'emplacement 2
##   identity.verify(2, secret)               # vrai ; un autre secret, ou un autre emplacement : faux

## Taille du secret en octets (128 bits).
const SECRET_BYTES := 16

var _crypto := Crypto.new()
## Emplacement → secret (PackedByteArray de SECRET_BYTES octets).
var _secrets := {}


## Tire un nouveau secret pour `slot` (remplace l'ancien) et le renvoie.
func issue(slot: int) -> PackedByteArray:
	var secret := _crypto.generate_random_bytes(SECRET_BYTES)
	_secrets[slot] = secret
	return secret


## Secret actuel de `slot` (vide s'il n'y en a pas). À n'envoyer qu'au joueur de cet emplacement.
func credentials(slot: int) -> PackedByteArray:
	return _secrets.get(slot, PackedByteArray())


## Vrai si `secret` est exactement celui de `slot`. Comparaison en temps constant (pas d'arrêt au premier octet faux).
func verify(slot: int, secret: PackedByteArray) -> bool:
	if not _secrets.has(slot):
		return false
	return same_bytes(_secrets[slot], secret)


## Oublie le secret de `slot` (joueur parti pour de bon).
func forget(slot: int) -> void:
	_secrets.erase(slot)


## Oublie tous les secrets (fin de partie : ils ne valent que pour elle).
func clear() -> void:
	_secrets.clear()


## Égalité de deux suites d'octets en temps constant pour une longueur donnée. Fonction pure.
static func same_bytes(a: PackedByteArray, b: PackedByteArray) -> bool:
	if a.size() != b.size() or a.is_empty():
		return false
	var diff := 0
	for i in a.size():
		diff |= a[i] ^ b[i]
	return diff == 0
