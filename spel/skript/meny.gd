class_name Meny
extends RefCounted
## Menyn: skyltar på ängen. Man väljer genom att skjuta på dem.

signal valde(vad: String, varde)

const Z := -5.7
const OMLADDNING := ["Vicka upp vapnet", "För hand", "Automatisk"]
const SVARIGHET := ["Lätt", "Normal", "Svår"]
const LAGEN := [["klassiskt", "Klassiskt", "tio änder, tre skott per släpp"], ["duvor", "Lerduvor", "två åt gången, bort från dig"], ["fri", "Fri jakt", "ingen klocka, Skvätt hämtar"], ["traning", "Träning", "sikte och framförhållning"]]
const VAPEN := [["Pistol", "tre pipor, träffar precis där du siktar"], ["Drilling", "tre hagelpipor, två under och en över"],
	["Bockbössa", "två pipor över varandra, en patron i fickan"], ["Sida vid sida", "två pipor i bredd, slår hårdast"], ["Halvautomat", "tre snabba skott med mjuk rekyl"]]
const BOKSTAVER := "ABCDEFGHIJKLMNOPQRSTUVWXYZÅÄÖ"

var sk: Skyltar
var spar: Spara
var vapen: VapenVy
var sida := ""
var _in := ""
var _topp := "klassiskt"
var _s := {}


func _init(s: Skyltar, sp: Spara) -> void:
	sk = s
	spar = sp
	sk.traffad.connect(_traff)


func oppen() -> bool:
	return sida != ""


func stang() -> void:
	sida = ""
	sk.tom()
	_s = {}


func visa(n: String, extra := {}) -> void:
	sk.tom()
	_s = {}
	sida = n
	match n:
		"huvud": _huvud()
		"inst": _inst()
		"topp": _topplista()
		"traning": _traning()
		"vapen": _vapen()
		"paus": _paus()
		"mellan": _mellan(extra)
		"slut": _slut(extra)
		"namn": _namn(extra)
		"sikta": _kalibrera()


func _knapp(namn: String, t: String, x: float, y: float, b: float, h: float, o := {}) -> Dictionary:
	o.mal = o.get("mal", true)
	o.vanta = o.get("vanta", .02 + .035 * _s.size())
	var s := sk.ny(namn, Vector3(x, y, o.get("z", Z) + absf(x) * .10), b, h, o)
	_s[namn] = s
	var liten: String = o.get("liten", "")
	var x0 := -b * .5 + (h * 1.02 if o.mal else .07)
	sk.text(s, "t", t, Vector2(x0, h * (.13 if liten != "" else 0.0)), h * (.30 if liten != "" else .34), o.get("textfarg", Skyltar.KRAM), HORIZONTAL_ALIGNMENT_LEFT)
	var plats: float = o.get("plats", b * .5 - .06 - x0)
	Skyltar.rym(s.texter.t, plats, h * (.30 if liten != "" else .34))
	if liten != "":
		Skyltar.rym(sk.text(s, "l", liten, Vector2(x0, -h * .24), h * .165, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal), plats - .01, h * .165)
	return s


func _titel(t: String, y: float, h := .30, b := 2.4) -> void:
	var s := sk.ny("titel", Vector3(0, y, Z - .1), b, h * 1.7, {klickbar = false, farg = Skyltar.BRUN, vanta = .01})
	sk.text(s, "t", t, Vector2.ZERO, h, Skyltar.KRAM)
	_s.titel = s


func _huvud() -> void:
	var s := sk.ny("titel", Vector3(0, 2.52, Z - .12), 3.5, .66, {klickbar = false, farg = Skyltar.BRUN, tackning = .8, vanta = .01})
	sk.stolpar(s, 1.86, .10)
	sk.text(s, "t", "VINGSLAG", Vector2(0, .085), .285, Skyltar.KRAM)
	sk.text(s, "u", "andjakt i vassen", Vector2(0, -.205), .085, Skyltar.GULD, HORIZONTAL_ALIGNMENT_CENTER, Skyltar.normal)
	_s.titel = s
	for i in LAGEN.size():
		_knapp("lage_" + LAGEN[i][0], LAGEN[i][1], -.93, 1.87 - i * .49, 1.76, .43, {liten = LAGEN[i][2]})
	for i in 5:
		_knapp(["vapen", "tva", "miljo", "rum", "inst"][i], "", .95, 1.905 - i * .392, 1.70, .335, {farg = Skyltar.NATT})
	_knapp("topp", "Topplista", -.93, 1.87 - 4 * .49 + .045, 1.30, .335, {farg = Skyltar.NATT})
	_uppdatera()


