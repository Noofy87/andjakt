class_name Spelet
extends Node3D
## Spelreglerna: rundor, släpp, poäng och combo i alla lägen. Änder, skott och träffar räknas i kärnan.

signal sida(vad: String, extra: Dictionary) # be menyn visa något

const KRAV := [5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10]
const POANG := [100, 100, 250, 200, 1000]
const VILA := 12.0 # sekunder mellan rundorna, sedan börjar nästa av sig själv
const LATEN := [["kvack"], ["kvack"], ["kricka"], ["knipa"], ["kvack", "kricka"]]
const TON := [1.0, 1.06, 1.0, 1.0, 1.22]
const TRAFFYTA := [1.9, 1.35, 1.0]
const FART := [.86, 1.0, 1.14]
const OVNING_Z := [5.0, 15.0, 30.0]

var karna: Jaktkarna
var ljud: Ljuden
var sk: Skyltar
var hund: HundVy
var miljo: Miljo
var spar: Spara
var vapen: VapenVy
var faglar: FaglarVy

var lage := ""
var fas := ""
var t := 0.0
var runda := 1
var poang := 0
var combo := 0
var langsta := 0
var skott_tot := 0
var traff_skott := 0
var tagna := 0
var tagna_tot := 0
var ute_tot := 0
var bommar_i_rad := 0
var resultat: Array[int] = [] # 0 väntar, 1 i luften, 2 träffad, 3 kom undan
var uppe := {} # id -> {nr, art, klar, last, lat}
var fangst := {} # det man tagit i fri jakt, per art
var pausad := false
var nasta_om := -1.0 # sekunder tills nästa runda, -1 = räknar inte
var last := false: # under ett släpp finns tre skott: det som inte ryms i vapnet ligger i fickan
	set(n):
		last = n
		karna.vapen_forrad(maxi(0, 3 - vapen.kvar) if n else -1)
var _fangat: Array = [] # arterna i det här släppet
var _skott := 0
var _skotttid := 0.0
var _x := 0.0
var _traffade := {} # skottnummer -> antal fåglar
var _nyss := 0.0 # nästa and i fri jakt
var _hamtas := []
var _guld := false
var _tips := 0.0
var _slump := RandomNumberGenerator.new()
var _tavla := {}
var _pop: Array[Label3D] = []
var _popt := PackedFloat32Array()
var _popv := []
var _rubrik: Label3D
var _under: Label3D
var _rubriktid := 0.0
var _ringar := []
var _mal := {} # övningarnas tavlor: namn -> skylt
var _facit := {} # skylten som visar var de senaste skotten hamnade
var _malsum := 0.0
var _maln := 0
var _efter := [] # [tid, vad som ska hända]


func bygg() -> void:
	for i in 8:
		var l := Skyltar.kant(Skyltar.etikett(.1))
		l.billboard = BaseMaterial3D.BILLBOARD_ENABLED
		l.visible = false
		l.render_priority = 9
		l.outline_render_priority = 8
		add_child(l)
		_pop.append(l)
		_popt.append(0.0)
		_popv.append(Vector3.ZERO)
	_rubrik = Skyltar.kant(Skyltar.etikett(.42), 18)
	_under = Skyltar.kant(Skyltar.etikett(.15, Skyltar.KRAM, Skyltar.normal), 14)
	for l in [_rubrik, _under]:
		l.render_priority = 9
		l.outline_render_priority = 8
		l.visible = false
		add_child(l)
	for i in 6:
		var n := MeshInstance3D.new()
		n.mesh = QuadMesh.new()
		n.material_override = Nat.material("prick", {ihalig = 1.0, farg = Vector4(1, .45, .12, 1)}, 11)
		n.visible = false
		add_child(n)
		_ringar.append([n, 0.0])
	hund.skramt.connect(_skramt)
	hund.klar.connect(_hund_klar)
	hund.lamnade.connect(_lamnade)
	sk.traffad.connect(_tavla_traffad)


func igang() -> bool:
	return lage != ""


# --- början och slut --------------------------------------------------------------------------------------------------

func starta(l: String) -> void:
	_rensa()
	lage = l
	runda = 1
	poang = 0
	combo = 0
	langsta = 0
	skott_tot = 0
	traff_skott = 0
	tagna_tot = 0
	ute_tot = 0
	fangst = {}
	_guld = false
	ljud.musik("fri" if l == "fri" else "")
	match l:
		"klassiskt", "duvor": _runda()
		"fri": _fri()
		"ova_sikta", "ova_folj", "ova_fram": _ovning()


