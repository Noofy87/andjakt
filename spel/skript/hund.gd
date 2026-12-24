class_name HundVy
extends Node3D
## Skvätt: kroppen, pälsen, det den bär och vad den tar sig för. Själva rörelserna räknas i kärnan (kod/src/hund.cpp).

enum G { STA, SITT, NOSA, STAND, HOPP, UNDRAR, SPANAR, BAR, SKAKA, KLAPPAS, SKALL, LIGG, BUGA, VINKA }
signal skramt # den har hoppat in i vassen: nu lyfter de
signal klar(vad: String)
signal lamnade(art: int)

const LAGER := [6, 4, 2, 0] # pälsens skal utanför kroppen, efter avståndet
const AVSTAND := [2.2, 4.5, 8.0]
const VASSKANT := -8.5
# leden, dess vila och klotets storlek, för skuggorna
const KLOT := [[0, Vector3(0, .400, .200), .135], [1, Vector3(0, .425, .030), .130], [2, Vector3(0, .400, -.140), .140], [4, Vector3(0, .615, -.330), .100],
	[17, Vector3(-.080, .035, -.165), .048], [20, Vector3(.080, .035, -.165), .048], [23, Vector3(-.080, .035, .238), .048], [26, Vector3(.080, .035, .238), .048],
	[11, Vector3(0, .505, .375), .040]]
# fågeln i munnen: hur stor den är och hur mycket käkarna öppnas om dess hals, efter arten
const STORLEK := [1.18, 1.12, .82, 1.02, 1.12]
const GAP := [.60, .56, .28, .58, .56]

var karna: Jaktkarna
var ljud: Ljuden
var miljo: Miljo
var faglar: FaglarVy
var oga := Vector3(0, 1.4, 0)
var hander: Array[Vector3] = [Vector3(9, 9, 9), Vector3(9, 9, 9)]
var folj := Vector3.INF # fågeln den håller ögonen på
var plats := Vector3.ZERO
var huvud := Vector3.ZERO
var gor := G.STA
var bar := -1 # arten i munnen
var klappad := 0.0 # sekunder i sträck
var scen := ""
var blot := 0.0
var _w := PackedFloat32Array()
var _ko := [] # det den ska göra, i tur och ordning
var _nu := {}
var _t := 0.0
var _framme := false
var _glad := .6
var _gap := 0.0
var _duck := 0.0
var _slump := RandomNumberGenerator.new()
var _rot: Node3D
var _slata: Array[MeshInstance3D] = []
var _pals: MultiMeshInstance3D
var _palsmat: ShaderMaterial
var _har: MeshInstance3D # hårets mjuka kanter
var _harmat: ShaderMaterial
var _svaj := Vector3.ZERO # hur håret släpar efter, i hundens riktning
var _svaj_v := Vector3.ZERO
var _forra_plats := Vector3.ZERO
var _forra_fart := Vector3.ZERO
var _slatmat: Array[ShaderMaterial] = []
var _buffertar: Array[PackedFloat32Array] = []
var _niva := -1
var _fagel: MeshInstance3D
var _fagelmat: ShaderMaterial
var _grepp := Vector3.ZERO
var _stegnr := 0
var _flas := 0.0
var _puls := 0.0
var _droppa := 0.0
var _forra_gor := -1
var _pratat := {}


func bygg(k: Jaktkarna, l: Ljuden, m: Miljo, f: FaglarVy, b: Dictionary) -> void:
	karna = k
	ljud = l
	miljo = m
	faglar = f
	_rot = Node3D.new()
	add_child(_rot)
	var ruta := AABB(Vector3(-1.2, -.6, -1.2), Vector3(2.4, 2.2, 2.4))
	for q in [["hund_pals", "skinn", {karta = b.hund}], ["hund_har", "har", {karta = b.har}], ["hund_slat", "hund", {}], ["hund_duk", "hund", {}]]:
		var mat := Nat.material(q[1], q[2])
		var n := Nat.ny(q[0], mat, _rot)
		n.custom_aabb = ruta
		_slata.append(n)
		_slatmat.append(mat)
	_harmat = Nat.material("harmjuk", {karta = b.har}, 6)
	_har = Nat.ny("hund_har", _harmat, _rot)
	_har.custom_aabb = ruta
	_har.sorting_offset = .3 # efter pälsens skal
	_palsmat = Nat.material("pals", {karta = b.hund}, 6)
	_pals = Nat.svarm(Nat.alla.hund_pals, _palsmat, LAGER[0], _rot)
	_pals.multimesh.custom_aabb = ruta
	for n in LAGER:
		var d := PackedFloat32Array()
		for i in LAGER[0]:
			d.append_array([1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 1, 1, 1, 1, minf(1.0, (i + 1.0) / maxi(1, n)), 0, 0, 0])
		_buffertar.append(d)
	_fagelmat = Nat.material("and")
	miljo.ring_mat.append(_fagelmat)
	_fagel = Nat.ny("and_grasand", _fagelmat, self)
	var buren := karna.buren()
	_fagelmat.set_shader_parameter("ben", buren)
	_grepp = _led(buren, 1, Vector3(0, .0475, -.192)) # mitt i halsen
	_fagel.custom_aabb = AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2))
	_fagel.visible = false
	_w = karna.hund_steg(.01)
	visible = false