func _uppdatera() -> void:
	var v := spar.v
	var satt := func(n: String, t: String, l: String) -> void:
		if _s.has(n):
			var s: Dictionary = _s[n]
			var x0: float = -s.b * .5 + s.h * 1.02
			var a := sk.text(s, "t", t, Vector2(x0, s.h * .02), s.h * .30, Skyltar.KRAM, HORIZONTAL_ALIGNMENT_LEFT)
			var c := sk.text(s, "v", l, Vector2(s.b * .5 - .07, s.h * .02), s.h * .30, Skyltar.GULD, HORIZONTAL_ALIGNMENT_RIGHT, Skyltar.normal)
			Skyltar.rym(a, s.b * .5 - .07 - x0, s.h * .30)
			Skyltar.rym(c, s.b * .5 - .07 - x0 - Skyltar.bredd(a) - .07, s.h * .30)
	satt.call("vapen", "Vapen", VAPEN[v.vapen][0])
	for i in VAPEN.size(): # det valda vapnets namn är guldfärgat
		if _s.has("vapen_%d" % i):
			_s["vapen_%d" % i].texter.t.modulate = Skyltar.GULD if v.vapen == i else Skyltar.KRAM
	satt.call("tva", "Änder", "Två i taget" if v.tva else "En i taget")
	satt.call("miljo", "Ljus", Miljo.NAMN[v.miljo])
	satt.call("rum", "Plats", "Ditt rum" if v.rum else "Våtmarken")
	satt.call("inst", "Inställningar", "")
	satt.call("svarighet", "Svårighet", SVARIGHET[v.svarighet])
	satt.call("vanster", "Skjuthand", "Vänster" if v.vanster else "Höger")
	satt.call("sittande", "Du", "Sitter" if v.sittande else "Står")
	satt.call("omladdning", "Ladda om", OMLADDNING[v.omladdning])
	satt.call("laser", "Lasersikte", "På" if v.laser else "Av")
	satt.call("kalibrera", "Greppvinkel", "%+.0f°" % rad_to_deg(v.vinkel))
	satt.call("vibration", "Vibration", "%d %%" % roundi(v.vibration * 100))
	satt.call("ljud_vapen", "Skott", "%d %%" % roundi(v.ljud_vapen * 100))
	satt.call("ljud_natur", "Natur", "%d %%" % roundi(v.ljud_natur * 100))
	satt.call("ljud_musik", "Musik", "%d %%" % roundi(v.ljud_musik * 100))


func _inst() -> void:
	_titel("Inställningar", 2.62, .20, 2.2)
	var l := ["svarighet", "vanster", "sittande", "omladdning", "laser", "kalibrera"]
	var r := ["vibration", "ljud_vapen", "ljud_natur", "ljud_musik"]
	for i in l.size():
		_knapp(l[i], "", -.98, 2.20 - i * .385, 1.86, .33, {farg = Skyltar.NATT})
	for i in r.size():
		_knapp(r[i], "", .98, 2.20 - i * .385, 1.86, .33, {farg = Skyltar.NATT})
	_knapp("matt", "Mätvärden", .98, 2.20 - 4 * .385, 1.86, .33, {farg = Skyltar.NATT})
	_knapp("huvud", "Tillbaka", .98, 2.20 - 5 * .385, 1.86, .33)
	_uppdatera()


func matvarden(rader: Array) -> void:
	sk.tom()
	_s = {}
	sida = "matt"
	var s := sk.ny("tavla", Vector3(0, 1.45, Z), 3.7, 2.05, {klickbar = false, farg = Skyltar.NATT, tackning = .97, vanta = .01})
	_s.tavla = s
	for i in rader.size():
		var y := .90 - i * .155
		sk.text(s, "a%d" % i, rader[i][0], Vector2(-1.75, y), .070, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal)
		sk.text(s, "b%d" % i, rader[i][1], Vector2(1.75, y), .070, Skyltar.KRAM, HORIZONTAL_ALIGNMENT_RIGHT, Skyltar.normal)
	_knapp("inst", "Tillbaka", 0, .18, 1.5, .33)