func _rensa() -> void:
	karna.rensa(false)
	uppe.clear()
	_fangat.clear()
	_traffade.clear()
	_hamtas.clear()
	_efter.clear()
	_mal.clear()
	_facit = {}
	_tavla = {}
	_skott = 0
	pausad = false
	last = false
	nasta_om = -1.0
	fas = ""
	_rubriktid = 0
	for r in _ringar:
		r[1] = 0.0


func avbryt() -> void:
	_rensa()
	_ensam()
	lage = ""
	sk.tom()


func _sen(tid: float, vad: Callable) -> void:
	_efter.append([tid, vad])


func paus() -> void: # spelet stannar, änderna i luften räknas inte om inget skott hunnit gå
	pausad = true
	last = false
	var tillbaka := _skott == 0
	for id in uppe:
		var u: Dictionary = uppe[id]
		if u.nr >= 0 and not u.klar and not u.traffad:
			resultat[u.nr] = 0 if tillbaka else 3
	karna.rensa(false)
	uppe.clear()
	_efter.clear()
	_rubriktid = 0
	_tavla = {}
	hund.gom()
	sida.emit("paus", {})


func fortsatt() -> void:
	pausad = false
	sk.tom()
	match lage:
		"klassiskt", "duvor":
			_resultattavla()
			fas = "laddar"
			t = 0
			if resultat.count(0) == 0:
				_runda_klar()
		"fri":
			_fri()
		_:
			_ovning()


# --- rundor -----------------------------------------------------------------------------------------------------------

func krav() -> int:
	return KRAV[mini(runda - 1, KRAV.size() - 1)]


func _svarighet() -> float:
	return FART[spar.v.svarighet] * minf(1.75, 1.0 + .06 * (runda - 1))


func nasta() -> void:
	if fas != "mellan": # två skott på samma skylt ger bara en ny runda
		return
	nasta_om = -1.0
	runda += 1
	sk.tom()
	_runda()


func _runda() -> void:
	resultat.clear()
	for i in 10:
		resultat.append(0)
	tagna = 0
	_guld = false
	karna.vapen_fyll(3)
	_resultattavla()
	fas = "start"
	t = 0
	last = false
	ljud.jingel("rundstart", .8)
	rubrik("Runda %d" % runda, "Träffa minst %d av 10" % krav(), 2.6)
	if lage == "klassiskt":
		_x = _slump.randf_range(-1.6, 1.6)
		hund.intro(_x)
	else:
		hund.vid_menyn()
		_sen(2.4, func(): _duvor())


func _skramt() -> void:
	if lage == "klassiskt" and not pausad and fas in ["start", "letar"]:
		_slapp()


func _valj_art() -> int:
	var r := _slump.randf()
	if not _guld and r < .018 + .004 * runda:
		_guld = true
		return 4
	r = _slump.randf()
	var kn := minf(.16 + .02 * runda, .30)
	var kr := minf(.10 + .035 * runda, .34)
	return 2 if r < kr else (3 if r < kr + kn else (1 if r < kr + kn + .24 else 0))


func _slapp() -> void:
	fas = "flyger"
	t = 0
	last = true
	_skott = 0
	_fangat.clear()
	var antal := mini(2 if spar.v.tva else 1, resultat.count(0))
	var s := 1.0 if _slump.randf() < .5 else -1.0
	var tid := maxf(4.2, 7.8 - .30 * (runda - 1)) + (1.6 if antal > 1 else 0.0)
	for i in antal:
		var nr := resultat.find(0)
		var art := _valj_art()
		var x := s * _slump.randf_range(.6, 3.0 if miljo.i_rum else 6.5)
		s = -s
		var p := Vector3(x, Miljo.VATTEN_Y + .05, _slump.randf_range(-16.5, -11.0))
		_and(art, p, .22 + .42 * i, tid + .42 * i, _svarighet(), nr)


func _and(art: int, p: Vector3, vantar: float, tid: float, svar: float, nr: int) -> int:
	var id := karna.and_ny(art, p, vantar, tid, svar)
	if id < 0:
		return -1
	uppe[id] = {nr = nr, art = art, klar = false, traffad = false, lat = vantar + _slump.randf_range(.5, .9), last = true}
	if nr >= 0:
		resultat[nr] = 1
	ute_tot += 1
	ljud.fran("vass", p + Vector3(0, .5, 0), .9, 2.5) # man hör var, innan man ser
	_sen(vantar, func():
		ljud.fran("lyft", p + Vector3(0, .8, 0), 1.0, 3.0, TON[art])
		karna.plask(p, .5))
	return id