# --- vad den ska göra -------------------------------------------------------------------------------------------------
# Ett steg: till (plats eller null), fart, gor (under vägen), sen (när den är framme), tid (hur länge den stannar),
# blick ("du", "mal", "and" eller en plats), glad, gap, da (körs när steget börjar), nar (körs när den är framme)

func gor_(namn: String, steg: Array) -> void:
	scen = namn
	_ko = steg
	_nasta()


func _nasta() -> void:
	if _ko.is_empty():
		var s := scen
		scen = ""
		_nu = {}
		if s != "":
			klar.emit(s)
		return
	_nu = _ko.pop_front()
	_t = 0.0
	_framme = false
	if _nu.has("da"):
		_nu.da.call()


func stall(p: Vector3, riktning: float) -> void: # ställer den någonstans, bara när ingen ser
	karna.hund_satt(p, riktning)
	plats = p


func gom() -> void:
	visible = false
	bar = -1
	scen = ""
	_ko = []
	_nu = {}


func ute_ur_bild() -> Vector3:
	var s := -1.0 if _slump.randf() < .5 else 1.0
	return Vector3(s * (2.5 if miljo.i_rum else 6.5), 0, -5.2)


## In från sidan, nosar upp dem, stelnar till, tittar på spelaren och kastar sig in i vassen.
func intro(x: float, kort := false) -> void:
	if not visible:
		var p := ute_ur_bild()
		stall(p, atan2(p.x, 0) * .5)
		visible = true
	bar = -1
	var s := signf(plats.x) if absf(plats.x) > .4 else 1.0
	var steg := []
	if not kort:
		steg.append({till = Vector3(x + s * 1.7, 0, -5.4), fart = 3.4, gor = G.STA, blick = "mal", glad = .8})
		steg.append({till = Vector3(x + s * .2, 0, -6.1), fart = .85, gor = G.NOSA, blick = "mal", glad = .7, da = func(): _lat("sniff", .5)})
		steg.append({tid = .85, gor = G.STAND, blick = Vector3(x, .4, VASSKANT - 2.0), glad = .6, da = func(): _lat("gny", .5)})
		steg.append({tid = .60, gor = G.STA, blick = "du", glad = .9})
	else:
		steg.append({till = Vector3(x, 0, -7.0), fart = 4.6, gor = G.STA, blick = "mal", glad = .9})
	steg.append({till = Vector3(x, 0, VASSKANT + .4), fart = 5.0, gor = G.STA, blick = "mal", glad = 1.0, gap = .5})
	steg.append({till = Vector3(x * 1.05, 0, VASSKANT - 1.9), fart = 5.2, tid = .1, max = .75, gor = G.HOPP, blick = "mal", glad = 1.0, gap = .5, nar = _i_vassen})
	gor_("intro", steg)


func _i_vassen() -> void:
	var p := Vector3(plats.x, Miljo.VATTEN_Y, plats.z)
	karna.plask(p, .9)
	ljud.fran("plask", p, .8)
	ljud.fran("vass", p, .9, 2.0)
	blot = 1.0
	skramt.emit()


## Bredvid resultattavlan, på den sida där fågeln föll. Mitt framför dig står tavlan i vägen.
func _bredvid(x: float, om := 0.0) -> Vector3:
	return Vector3((-1.0 if x < 0 else 1.0) * (clampf(absf(x) * .45, 1.75, 2.1) + om), 0, -4.9)


## Kommer fram ur vassen med det den hämtat, stolt som en tupp.
func visa_fangst(arter: Array, x: float) -> void:
	_fram_ur_vassen(x)
	var steg := []
	for i in arter.size():
		var a: int = arter[i]
		steg.append({till = _bredvid(x, i * .5), fart = 5.0, gor = G.BAR, blick = "du", glad = 1.0, da = func(): bar = a})
		steg.append({tid = 1.05 if arter.size() == 1 else .8, gor = G.BAR, blick = "du", glad = 1.0, da = func(): _lat("flas", .4)})
	steg.append({till = Vector3(x * .7, 0, VASSKANT + .2), fart = 5.0, gor = G.BAR, blick = "mal", glad = .9})
	gor_("fangst", steg)