func uppdatera_matvarden(rader: Array) -> void:
	if sida == "matt" and _s.has("tavla"):
		for i in rader.size():
			sk.text(_s.tavla, "b%d" % i, rader[i][1], Vector2(1.75, .90 - i * .155), .070, Skyltar.KRAM, HORIZONTAL_ALIGNMENT_RIGHT, Skyltar.normal)


func _topplista() -> void:
	var namn := {klassiskt = "Klassiskt", klassiskt2 = "Klassiskt, två åt gången", duvor = "Lerduvor"}
	var s := sk.ny("tavla", Vector3(0, 1.55, Z), 3.3, 1.95, {klickbar = false, farg = Skyltar.BRUN, tackning = .95, vanta = .01})
	sk.stolpar(s, 1.4, .1)
	_s.tavla = s
	sk.text(s, "t", namn[_topp], Vector2(0, .80), .135, Skyltar.GULD)
	var l := spar.lista(_topp)
	for i in Spara.PLATSER:
		var y := .54 - i * .20
		var f := Skyltar.GULD if i == 0 else Skyltar.KRAM
		sk.text(s, "n%d" % i, "%d" % (i + 1), Vector2(-1.45, y), .105, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal)
		if i < l.size():
			sk.text(s, "a%d" % i, str(l[i].n), Vector2(-1.15, y), .120, f, HORIZONTAL_ALIGNMENT_LEFT)
			sk.text(s, "p%d" % i, str(int(l[i].p)), Vector2(.42, y), .120, f, HORIZONTAL_ALIGNMENT_RIGHT)
			sk.text(s, "r%d" % i, "runda %d   %d %%" % [int(l[i].r), int(l[i].t)], Vector2(1.45, y), .075, Skyltar.DOV, HORIZONTAL_ALIGNMENT_RIGHT, Skyltar.normal)
		else:
			sk.text(s, "a%d" % i, "·  ·  ·", Vector2(-1.15, y), .105, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal)
	_knapp("topp_byt", "Nästa lista", -.86, .30, 1.60, .35, {farg = Skyltar.NATT})
	_knapp("huvud", "Tillbaka", .86, .30, 1.60, .35)


func _traning() -> void:
	_titel("Träning", 2.50, .20, 1.8)
	_knapp("ova_sikta", "Sikta", 0, 1.98, 2.5, .46, {liten = "tavlor på 5, 15 och 30 meter"})
	_knapp("ova_folj", "Följ", 0, 1.45, 2.5, .46, {liten = "en tavla som rör sig"})
	_knapp("ova_fram", "Framförhållning", 0, .92, 2.5, .46, {liten = "se var skottet gick mot anden"})
	_knapp("huvud", "Tillbaka", 0, .43, 1.6, .35, {farg = Skyltar.NATT})


func _vapen() -> void: # vapnen hänger på varsin skylt, och det man skjuter på hamnar i handen
	_titel("Välj vapen", 2.66, .20, 2.2)
	for i in VAPEN.size():
		var s := _knapp("vapen_%d" % i, VAPEN[i][0], 0, 2.24 - i * .41, 3.40, .37, {liten = VAPEN[i][1], farg = Skyltar.NATT, plats = 1.50})
		vapen.pa_skylt(i, s.nod, 1.03)
	_knapp("huvud", "Tillbaka", 0, .17, 1.5, .33)
	_uppdatera()


func _paus() -> void:
	_titel("Paus", 2.35, .22, 1.7)
	_knapp("fortsatt", "Fortsätt", 0, 1.82, 2.2, .46)
	_knapp("om", "Börja om", 0, 1.28, 2.2, .46, {farg = Skyltar.NATT})
	_knapp("huvud", "Till menyn", 0, .74, 2.2, .46, {farg = Skyltar.NATT})


