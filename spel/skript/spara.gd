class_name Spara
extends RefCounted
## Alla inställningar och resultat på ett ställe. Sparas i headsetet så fort något ändrats.

const GRUND := {
	vapen = 0, miljo = "gryning", rum = false, tva = false, svarighet = 1, vanster = false, sittande = false, omladdning = 0, laser = false, tvahand = true,
	vinkel = 0.0, sida = 0.0, vibration = 1.0, ljud_vapen = 1.0, ljud_natur = .8, ljud_musik = .6, hz120 = false, kvalitet = -1,
	topp = {}, initialer = "SKY", starter = 0, basta = {}, klappar = 0, fangst = {},
}
const FIL := "user://vingslag.json"
const GRANS := {vapen = [0, 4], svarighet = [0, 2], omladdning = [0, 2], vinkel = [-.9, .9], sida = [-.4, .4], vibration = [0.0, 1.5],
	ljud_vapen = [0.0, 1.0], ljud_natur = [0.0, 1.0], ljud_musik = [0.0, 1.0], kvalitet = [-1, 4]}
var v := {}
var fil := FIL
var _andrad := 0.0


func ladda() -> void:
	v = GRUND.duplicate(true)
	if FileAccess.file_exists(fil):
		var d = JSON.parse_string(FileAccess.get_file_as_string(fil))
		if d is Dictionary:
			for n in GRUND:
				if d.has(n) and (typeof(d[n]) == typeof(GRUND[n]) or (d[n] is float and GRUND[n] is int)):
					v[n] = int(d[n]) if GRUND[n] is int else d[n]
	for n in GRANS:
		v[n] = clamp(v[n], GRANS[n][0], GRANS[n][1])
	if not Miljo.NAMN.has(v.miljo):
		v.miljo = GRUND.miljo


func satt(namn: String, varde) -> void:
	v[namn] = varde
	_andrad = .8


func rita(dt: float) -> void: # skriver när det varit lugnt en liten stund
	if _andrad > 0.0:
		_andrad -= dt
		if _andrad <= 0.0:
			skriv()


func skriv() -> void:
	_andrad = 0.0
	var f := FileAccess.open(fil + ".ny", FileAccess.WRITE)
	if f == null:
		return
	f.store_string(JSON.stringify(v, "\t"))
	f.close()
	DirAccess.rename_absolute(fil + ".ny", fil) # byts i ett svep, så att ett avbrott aldrig ger en halv fil


# --- topplistan -------------------------------------------------------------------------------------------------------

const PLATSER := 7


func lista(lage: String) -> Array:
	var l = v.topp.get(lage, [])
	return l if l is Array else []


func platsar(lage: String, poang: int) -> bool:
	var l := lista(lage)
	return poang > 0 and (l.size() < PLATSER or poang > int(l[-1].p))


## Lägger in ett resultat och ger platsen, 0 = överst. -1 om det inte räckte.
func lagg_in(lage: String, namn: String, poang: int, procent: int, runda: int) -> int:
	if not platsar(lage, poang):
		return -1
	var l := lista(lage).duplicate()
	var i := 0
	while i < l.size() and int(l[i].p) >= poang:
		i += 1
	l.insert(i, {n = namn, p = poang, t = procent, r = runda})
	v.topp[lage] = l.slice(0, PLATSER)
	_andrad = .1
	return i