func _slappet_slut() -> void:
	last = false
	fas = "visar"
	t = 0
	for id in uppe:
		karna.and_hamta(id)
	uppe.clear()
	if _fangat.is_empty():
		bommar_i_rad += 1
		hund.tomhant(_x)
	else:
		bommar_i_rad = 0
		hund.visa_fangst(_fangat.duplicate(), _x)


func _hund_klar(s: String) -> void:
	if pausad or not igang():
		return
	if s in ["fangst", "tomhant"] and fas == "visar":
		_vidare()
	elif s == "hamtar" and lage == "fri":
		if _hamtas.is_empty():
			hund.hos_dig()
	elif s == "hurra" and fas == "mellan":
		hund.hos_dig()


func _vidare() -> void:
	if resultat.count(0) > 0:
		fas = "laddar"
		t = 0
		_tips = 0
	else:
		_runda_klar()


func _runda_klar() -> void:
	last = false
	t = 0
	var k := krav()
	if tagna >= k:
		fas = "mellan"
		var perfekt := tagna == 10
		var bonus := 1000 if perfekt else 0
		poang += bonus
		if perfekt:
			rubrik("Perfekt!", "alla tio: 1000 poäng extra", 2.6, Skyltar.GULD)
			ljud.jingel("perfekt", .9)
		else:
			rubrik("Runda klar!", "%d av 10" % tagna, 2.2, Skyltar.GULD)
			ljud.jingel("klar", .8)
		if perfekt or tagna >= 8:
			hund.hurra()
		else:
			hund.hos_dig()
		_sen(2.7, func():
			nasta_om = VILA
			sida.emit("mellan", {rubrik = "Runda %d klar" % runda, rader = [["Träffar", "%d av 10" % tagna], ["Träffprocent", "%d %%" % procent()], ["Poäng", str(poang)]],
				knapp = "Runda %d" % (runda + 1), liten = vantetext()}))
	else:
		fas = "slut"
		rubrik("Det räckte inte", "%d av 10, kravet var %d" % [tagna, k], 2.8)
		ljud.jingel("forlust", .8)
		if lage == "klassiskt":
			hund.tomhant(_x)
		_sen(3.2, func(): _slut())


func vantetext() -> String:
	return "krav: %d av 10  ·  börjar om %d s" % [KRAV[mini(runda, KRAV.size() - 1)], ceili(maxf(0.0, nasta_om))]


func topplage() -> String:
	return "klassiskt2" if lage == "klassiskt" and spar.v.tva else lage


func _slut() -> void:
	fas = "slut"
	hund.hos_dig()
	if spar.platsar(topplage(), poang):
		var plats := 0
		for r in spar.lista(topplage()):
			if int(r.p) >= poang:
				plats += 1
		sida.emit("namn", {plats = plats, poang = poang})
	else:
		visa_slut(false)


func namnat(n: String) -> void:
	spar.lagg_in(topplage(), n, poang, procent(), runda)
	ljud.jingel("klar", .7)
	visa_slut(true)


func visa_slut(bra: bool) -> void:
	sida.emit("slut", {rubrik = "På topplistan!" if bra else "Slut för idag", bra = bra, rader = [["Poäng", str(poang)], ["Runda", str(runda)],
		["Träffprocent", "%d %%" % procent()], ["Längsta svit", str(langsta)]]})


func procent() -> int:
	return roundi(100.0 * traff_skott / maxi(1, skott_tot))


# --- lerduvor ---------------------------------------------------------------------------------------------------------

func _duvor() -> void:
	if pausad or lage != "duvor":
		return
	fas = "flyger"
	t = 0
	last = true
	_skott = 0
	_fangat.clear()
	var s := 1.0 if _slump.randf() < .5 else -1.0
	var sv := .90 + .10 * _svarighet()
	for i in mini(2, resultat.count(0)):
		var nr := resultat.find(0)
		resultat[nr] = 1
		var x := s * (1.35 if miljo.i_rum else 3.1)
		var z := -4.3
		var p := Vector3(x, Jaktkarna.markhojd(x, z) + .42, z)
		var v := Vector3(-s * _slump.randf_range(.5, 4.2), _slump.randf_range(8.6, 10.6), -_slump.randf_range(14.0, 18.0)) * sv
		s = -s
		_sen(.05 + .55 * i, func():
			ljud.fran("kastare", p, 1.0, 2.5)
			karna.damm(p, 5)
			var id := karna.duva_ny(p, v)
			uppe[id] = {nr = nr, art = -1, klar = false, traffad = false, lat = 1e9, last = true}
			ute_tot += 1)
	_sen(.7, func(): fas = "duvor_ute")