func _mellan(e: Dictionary) -> void:
	var s := sk.ny("tavla", Vector3(0, 1.62, Z), 3.1, 1.18, {klickbar = false, farg = Skyltar.BRUN, tackning = .95, vanta = .01})
	sk.stolpar(s, 1.3, .1)
	_s.tavla = s
	sk.text(s, "t", e.rubrik, Vector2(0, .38), .165, Skyltar.GULD)
	for i in e.rader.size():
		var y: float = .10 - i * .165
		sk.text(s, "a%d" % i, e.rader[i][0], Vector2(-1.35, y), .092, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal)
		sk.text(s, "b%d" % i, e.rader[i][1], Vector2(1.35, y), .092, Skyltar.KRAM, HORIZONTAL_ALIGNMENT_RIGHT)
	_knapp("nasta", e.knapp, 0, .72, 2.4, .46, {liten = e.liten})


func rakna(t: String) -> void: # sekunderna till nästa runda
	if sida == "mellan" and _s.has("nasta") and _s.nasta.texter.l.text != t:
		_s.nasta.texter.l.text = t


func _slut(e: Dictionary) -> void:
	var s := sk.ny("tavla", Vector3(0, 1.70, Z), 3.1, 1.36, {klickbar = false, farg = Skyltar.BRUN, tackning = .95, vanta = .01})
	sk.stolpar(s, 1.3, .1)
	_s.tavla = s
	sk.text(s, "t", e.rubrik, Vector2(0, .46), .165, Skyltar.GULD if e.get("bra", false) else Skyltar.KRAM)
	for i in e.rader.size():
		var y: float = .17 - i * .165
		sk.text(s, "a%d" % i, e.rader[i][0], Vector2(-1.35, y), .092, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal)
		sk.text(s, "b%d" % i, e.rader[i][1], Vector2(1.35, y), .092, Skyltar.KRAM, HORIZONTAL_ALIGNMENT_RIGHT)
	_knapp("om", "En gång till", -.80, .70, 1.52, .42)
	_knapp("huvud", "Till menyn", .80, .70, 1.52, .42, {farg = Skyltar.NATT})


func _namn(e: Dictionary) -> void:
	_in = ""
	var s := sk.ny("tavla", Vector3(0, 2.28, Z), 2.9, .72, {klickbar = false, farg = Skyltar.BRUN, tackning = .95, vanta = .01})
	_s.tavla = s
	sk.text(s, "t", "Plats %d på topplistan: %d poäng" % [e.plats + 1, e.poang], Vector2(0, .22), .092, Skyltar.GULD)
	sk.text(s, "n", "_ _ _", Vector2(0, -.11), .22, Skyltar.KRAM)
	for i in 30:
		var x := (i % 10 - 4.5) * .335
		var y := 1.60 - floorf(i / 10.0) * .335
		var b := "‹" if i == 29 else BOKSTAVER[i]
		var q := sk.ny("bokstav_" + b, Vector3(x, y, Z + .15 + absf(x) * .10), .295, .295, {farg = Skyltar.NATT if i < 29 else Skyltar.BRUN, vanta = .1 + .012 * i})
		sk.text(q, "t", b, Vector2(0, 0), .125, Skyltar.KRAM)
		_s["b%d" % i] = q
	_knapp("namn_forra", "%s igen" % spar.v.initialer, 0, .52, 1.6, .36, {farg = Skyltar.NATT})


func _kalibrera() -> void:
	_titel("Greppvinkel", 2.62, .18, 1.9)
	var s := sk.ny("sikta_har", Vector3(0, 1.42, Z), 1.0, 1.0, {rund = true, klickbar = true, mot = Vector3(0, 1.42, 0)})
	_s.mal = s
	var h := sk.ny("tavla", Vector3(0, 2.12, Z), 3.5, .36, {klickbar = false, farg = Skyltar.NATT, tackning = .97})
	_s.hjalp = h
	hjalp("Håll vapnet som det känns naturligt mot prickens mitt och tryck på A eller X." if spar.v.vapen == 0 else
			"Håll geväret bara i skjuthanden, mot prickens mitt, och tryck på A eller X.")
	_knapp("vinkel_upp", "Pipan upp 1°", -1.42, 1.62, 1.30, .33, {farg = Skyltar.NATT})
	_knapp("vinkel_ner", "Pipan ner 1°", -1.42, 1.22, 1.30, .33, {farg = Skyltar.NATT})
	_knapp("sida_v", "Åt vänster 1°", 1.42, 1.62, 1.30, .33, {farg = Skyltar.NATT})
	_knapp("sida_h", "Åt höger 1°", 1.42, 1.22, 1.30, .33, {farg = Skyltar.NATT})
	_knapp("vinkel_noll", "Återställ", -.72, .52, 1.36, .35, {farg = Skyltar.NATT})
	_knapp("inst", "Klar", .72, .52, 1.36, .35)