## Kom tomhänt ur vassen: den letar, ser efter fåglarna som flög och väntar på nästa, som en riktig fågelhund.
func tomhant(x: float) -> void:
	_fram_ur_vassen(x)
	var bort := Vector3(x * 2.0 + _slump.randf_range(-6, 6), 9.0, -30.0)
	var steg := [{till = _bredvid(x), fart = 4.2, gor = G.STA, blick = "mal", glad = .4, da = func(): bar = -1}]
	match _slump.randi() % 3:
		0: # ser efter dem och sedan på dig
			steg.append({tid = 1.1, gor = G.SPANAR, blick = bort, glad = .35})
			steg.append({tid = .9, gor = G.UNDRAR, blick = "du", glad = .4, da = func(): _lat("gny", .3)})
		1: # skakar av sig vattnet
			steg.append({tid = 1.35, gor = G.SKAKA, blick = "du", glad = .4, da = func():
				if blot > .3:
					_lat("skaka", .7)
					_droppa = 1.2})
			steg.append({tid = .7, gor = G.SPANAR, blick = bort, glad = .4})
		_: # nosar en sista gång
			steg.append({tid = 1.0, gor = G.NOSA, blick = "mal", glad = .5, da = func(): _lat("sniff", .5)})
			steg.append({tid = 1.0, gor = G.SPANAR, blick = bort, glad = .4})
	steg.append({till = Vector3(x * .7, 0, VASSKANT + .2), fart = 4.6, gor = G.STA, blick = "mal", glad = .6})
	gor_("tomhant", steg)


func _fram_ur_vassen(x: float) -> void:
	if not visible or plats.z > VASSKANT + .8:
		if not visible:
			stall(Vector3(clampf(x, -3.5, 3.5), 0, VASSKANT - .8), PI)
		visible = true
	ljud.fran("vass", plats, .6, 2.0)


## Hämtar på riktigt: ut till fågeln, tillbaka med den och lägger den vid spelaren.
func hamta(id: int, art: int, p: Vector3) -> void:
	if not visible:
		stall(ute_ur_bild(), 0)
		visible = true
	var hem := vid_dig()
	gor_("hamtar", [
		{till = p, fart = 5.5, gor = G.STA, blick = "mal", glad = 1.0, gap = .4, nar = func():
			karna.and_hamta(id)
			bar = art
			ljud.fran("vass", plats, .5)},
		{tid = .25, gor = G.BAR, blick = "du", glad = 1.0},
		{till = hem + Vector3(0, 0, -.9), fart = 5.0, gor = G.BAR, blick = "du", glad = 1.0},
		{tid = 1.5, gor = G.SKAKA, blick = "du", glad = .8, da = func():
			if blot > .3:
				_lat("skaka", .9)
				_droppa = 1.2
			else:
				_t = 9.0},
		{till = hem, fart = 1.6, gor = G.BAR, blick = "du", glad = 1.0},
		{tid = .9, gor = G.BAR, blick = "du", glad = 1.0},
		{tid = .5, gor = G.SITT, blick = "du", glad = 1.0, gap = .4, da = func():
			lamnade.emit(bar)
			bar = -1},
	])


func vid_dig() -> Vector3:
	return Vector3(-.72, 0, -.70) if not miljo.i_rum else Vector3(-.60, 0, -1.05)


## Sätter sig hos spelaren och vill bli klappad.
func hos_dig() -> void:
	if not visible:
		stall(ute_ur_bild(), 0)
		visible = true
	bar = -1
	gor_("hos", [{till = vid_dig() + Vector3(.2, 0, -.9), fart = 3.6, gor = G.STA, blick = "du", glad = 1.0, gap = .5},
		{till = vid_dig(), fart = 1.3, gor = G.STA, blick = "du", glad = 1.0, gap = .5}, {tid = 1e9, gor = G.SITT, blick = "du", glad = 1.0, gap = .45}])


## Sitter vid sidan av skyltarna och följer med i vad som händer.
func vid_menyn() -> void:
	if not visible:
		stall(ute_ur_bild(), 0)
		visible = true
	bar = -1
	var p := Vector3(-1.05, 0, -2.0) if not miljo.i_rum else Vector3(-1.0, 0, -1.55)
	gor_("meny", [{till = p, fart = 2.4, gor = G.STA, blick = "du", glad = .9, gap = .45}, {tid = 2.6, gor = G.SITT, blick = "du", glad = .9, gap = .4}, {tid = 1e9, gor = G.SITT, blick = "du", glad = .8, gap = .35, fri = true}])


