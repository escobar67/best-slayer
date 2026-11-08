extends RefCounted
## Code de seed partageable (GDD Hasard à graine, F2) : BS-XXXXX-XXXXX-XXXC.
## 13 caractères Crockford (65 bits, bit haut à 0) + 1 caractère de contrôle.

const ALPHABET := "0123456789ABCDEFGHJKMNPQRSTVWXYZ"
const ERROR_MESSAGE := "Code de seed invalide"


static func encode(master: int) -> String:
	var chars := ""
	for i in 13:
		var shift := 5 * (12 - i)
		var value := (master >> shift) & 31
		if i == 0:
			value &= 15  # le 65e bit vaut toujours 0
		chars += ALPHABET[value]
	chars += ALPHABET[_control(master)]
	return "BS-%s-%s-%s" % [chars.substr(0, 5), chars.substr(5, 5), chars.substr(10, 4)]


## Renvoie {"ok": bool, "master": int, "error": String}.
static func parse(text: String) -> Dictionary:
	var clean := text.to_upper().replace("-", "").replace(" ", "")
	if not clean.begins_with("BS"):
		return _bad()
	clean = clean.substr(2)
	if clean.length() != 14:
		return _bad()
	var values: Array[int] = []
	for ch in clean:
		var c: String = ch
		if c == "O":
			c = "0"
		elif c == "I" or c == "L":
			c = "1"
		var v := ALPHABET.find(c)
		if v < 0:
			return _bad()
		values.append(v)
	if values[0] > 15:
		return _bad()
	var master := 0
	for i in 13:
		master = (master << 5) | values[i]
	if values[13] != _control(master):
		return _bad()
	return {"ok": true, "master": master, "error": ""}


static func _control(master: int) -> int:
	var bytes := PackedByteArray()
	bytes.resize(8)
	bytes.encode_s64(0, master)
	var ctx := HashingContext.new()
	ctx.start(HashingContext.HASH_SHA256)
	ctx.update(bytes)
	return ctx.finish()[0] >> 3


static func _bad() -> Dictionary:
	return {"ok": false, "master": 0, "error": ERROR_MESSAGE}