func hjalp(t: String, farg := Skyltar.KRAM) -> void: # det som står över pricken
	if _s.has("hjalp"):
		Skyltar.rym(sk.text(_s.hjalp, "t", t, Vector2.ZERO, .070, farg, HORIZONTAL_ALIGNMENT_CENTER, Skyltar.normal), 3.34, .070)


func _traff(namn: String, x: float, y: float, _d: float) -> void:
	if sida == "":
		return
	var v := spar.v
	match namn:
		"huvud", "inst", "topp", "traning":
			sk.ljud.direkt("valj", .7)
			valde.emit("sida", namn)
		"lage_traning":
			sk.ljud.direkt("valj", .7)
			visa("traning")
		"topp_byt":
			var o := ["klassiskt", "klassiskt2", "duvor"]
			_topp = o[(o.find(_topp) + 1) % 3]
			sk.ljud.direkt("valj", .7)
			visa("topp")
		"vapen":
			sk.ljud.direkt("valj", .7)
			visa("vapen")
		"tva", "vanster", "sittande", "laser", "rum": _satt(namn, not v[namn])
		"miljo": _satt("miljo", Miljo.ORDNING[(Miljo.ORDNING.find(v.miljo) + 1) % 4])
		"svarighet", "omladdning": _satt(namn, (v[namn] + 1) % 3)
		"vibration": _satt(namn, wrapf(snappedf(v.vibration + .25, .25), 0.0, 1.51))
		"ljud_vapen", "ljud_natur", "ljud_musik": _satt(namn, 0.0 if v[namn] > .95 else snappedf(v[namn] + .2, .2))
		"kalibrera": visa("sikta")
		"vinkel_upp": _satt("vinkel", v.vinkel + deg_to_rad(1))
		"vinkel_ner": _satt("vinkel", v.vinkel - deg_to_rad(1))
		"sida_v": _satt("sida", v.sida + deg_to_rad(1) * (1 if not v.vanster else -1))
		"sida_h": _satt("sida", v.sida - deg_to_rad(1) * (1 if not v.vanster else -1))
		"vinkel_noll":
			spar.satt("sida", 0.0)
			_satt("vinkel", 0.0)
		"sikta_har", "tavla", "titel": pass
		"namn_forra": _namn_klart(v.initialer)
		_:
			if namn.begins_with("vapen_"):
				_satt("vapen", int(namn.trim_prefix("vapen_")))
			elif namn.begins_with("bokstav_"):
				_bokstav(namn.trim_prefix("bokstav_"))
			else:
				sk.ljud.direkt("valj", .7)
				valde.emit(namn, null)


func _satt(n: String, varde) -> void:
	if spar.v[n] is float:
		varde = clampf(varde, Spara.GRANS[n][0], Spara.GRANS[n][1]) if Spara.GRANS.has(n) else varde
	spar.satt(n, varde)
	sk.ljud.direkt("valj", .6, 1.06)
	_uppdatera()
	valde.emit("installning", n)


func _bokstav(b: String) -> void:
	if b == "‹":
		_in = _in.left(-1) if _in.length() > 0 else ""
		sk.ljud.direkt("backa", .6)
	else:
		_in += b
		sk.ljud.direkt("valj", .6, 1.0 + .08 * _in.length())
	var t := []
	for i in 3:
		t.append(_in[i] if i < _in.length() else "_")
	sk.text(_s.tavla, "n", " ".join(t), Vector2(0, -.11), .22, Skyltar.KRAM)
	if _in.length() >= 3:
		_namn_klart(_in.left(3))


func _namn_klart(n: String) -> void:
	if sida != "namn":
		return
	spar.satt("initialer", n)
	valde.emit("namn", n)