func hurra() -> void: # perfekt runda
	gor_("hurra", [{till = Vector3(-.7, 0, -2.6), fart = 4.5, gor = G.STA, blick = "du", glad = 1.0, gap = .6}, {tid = 1.2, gor = G.BUGA, blick = "du", glad = 1.0, gap = .6, da = func(): _lat("skall", .9)},
		{tid = 1.6, gor = G.SITT, blick = "du", glad = 1.0, gap = .5}])


## Skott åt dess håll. Den trycker sig mot marken och ser sig sedan om: den går inte att träffa.
func skott(o: Vector3, d: Vector3) -> bool:
	if not visible or _duck > 0:
		return false
	var m := plats + Vector3(0, .42, 0)
	var s := (m - o).dot(d)
	if s < .3 or (o + d * s).distance_to(m) > .48:
		return false
	_duck = 1.5
	return true


func _lat(n: String, g := 1.0, om := 0.0) -> void:
	if om > 0:
		await get_tree().create_timer(om).timeout
	if visible:
		ljud.fran(n, huvud, g, 1.4, 1.0)


# --- varje bild -------------------------------------------------------------------------------------------------------

func rita(dt: float) -> void:
	if not visible:
		return
	_t += dt
	var till = _nu.get("till", null)
	var g: int = _nu.get("gor", G.STA)
	var fart: float = _nu.get("fart", 0.0) if till != null else 0.0
	if _framme and _nu.has("sen"):
		g = _nu.sen
	if blot > .5 and plats.y < Miljo.VATTEN_Y + .02:
		fart = minf(fart, 3.4) # simmar
	var bl: Vector3 = oga
	var b = _nu.get("blick", "du")
	if b is Vector3:
		bl = b
	elif b == "mal" and till != null:
		bl = till + Vector3(0, .3, 0)
	elif b == "and" and folj != Vector3.INF:
		bl = folj
	_gap = GAP[bar] if bar >= 0 else float(_nu.get("gap", 0.0))
	_glad = _nu.get("glad", .6)
	# klappas: en hand nära huvudet eller ryggen
	var klapp := -1
	if bar < 0 and scen in ["hos", "meny", "hurra"]:
		for i in 2:
			if hander[i].distance_to(huvud) < .24 or hander[i].distance_to(plats + Vector3(0, .5, 0)) < .24:
				klapp = i
	if klapp >= 0 and _duck <= 0:
		if klappad == 0:
			_lat("gny", .5)
		klappad += dt
		g = G.KLAPPAS
		_glad = 1.0
		_puls -= dt
		if _puls <= 0: # hjärtat och svansen känns i handen
			_puls = .42
			karna.xr_vibrera(klapp, 9, .55)
	else:
		if klappad > 1.0:
			_lat("skall" if _slump.randf() < .4 else "flas", .6)
		klappad = 0
	if _duck > 0:
		_duck -= dt
		g = G.LIGG if _duck > .55 else G.SPANAR
		fart = 0
	gor = g as G
	karna.hund_mal(till if till != null else plats, fart, g, bl, _glad, _gap)
	_w = karna.hund_steg(dt)
	plats = Vector3(_w[9], _w[10], _w[11])
	huvud = Vector3(_w[31], _w[32], _w[33])
	if _duck <= 0 and not _nu.is_empty():
		if till != null and not _framme:
			var langst: float = _nu.get("max", 1.5 + 2.2 * plats.distance_to(till) / maxf(.3, fart) + 6.0)
			if Vector2(plats.x - till.x, plats.z - till.z).length() < .16 or _t > langst:
				_framme = true
				_t = 0
				if _nu.has("nar"):
					_nu.nar.call()
		if (_framme or till == null) and _t >= _nu.get("tid", 0.0):
			_nasta()
	_utseende(dt)
	_later(dt)