# --- fri jakt ---------------------------------------------------------------------------------------------------------

func _fri() -> void:
	fas = "fri"
	t = 0
	_nyss = 2.5
	karna.vapen_fyll(3)
	rubrik("Fri jakt", "B eller Y öppnar menyn", 3.0)
	hund.hos_dig()


func _fri_steg(dt: float) -> void:
	_nyss -= dt
	var i_luften := 0
	for id in uppe:
		if not uppe[id].klar:
			i_luften += 1
	if _nyss <= 0 and i_luften < 4:
		_nyss = _slump.randf_range(5.0, 12.0)
		var n := 1 if _slump.randf() < .55 else (2 if _slump.randf() < .7 else 3)
		var x := _slump.randf_range(-3.2, 3.2) if miljo.i_rum else _slump.randf_range(-13.0, 13.0)
		var z := _slump.randf_range(-19.0, -11.5)
		var art := _valj_art()
		_guld = false
		for i in n:
			_and(art if art != 4 or i == 0 else 0, Vector3(x + i * 1.3, Miljo.VATTEN_Y + .05, z - i * .8), .2 + .3 * i, _slump.randf_range(13.0, 22.0), FART[spar.v.svarighet] * .94, -1)
	if not _hamtas.is_empty() and hund.scen not in ["hamtar"]:
		var h: Array = _hamtas.pop_front()
		hund.hamta(h[0], h[1], h[2])


func _lamnade(art: int) -> void:
	if art < 0 or lage != "fri":
		return
	fangst[art] = fangst.get(art, 0) + 1
	var alla := 0
	for a in fangst:
		alla += fangst[a]
	rubrik(FaglarVy.NAMN[art], "%d i väskan" % alla, 2.2)
	ljud.direkt("combo_2", .4)


# --- övningar ---------------------------------------------------------------------------------------------------------

func _ovning() -> void:
	fas = "ovar"
	t = 0
	_malsum = 0
	_maln = 0
	karna.vapen_fyll(3)
	hund.vid_menyn()
	match lage:
		"ova_sikta":
			rubrik("Sikta", "med ett öga: kornet mitt i skåran, i höjd med kanten", 4.5)
			for i in 3:
				var z: float = -OVNING_Z[i]
				var x: float = [-1.15, .15, 3.6][i] if not miljo.i_rum else [-1.1, .1, 2.0][i]
				var r: float = [.30, .62, 1.1][i]
				var y: float = [1.05, 1.35, 1.95][i]
				var s := sk.ny("mal%d" % i, Vector3(x, y, z), r, r, {rund = true, klickbar = false, mot = Vector3(0, 1.45, 0), vanta = .1 + .15 * i})
				_stolpe_under(s, r)
				_mal["mal%d" % i] = s
			# facit står kvar bredvid, så att man kan jämföra skotten i lugn och ro
			_facit = sk.ny("facit", Vector3(-2.1, .62, -4.5), 1.72, .60, {klickbar = false, farg = Skyltar.NATT, tackning = .92, vanta = .2, mot = Vector3(0, 1.3, .3)})
			sk.stolpar(_facit, .72, -.02)
			for i in 3:
				sk.text(_facit, "a%d" % i, "%d m" % OVNING_Z[i], Vector2(-.80, .175 - i * .175), .078, Skyltar.GULD, HORIZONTAL_ALIGNMENT_LEFT)
				sk.text(_facit, "b%d" % i, "–", Vector2(-.46, .175 - i * .175), .070, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal)
		"ova_folj":
			rubrik("Följ", "sväng med tavlan och tryck av i farten", 4.0)
			var s := sk.ny("rorlig", Vector3(0, 1.5, -11.0), .75, .75, {rund = true, klickbar = false, lutar = false, vanta = .1})
			_mal.rorlig = s
		"ova_fram":
			if vapen.typ != VapenVy.PISTOL:
				rubrik("Framförhållning", "sikta en andlängd framför", 4.5)
			else:
				rubrik("Framförhållning", "pistolen träffar direkt: sikta mitt på anden", 4.5)
			_nyss = 3.0


func _stolpe_under(s: Dictionary, r: float) -> void:
	var p: Vector3 = s.lage.origin
	var ner := maxf(Jaktkarna.markhojd(p.x, p.z), Miljo.VATTEN_Y) - .4
	var n := Nat.ny("stolpe", sk._stolpmat, s.nod)
	n.position = Vector3(0, ner - p.y, -.07)
	n.scale = Vector3(1.0 + r, p.y - r * .3 - ner, 1.0 + r)


func _ovning_steg(dt: float) -> void:
	if lage == "ova_folj" and _mal.has("rorlig"):
		var s: Dictionary = _mal.rorlig
		var b := 2.6 if miljo.i_rum else 4.8
		var u := t * .95
		s.lage = Transform3D(Basis.IDENTITY, Vector3(b * sin(u), 1.7 + .55 * sin(u * 1.7), -11.0))
	elif lage == "ova_fram":
		_nyss -= dt
		if uppe.is_empty() and _nyss <= 0:
			_nyss = 1.2
			var x := _slump.randf_range(1.0, 3.0) * (1.0 if _slump.randf() < .5 else -1.0)
			_and(0 if _maln % 3 < 2 else 2, Vector3(x, Miljo.VATTEN_Y + .05, -13.0), .2, 16.0, .72, -1)


func _tavla_traffad(namn: String, x: float, y: float, avst: float) -> void:
	if fas != "ovar" or not _mal.has(namn):
		return
	var s: Dictionary = _mal[namn]
	var cm := Vector2(x, y).length() * 100.0
	_maln += 1
	_malsum += cm
	traff_skott += 1
	var p: Vector3 = s.nod.global_transform * Vector3(0, s.h * .5 + .05 + avst * .008, .05)
	var d := "mitt i"
	if cm > 1.0 + avst * .06:
		var delar := []
		if absf(x) > .004 + avst * .0004:
			delar.append("%s cm %s" % [_cm(absf(x)), "höger" if x > 0 else "vänster"])
		if absf(y) > .004 + avst * .0004:
			delar.append("%s cm %s" % [_cm(absf(y)), "över" if y > 0 else "under"])
		d = ", ".join(delar)
	var farg: Color = Skyltar.GULD if cm < avst * .5 else Skyltar.KRAM
	_ensam()
	pop("%d m: %s" % [_avstand(namn, s), d], p, farg, 2.4, .8)
	if not _facit.is_empty() and namn.begins_with("mal"):
		var i := int(namn.right(1))
		Skyltar.rym(sk.text(_facit, "b%d" % i, d, Vector2(-.46, .175 - i * .175), .070, farg, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal), 1.26, .070)
	if cm < avst * .5 + 1.0:
		ljud.direkt("plat", .5, 1.2)
		karna.xr_vibrera(vapen.hand, 8, .8)


func _avstand(namn: String, s: Dictionary) -> int: # från ögat, som man själv skulle säga det
	return int(OVNING_Z[int(namn.right(1))]) if namn.begins_with("mal") else roundi(s.nod.global_position.distance_to(hund.oga))


static func _cm(m: float) -> String:
	return ("%.1f" % (m * 100.0)).replace(".", ",")


# --- resultattavlan ---------------------------------------------------------------------------------------------------

func _resultattavla() -> void:
	_tavla = sk.ny("resultat", Vector3(0, .13, -4.5), 2.36, .44, {klickbar = false, farg = Skyltar.BRUN, tackning = .92, vanta = .01, mot = Vector3(0, 1.1, .5)})
	_rita_tavla()


func _rita_tavla() -> void:
	if _tavla.is_empty() or not sk.alla.has(_tavla.id):
		return
	var ik := PackedVector4Array()
	var bild := 0 if lage == "klassiskt" else 2
	for i in 10:
		var st: int = [0, 1, 2, 3][resultat[i]] if resultat.size() == 10 else 0
		if st == 1 and fmod(t, .5) > .3: # den som är i luften blinkar
			st = 0
		ik.append(Vector4(-.55 + i * .122, .055, .118, bild + 8 * st))
	var finns := vapen.kvar + (vapen.ficka if vapen.ficka >= 0 else (3 - vapen.rymmer() if vapen.kvar >= vapen.rymmer() else 0)) # skotten som är kvar i släppet
	for i in 3:
		ik.append(Vector4(.86 + i * .085, .055, .135, 1 + 8 * (1 if i < finns else 0)))
	sk.ikoner(_tavla, ik)
	sk.text(_tavla, "p", str(poang), Vector2(-1.13, .07), .115, Skyltar.GULD, HORIZONTAL_ALIGNMENT_LEFT)
	sk.text(_tavla, "r", "runda %d" % runda, Vector2(-1.13, -.125), .060, Skyltar.DOV, HORIZONTAL_ALIGNMENT_LEFT, Skyltar.normal)
	sk.text(_tavla, "k", "krav %d   ·   %d kvar" % [krav(), resultat.count(0) + resultat.count(1)] if tagna < krav() else "kravet klarat!", Vector2(0, -.125), .060, Skyltar.DOV if tagna < krav() else Skyltar.GULD, HORIZONTAL_ALIGNMENT_CENTER, Skyltar.normal)
	sk.text(_tavla, "c", "×%d" % ganger() if ganger() > 1 else "", Vector2(1.13, -.125), .085, Skyltar.GULD, HORIZONTAL_ALIGNMENT_RIGHT)