func _utseende(dt: float) -> void:
	var l := Nat.lage(_w, 0)
	_rot.transform = l
	var ben := karna.hund_ben()
	var av := plats.distance_to(oga)
	if _w[30] > .5:
		blot = 1.0
	else:
		blot = maxf(0.0, blot - dt * (.6 if gor == G.SKAKA else .035))
	_slapa(dt, l)
	for m: ShaderMaterial in _slatmat + [_palsmat, _harmat]:
		m.set_shader_parameter("ben", ben)
		m.set_shader_parameter("blot", blot)
	_slatmat[2].set_shader_parameter("tunga", _w[34])
	for m: ShaderMaterial in [_slatmat[1], _palsmat, _harmat]:
		m.set_shader_parameter("svaj", _svaj)
	var niva := 3
	for i in 3:
		if av < AVSTAND[i] + (.3 if _niva <= i else 0.0):
			niva = i
			break
	if niva != _niva:
		_niva = niva
		_pals.multimesh.buffer = _buffertar[niva]
		_pals.multimesh.visible_instance_count = LAGER[niva]
		_pals.visible = LAGER[niva] > 0
	_palsmat.render_priority = Miljo.ordning(av)
	_harmat.render_priority = _palsmat.render_priority
	# skuggan
	var klot := PackedVector4Array()
	for k in KLOT:
		var p := _led(ben, k[0], k[1])
		p = l * p
		klot.append(Vector4(p.x, p.y, p.z, k[2]))
	miljo.skuggor(klot, plats)
	_fagel.visible = bar >= 0
	if bar >= 0:
		_fagel.mesh = FaglarVy.form(bar)
		FaglarVy.drakt(_fagelmat, bar, faglar.dukt(bar))
		# den hålls om halsen: huvudet dinglar på ena sidan, kroppen hänger ner på den andra och gungar i takt med stegen
		var mun := Nat.lage(_w, 12)
		var bak := Vector3(l.basis.z.x, 0, l.basis.z.z).normalized()
		var hoger := Vector3.UP.cross(bak)
		var gung := sin(Time.get_ticks_msec() * .011) * .035 * minf(_w[24], 4.0)
		var fram := (hoger * .60 + Vector3.UP * .80).rotated(bak, gung)
		var upp := (hoger * -.80 + Vector3.UP * .60).rotated(bak, gung)
		var bas := Basis(upp.cross(-fram), upp, -fram).scaled_local(Vector3.ONE * STORLEK[bar])
		_fagel.transform = Transform3D(bas, mun * Vector3(0, .019 - .0160 * STORLEK[bar], .040) - bas * _grepp)


## Det långa håret är tungt: det släpar efter när den rusar och svänger tillbaka när den stannar.
func _slapa(dt: float, l: Transform3D) -> void:
	var fart := (plats - _forra_plats) / maxf(dt, .001)
	if plats.distance_to(_forra_plats) > .6:
		fart = Vector3.ZERO
	var acc := (fart - _forra_fart) / maxf(dt, .001)
	_forra_plats = plats
	_forra_fart = fart
	var kraft := l.basis.inverse() * (fart * -.42 - acc.limit_length(40.0) * .05)
	_svaj_v += ((kraft - _svaj) * 130.0 - _svaj_v * 11.0) * minf(dt, .03)
	_svaj = (_svaj + _svaj_v * minf(dt, .03)).limit_length(2.6)


static func _led(ben: PackedVector4Array, i: int, p: Vector3) -> Vector3:
	var q := Vector4(p.x, p.y, p.z, 1)
	return Vector3(ben[i * 3].dot(q), ben[i * 3 + 1].dot(q), ben[i * 3 + 2].dot(q))


func _later(dt: float) -> void:
	var n := int(_w[25])
	if n != _stegnr:
		_stegnr = n
		var fart: float = _w[24]
		var u := Jaktkarna.underlag(plats.x, plats.z)
		var hos := absf(plats.x) < 1.7 and plats.z > -1.15 and plats.z < 1.55 and not miljo.i_rum
		if _w[30] > .5:
			if n % 2 == 0:
				ljud.fran("vada", plats, .5, 1.5)
				karna.plask(Vector3(plats.x, Miljo.VATTEN_Y, plats.z), .16)
		elif hos:
			ljud.fran("tass_tra", plats, .20 + .10 * fart, .8)
		else:
			ljud.fran("tass_gras", plats, .12 + .07 * fart, .8)
		if u == 2 and n % 3 == 0:
			ljud.fran("vass", plats, .3, 1.5)
	if _gap > .35 and bar < 0 and plats.distance_to(oga) < 5.0:
		_flas -= dt
		if _flas <= 0:
			_flas = ljud.langd.get("flas", 1.5) + _slump.randf_range(.5, 2.5)
			_lat("flas", .28)
	if gor == G.NOSA:
		_flas -= dt
		if _flas <= 0:
			_flas = .55
			_lat("sniff", .55)
	if _droppa > 0:
		_droppa -= dt
		if _slump.randf() < dt * 14.0:
			karna.plask(plats + Vector3(_slump.randf_range(-.25, .25), .35, _slump.randf_range(-.2, .2)), .10)