func ganger() -> int:
	return 1 if combo < 3 else (2 if combo < 6 else (3 if combo < 10 else (4 if combo < 15 else 5)))


# --- texter i luften --------------------------------------------------------------------------------------------------

func rubrik(a: String, b := "", tid := 2.0, farg := Skyltar.KRAM) -> void:
	_rubrik.text = a
	_rubrik.modulate = farg
	_under.text = b
	_rubriktid = tid
	var y := 2.05 if miljo.i_rum else 2.9
	_rubrik.position = Vector3(0, y, -7.4)
	_under.position = Vector3(0, y - .42, -7.4)
	_rubrik.visible = true
	_under.visible = b != ""


func pop(s: String, p: Vector3, farg := Skyltar.KRAM, tid := 1.3, storlek := 1.0) -> void:
	var i := 0
	for j in _popt.size():
		if _popt[j] <= 0:
			i = j
			break
		if _popt[j] < _popt[i]:
			i = j
	var l := _pop[i]
	l.text = s
	l.modulate = farg
	l.outline_modulate.a = .85
	l.position = p
	var av := maxf(2.0, p.distance_to(hund.oga))
	l.pixel_size = storlek * av * .034 / (72 * .72)
	l.visible = true
	_popt[i] = tid
	_popv[i] = Vector3(0, av * .035, 0)


func _ensam() -> void: # i övningarna syns bara det senaste skottet, annars hamnar texterna på varandra
	_rubriktid = minf(_rubriktid, .25)
	_popt.fill(0.0)
	for l in _pop:
		l.visible = false


func ring(p: Vector3, storlek: float, farg: Color) -> void:
	var r: Array = _ringar[0]
	for q in _ringar:
		if q[1] < r[1]:
			r = q
	r[1] = 1.8
	r[0].position = p
	r[0].scale = Vector3.ONE * storlek
	r[0].material_override.set_shader_parameter("farg", Vector4(farg.r, farg.g, farg.b, 1))
	r[0].visible = true


# --- skott och händelser ----------------------------------------------------------------------------------------------

func skott(_nr: int, _typ: int, o: Vector3, d: Vector3) -> void:
	if hund.skott(o, d):
		pop("Skvätt duckar!", hund.plats + Vector3(0, 1.0, 0), Skyltar.KRAM, 1.4, .8)
	if not igang() or pausad or fas not in ["flyger", "duvor_ute", "fri", "ovar"]:
		return
	skott_tot += 1
	_skott += 1
	_skotttid = 0


func _traff(nr: int, p: Vector3, avst: float, art: int) -> void:
	combo += 1
	langsta = maxi(langsta, combo)
	tagna_tot += 1
	_traffade[nr] = _traffade.get(nr, 0) + 1
	if _traffade[nr] == 1:
		traff_skott += 1
	var m := ganger()
	var pp: int = (POANG[art] if art >= 0 else 100) * m
	var text := "%d" % ((POANG[art] if art >= 0 else 100))
	if m > 1:
		text += " ×%d" % m
	if avst > 27.0:
		pp += 100
		text += "\nlångskott +100"
	if _traffade[nr] == 2:
		pp += 300
		text += "\ntvå i samma skott +300"
	if lage in ["klassiskt", "duvor"]:
		poang += pp
		pop(text, p + Vector3(0, .5, 0), Skyltar.GULD if m > 1 or art == 4 else Skyltar.KRAM, 1.5)
		if m > 1 or combo == 3:
			ljud.direkt("combo_%d" % clampi(combo - 2, 1, 8), .35)
	elif lage == "ova_fram":
		pop("mitt i!", p + Vector3(0, .5, 0), Skyltar.GULD, 1.6)
		_maln += 1
	if art == 4:
		rubrik("Guldand!", "den tar man inte varje dag", 2.4, Skyltar.GULD)
		ljud.jingel("guldand", .9)
	karna.xr_vibrera(vapen.hand, 8, 1.0)


func handelse(typ: int, id: int, art: int, nr: int, a: float, b: float, c: float, p: Vector3, _v: Vector3) -> void:
	match typ:
		0: # träffad
			ljud.fran("traff", p, 1.0, 5.0)
			if uppe.has(id):
				var u: Dictionary = uppe[id]
				if not u.traffad:
					u.traffad = true
					u.lat = 1e9
					u.tid = 0.0
					if u.nr >= 0:
						if resultat[u.nr] == 3: # den var redan på väg bort
							return
						resultat[u.nr] = 2
						tagna += 1
						_fangat.append(art)
					_traff(nr, p, a, art)
		1: # landade
			match int(a):
				1: ljud.fran("plask", p, 1.0, 4.0)
				2:
					ljud.fran("vass", p, 1.0, 4.0)
					ljud.fran("plask", p, .7, 4.0)
				4: ljud.fran("tra", p, 1.0, 2.0)
				_: ljud.fran("mark", p, 1.0, 3.0)
			if uppe.has(id):
				uppe[id].klar = true
				if lage == "fri":
					_hamtas.append([id, art, p])
					uppe.erase(id)
				elif lage == "ova_fram":
					_sen(1.0, func(): karna.and_hamta(id))
					uppe.erase(id)
					_nyss = 1.6
		2: _kom_undan(id)
		3: # syns över vassen
			if uppe.has(id):
				_lat(art, p, 1.0)
		4: # lerduva träffad
			ljud.fran("kross", p, 1.0, 6.0)
			if uppe.has(id) and not uppe[id].klar:
				uppe[id].klar = true
				uppe[id].traffad = true
				resultat[uppe[id].nr] = 2
				tagna += 1
				_traff(nr, p, a, -1)
		5:
			if uppe.has(id) and not uppe[id].klar:
				uppe[id].klar = true
				resultat[uppe[id].nr] = 3
				combo = 0
		6: sk.traff(id, a, b, c, vapen.typ != VapenVy.PISTOL)
		7: # skottet slog ner
			if id == 1 or id == 2:
				ljud.fran("droppe", p, .5, 3.0)
				if id == 2:
					ljud.fran("vass", p, .4, 3.0)
			else:
				ljud.fran("mark", p, .35, 2.0)
		8: _bom(id, a, b, c, p)
		9: ljud.fran("vinge", p, clampf(a, .1, 1.0) * .75, 2.2, TON[clampi(art, 0, 4)])


func _bom(id: int, fram: float, over: float, vinkel: float, p: Vector3) -> void:
	if lage in ["klassiskt", "duvor"] and fas in ["flyger", "duvor_ute"]:
		return
	if lage == "ova_fram" and id > 0 and vinkel >= 0 and vinkel < .5:
		var delar := []
		if absf(fram) > .06:
			delar.append("%s %s" % [_meter(absf(fram)), "framför" if fram > 0 else "bakom"])
		if absf(over) > .06:
			delar.append("%s %s" % [_meter(absf(over)), "över" if over > 0 else "under"])
		_ensam()
		pop(" · ".join(delar) if not delar.is_empty() else "så nära!", p + Vector3(0, .7, 0), Skyltar.ROD, 2.0)
		var f := Vector3.RIGHT
		if faglar.fart.has(id):
			f = faglar.fart[id].normalized()
		ring(p + f * fram + Vector3(0, over, 0), .5, Skyltar.ROD)


static func _meter(m: float) -> String:
	return "%d cm" % roundi(m * 100) if m < 1.0 else ("%.1f m" % m).replace(".", ",")


func _kom_undan(id: int) -> void:
	if not uppe.has(id) or uppe[id].klar or uppe[id].traffad:
		return
	var u: Dictionary = uppe[id]
	u.klar = true
	if u.nr >= 0 and resultat[u.nr] != 3:
		resultat[u.nr] = 3
		combo = 0
	if u.nr < 0:
		uppe.erase(id)
		if lage != "fri":
			combo = 0


func _lat(art: int, p: Vector3, g: float) -> void:
	var l: Array = LATEN[art]
	ljud.fran(l[_slump.randi() % l.size()] if _slump.randf() < .4 else l[0], p, g, 3.5, TON[art])


# --- varje bild -------------------------------------------------------------------------------------------------------

func rita(dt: float) -> void:
	for i in _pop.size():
		if _popt[i] > 0:
			_popt[i] -= dt
			_pop[i].position += _popv[i] * dt
			var a := clampf(_popt[i] * 2.5, 0.0, 1.0)
			_pop[i].modulate.a = a
			_pop[i].outline_modulate.a = a * .85
			_pop[i].visible = _popt[i] > 0
	for r in _ringar:
		if r[1] > 0:
			r[1] -= dt
			r[0].visible = r[1] > 0
	if _rubriktid > 0:
		_rubriktid -= dt
		var a := clampf(_rubriktid * 3.0, 0.0, 1.0)
		for l in [_rubrik, _under]:
			l.modulate.a = a
			l.outline_modulate.a = a * .85
	if _rubriktid <= 0:
		_rubrik.visible = false
		_under.visible = false
	if not igang() or pausad:
		return
	t += dt
	for e in _efter.duplicate():
		e[0] -= dt
		if e[0] <= 0:
			_efter.erase(e)
			e[1].call()
			if pausad or not igang():
				return
	_skotttid += dt
	var narm := Vector3.INF
	for id in uppe.keys():
		var u: Dictionary = uppe[id]
		if faglar.ute.has(id):
			narm = faglar.ute[id]
			u.lat -= dt
			if u.lat <= 0 and not u.traffad:
				u.lat = _slump.randf_range(1.1, 2.8)
				_lat(u.art, narm, .8)
	hund.folj = narm
	match fas:
		"flyger", "duvor_ute": _i_luften(dt)
		"laddar": _laddar(dt)
		"fri": _fri_steg(dt)
		"ovar": _ovning_steg(dt)
	if not _tavla.is_empty():
		_rita_tavla()


func _i_luften(dt: float) -> void:
	var kvar := 0
	var vantar := 0
	for id in uppe:
		var u: Dictionary = uppe[id]
		if u.klar:
			continue
		if u.traffad:
			u.tid += dt
			if u.tid < 1.15: # låt den falla innan hunden ger sig av
				vantar += 1
		else:
			kvar += 1
	var slut := _skott >= 3 and _skotttid > (.12 if vapen.typ == VapenVy.PISTOL else .34)
	if kvar > 0 and slut and lage == "klassiskt":
		for id in uppe:
			var u: Dictionary = uppe[id]
			if not u.klar and not u.traffad:
				karna.and_fly(id)
				u.klar = true
				resultat[u.nr] = 3
		combo = 0
		_flydde(kvar)
		return
	if lage == "klassiskt" and kvar > 0: # tiden är ute: den som redan är långt bort räknas som borta
		for id in uppe:
			var u: Dictionary = uppe[id]
			if not u.klar and not u.traffad and faglar.tillstand.get(id, 0) == 3 and faglar.ute[id].length() > 42.0:
				u.klar = true
				resultat[u.nr] = 3
				combo = 0
				_flydde(1)
	if kvar == 0 and vantar == 0 and not uppe.is_empty() and t > 1.2:
		if lage == "klassiskt":
			_slappet_slut()
		elif fas == "duvor_ute":
			last = false
			uppe.clear()
			if resultat.count(0) > 0:
				fas = "laddar"
				t = 0
				_tips = 0
			else:
				_sen(.8, func(): _runda_klar())
				fas = "vantar"


func _flydde(n: int) -> void:
	rubrik("Den kom undan" if n == 1 else "De kom undan", "", 1.5)
	ljud.direkt("backa", .35)


## Väntar tills vapnet är laddat. Den som inte vet hur man gör får hjälp.
func _laddar(dt: float) -> void:
	_tips += dt
	var laddat := vapen.kvar >= vapen.rymmer() and vapen.oppet < .05
	if not laddat:
		if _tips > 1.6 and _rubriktid <= 0:
			var hur := ["vicka pipan nedåt och upp igen, eller tryck A / X", "vicka pipan nedåt och hämta patroner vid höften", "ett ögonblick"]
			if vapen.automat():
				hur = ["vicka till vapnet, eller tryck A / X", "hämta patroner vid höften och för in dem underifrån", "ett ögonblick"]
			rubrik("Ladda om", hur[spar.v.omladdning], 3.0)
		if _tips > 9.0:
			karna.vapen_fyll(3)
		return
	if t < .15:
		return
	if lage == "klassiskt":
		fas = "letar"
		t = 0
		_x = _slump.randf_range(-1.6, 1.6)
		hund.intro(_x, true)
	else:
		fas = "vantar"
		_sen(.45, func(): _duvor())
