extends Node
## Prov av hela spelet på datorn, utan headset. Körs av verktyg/prov_spel.py och följer inte med i appen.
## En simulerad spelare håller i vapnet, siktar, trycker av och laddar om genom samma kod som i headsetet.
## Klockan körs för hand, så att det går fortare än på riktigt.

const BILD := 1.0 / 90.0
const FRAM := .035 # ett riktigt headset visar bilden så här långt efter att den börjat räknas

var app
var karna: Jaktkarna
var ut := ""
var fel := 0
var antal := 0
var tid := 0.0
var oga := Vector3(0, 1.62, 0)
# spelaren
var skjuter := false
var traffsaker := .004 # spridning i radianer
var reaktion := .45
var vill := "" # skylten den vill skjuta på
var mal := Vector3(0, 1.8, -20) # dit vapnet pekar
var avtryck := 0.0
var _sikte := Vector3(0, 1.8, -20)
var _mal_id := -1
var _mal_t := 0.0
var _tryck_t := -1.0
var _vila := 0.0
var _slump := RandomNumberGenerator.new()
var _fore := Basis.IDENTITY
var _skott := 0
var _vy: SubViewport
var _kam: Camera3D


func _ready() -> void:
	var arg := {}
	for a in OS.get_cmdline_user_args():
		var d := a.split("=")
		arg[d[0]] = d[1] if d.size() > 1 else ""
	ut = arg.get("ut", "user://")
	OS.low_processor_usage_mode = false
	_slump.seed = int(arg.get("fro", "7"))
	DirAccess.remove_absolute(Spara.FIL)
	app = load("res://skript/start.gd").new()
	app.prov = true
	app.utan_ljud = arg.has("bild") or arg.has("ogon")
	app.halv = arg.has("bild") or arg.has("ogon")
	app.spar.fil = "user://prov.json"
	DirAccess.remove_absolute("user://prov.json")
	add_child(app)
	karna = app.karna
	karna.prov_framtid(FRAM * 1000.0)
	await app.laddat
	var vad: String = arg.get("vad", "spel")
	for v in vad.split(","):
		print("\n--- ", v)
		if has_method("prov_" + v):
			await call("prov_" + v, arg)
		else:
			kolla(false, "okänt prov " + v)
	print("\n%d prov, %d fel" % [antal, fel])
	app.queue_free()
	await get_tree().process_frame
	get_tree().quit(1 if fel else 0)


func kolla(ok: bool, namn: String, extra := "") -> void:
	antal += 1
	if not ok:
		fel += 1
	print("%s %s  %s" % ["  ok " if ok else " FEL ", namn, extra])


# --- den simulerade spelaren ------------------------------------------------------------------------------------------

## Vapnet hålls så att ögat ser rakt längs siktlinjen mot punkten p.
var _forrad := Vector3.ZERO


func hall(p: Vector3) -> void:
	var m: PackedFloat32Array = app.vapen.matt(app.v.vapen)
	var d := (p - oga).normalized()
	var w := _forrad.cross(d) / BILD if _forrad != Vector3.ZERO and _forrad != d else Vector3.ZERO # så fort vrids handen
	_forrad = d
	var b := Basis.looking_at(d, Vector3.UP)
	var hagel: bool = app.v.vapen != 0
	var o := oga + d * (.30 if hagel else .55) - b.y * m[0]
	var lage := Transform3D(b, o)
	var h := 0 if app.v.vanster else 1
	var hand: Transform3D = app.origo.transform.affine_inverse() * lage
	hand.basis = hand.basis * (Basis(Vector3.UP, app.v.sida if h == 1 else -app.v.sida) * Basis(Vector3.RIGHT, app.v.vinkel)).inverse()
	karna.prov_hand(h, hand.origin, hand.basis.get_rotation_quaternion(), app.origo.transform.basis.inverse() * w, avtryck, 0.0, true)
	var fri := lage * Vector3(m[14], m[15], m[16]) if hagel and not enhand else oga + Vector3(-.28, -.55, -.25) * Vector3(1 if h == 1 else -1, 1, 1)
	var fh: Transform3D = app.origo.transform.affine_inverse() * Transform3D(b, fri)
	karna.prov_hand(1 - h, fh.origin, fh.basis.get_rotation_quaternion(), Vector3.ZERO, 0.0, 0.0, true)


func _spelare() -> void:
	var m := Vector3.INF
	var id := -1
	if vill != "":
		for k in app.sk.alla:
			var s: Dictionary = app.sk.alla[k]
			if s.namn == vill and s.upp > .9 and s.mal > 0:
				var p: Vector3 = s.nod.global_transform.origin
				var f: Vector3 = (p - _skylt[1]) / BILD if _skylt[0] == k else Vector3.ZERO
				_skylt = [k, p]
				m = p + f * (BILD - FRAM + (p.distance_to(oga) / 235.0 if app.v.vapen != 0 else 0.0))
				id = k
	elif skjuter:
		var bast := 1e9
		var hagel: bool = app.v.vapen != 0
		for k in app.faglar.ute:
			var p: Vector3 = app.faglar.ute[k]
			var u = app.spelet.uppe.get(k)
			if u == null or u.traffad or u.klar or p.y < 1.0 or app.faglar.tillstand[k] == 0:
				continue
			if p.length() < bast:
				bast = p.length()
				var f: Vector3 = app.faglar.fart.get(k, Vector3.ZERO) / BILD
				m = p + f * (BILD - FRAM + (p.distance_to(oga) / 235.0 if hagel else 0.0)) # bilden är längre fram än skottet
				id = k
		if id < 0:
			var d := karna.duvor()
			for i in 8:
				if d[i * 14] > 0:
					var p := Vector3(d[i * 14 + 11], d[i * 14 + 12], d[i * 14 + 13])
					var n := 100000 + i
					if p.length() < bast and p.y > .4:
						bast = p.length()
						m = p
						id = n
						if _duvfart.has(i):
							m += (p - _duvfart[i]) / BILD * (BILD - FRAM + (p.distance_to(oga) / 235.0 if hagel else 0.0))
					_duvfart[i] = p
				else:
					_duvfart.erase(i)
	if id != _mal_id:
		_mal_id = id
		_mal_t = 0.0
		_fel = Vector3(_slump.randfn(0, traffsaker), _slump.randfn(0, traffsaker), 0)
	_mal_t += BILD
	_vila = maxf(0.0, _vila - BILD)
	if m != Vector3.INF:
		var k := 1.0 - exp(-BILD * 22.0)
		_sikte = _sikte.lerp(m, k if _mal_t < reaktion * .8 else 1.0)
	mal = _sikte
	var sprid := (_sikte - oga).length()
	hall(_sikte + Vector3(_fel.x, _fel.y, 0) * sprid)
	# avtryckaren: trycks in på 60 ms och släpps igen
	if _tryck_t >= 0.0:
		_tryck_t += BILD
		avtryck = clampf(_tryck_t / .06, 0, 1) if _tryck_t < .1 else maxf(0.0, 1.0 - (_tryck_t - .1) / .06)
		if _tryck_t > .2:
			_tryck_t = -1.0
			_vila = .22
			_fel = Vector3(_slump.randfn(0, traffsaker), _slump.randfn(0, traffsaker), 0)
	elif id >= 0 and _mal_t > reaktion and _vila <= 0.0 and app.vapen.oppet < .05 and (app.vapen.kvar > 0 or not app.spelet.igang() or app.meny.oppen()):
		_tryck_t = 0.0
		_skott += 1
	elif (skjuter or vill != "") and app.vapen.kvar == 0 and _vila <= 0.0 and (app.vapen.oppet < .05 or app.vapen.automat()) and app.vapen.ficka != 0:
		karna.vapen_knapp()
		_vila = 1.2
	elif skjuter and app.vapen.kvar < app.vapen.rymmer() and _vila <= 0.0 and app.vapen.oppet < .05 and app.spelet.fas == "laddar":
		karna.vapen_knapp()
		_vila = 1.2


var _fel := Vector3.ZERO
var _duvfart := {}
var _skylt := [-1, Vector3.ZERO]
var enhand := false # den andra handen hänger vid sidan i stället för att hålla i geväret
var _val := 0
var _valskott := 0


func steg(n := 1) -> void:
	for i in n:
		app.kamera.global_position = oga
		if (_sikte - oga).length() > .1:
			app.kamera.look_at(_sikte)
		_spelare()
		karna.prov_steg(BILD)
		app.bild(BILD)
		tid += BILD


func kor(sek: float, tills := Callable()) -> bool:
	var n := int(sek / BILD)
	for i in n:
		steg()
		if tills.is_valid() and tills.call():
			return true
		if i % 45 == 0:
			await get_tree().process_frame
	return not tills.is_valid()


func skjut_pa(namn: String, sek := 6.0) -> bool:
	vill = namn
	var fore: String = app.meny.sida
	var rest := {k = false}
	var f := func(n: String, _x, _y, _d):
		if n == namn:
			rest.k = true
	app.sk.traffad.connect(f)
	var s := _skott
	var ok: bool = await kor(sek, func(): return rest.k)
	app.sk.traffad.disconnect(f)
	vill = ""
	_val += 1
	_valskott += _skott - s
	await kor(.3)
	return ok


# --- hela spelet ------------------------------------------------------------------------------------------------------

func prov_spel(a: Dictionary) -> void:
	await prov_meny(a)
	await prov_klassiskt(a)
	await prov_duvor(a)
	await prov_fri(a)
	await prov_ovningar(a)


## Alla sidor och inställningar går att nå genom att skjuta på dem.
## Hela menyn med varje vapen, varannan gång i en hand. Varje skylt ska gå att välja med ett enda skott.
func prov_meny(a: Dictionary) -> void:
	for i in a.get("vapen", "0+1+2+3+4").split("+"):
		app.v.vapen = int(i)
		_val = 0
		_valskott = 0
		await _hela_menyn(int(i))
		kolla(_valskott == _val, "%s: ett skott räcker för varje skylt" % Meny.VAPEN[int(i)][0], "%d skott, %d val" % [_valskott, _val])
	enhand = false


func _hela_menyn(med: int) -> void:
	print("     med ", Meny.VAPEN[med][0])
	await kor(1.5)
	kolla(app.meny.sida == "huvud", "huvudmenyn visas", "%d skyltar" % app.sk.alla.size())
	await skjut_pa("vapen")
	await kor(1.2)
	for k in 5: # sist det som provas
		var i := (med + 1 + k) % 5
		enhand = not enhand
		var ok := await skjut_pa("vapen_%d" % i)
		kolla(ok and app.v.vapen == i and app.vapen.typ == i and app.vapen.syns, "vapnet " + Meny.VAPEN[i][0], "rymmer %d" % app.vapen.rymmer())
	kolla(await skjut_pa("huvud") and app.meny.sida == "huvud", "tillbaka från vapnen")
	await kor(1.2)
	for n in ["tva", "tva", "rum", "rum", "miljo"]:
		enhand = not enhand
		var fore = app.v[n]
		var ok := await skjut_pa(n)
		await kor(.6)
		kolla(ok and app.v[n] != fore, "skylten " + n, "%s -> %s" % [fore, app.v[n]])
	var v := 0
	while app._miljotrad and v < 600:
		await get_tree().process_frame
		v += 1
	await kor(1.0)
	kolla(app.miljo.nu == app.v.miljo, "ljuset byttes", app.miljo.nu)
	kolla(await skjut_pa("inst"), "inställningarna öppnas", app.meny.sida)
	await kor(1.2)
	for n in ["svarighet", "vanster", "vanster", "sittande", "sittande", "omladdning", "laser", "laser", "vibration", "ljud_vapen", "ljud_natur", "ljud_musik"]:
		enhand = not enhand
		var fore = app.v[n]
		var ok := await skjut_pa(n)
		kolla(ok and app.v[n] != fore, "inställningen " + n, "%s -> %s" % [fore, app.v[n]])
	app.v.svarighet = 1
	app.v.omladdning = 0
	app._varldsval()
	# greppvinkeln: håll fel och kalibrera
	await skjut_pa("kalibrera")
	await kor(1.0)
	kolla(app.meny.sida == "sikta", "kalibreringen öppnas")
	var m: Dictionary = app.meny._s.mal
	var mitt: Vector3 = m.nod.global_transform.origin
	for tva in ([true, false] if med > 0 else [false]):
		enhand = not tva
		for i in 30:
			app.kamera.global_position = oga
			hall(mitt + Vector3(.32, -.55, 0))
			karna.prov_steg(BILD)
			app.bild(BILD)
		app._knapp("ax_button")
		if tva:
			kolla(app.vapen.framhand and app.v.vinkel == 0.0 and app.v.sida == 0.0, "vinkeln rörs inte när geväret hålls i två händer")
	for i in 3: # samma grepp en gång till: nu ska siktlinjen gå genom tavlans mitt
		karna.prov_steg(BILD)
		app.bild(BILD)
	var l: Transform3D = app.vapen.lage
	var o: Vector3 = l * Vector3(0, app.vapen.matt(med)[0], 0)
	var bredvid := (mitt - o).cross(-l.basis.z).length()
	kolla(app.v.vinkel > .05 and app.v.sida > .03 and bredvid < .015, "kalibreringen ställer in vinkeln",
			"%.1f° upp, %.1f° vänster, siktet %.1f mm från mitten" % [rad_to_deg(app.v.vinkel), rad_to_deg(app.v.sida), bredvid * 1000])
	kolla(await skjut_pa("vinkel_noll") and app.v.vinkel == 0.0 and app.v.sida == 0.0, "vinkeln återställs")
	kolla(await skjut_pa("inst"), "klar med vinkeln", app.meny.sida)
	await kor(1.0)
	kolla(await skjut_pa("matt"), "mätvärdena öppnas", app.meny.sida)
	await kor(1.0)
	await skjut_pa("inst")
	await kor(1.0)
	kolla(await skjut_pa("huvud"), "tillbaka till huvudmenyn", app.meny.sida)
	await kor(1.2)
	await skjut_pa("topp")
	await kor(1.0)
	kolla(app.meny.sida == "topp", "topplistan öppnas")
	await skjut_pa("topp_byt")
	await kor(1.0)
	await skjut_pa("huvud")
	await kor(1.0)
	app.spar.skriv()
	var s := Spara.new()
	s.fil = "user://prov.json"
	s.ladda()
	kolla(s.v.miljo == app.v.miljo and s.v.vibration == app.v.vibration, "inställningarna sparas")


## Ingen text får sticka ut över skylten eller krocka med en annan.
func prov_texter(_a) -> void:
	var sidor := {huvud = {}, vapen = {}, inst = {}, topp = {}, traning = {}, paus = {}, sikta = {},
		mellan = {rubrik = "Runda 10 klar", rader = [["Träffar", "10 av 10"], ["Träffprocent", "100 %"], ["Poäng", "128 450"]], knapp = "Runda 11", liten = "krav: 10 av 10  ·  börjar om 12 s"},
		slut = {rubrik = "På topplistan!", bra = true, rader = [["Poäng", "128 450"], ["Runda", "11"], ["Träffprocent", "100 %"], ["Längsta svit", "104"]]}, namn = {plats = 5, poang = 128450}}
	for v in [[0, false, 0, 0, "gryning"], [3, true, 1, 2, "solnedgang"], [4, true, 2, 1, "host"]]:
		app.v.vapen = v[0]
		app.v.tva = v[1]
		app.v.rum = v[1]
		app.v.omladdning = v[2]
		app.v.svarighet = v[3]
		app.v.miljo = v[4]
		app.spar.v.topp.klassiskt = range(5).map(func(i): return {n = "WWÅ", p = 128450 - i, r = 11, t = 100})
		for s in sidor:
			app.meny.visa(s, sidor[s])
			await kor(1.6)
			_textkoll(s)
	app.v.vapen = 0
	app.v.tva = false
	app.v.rum = false
	app.v.omladdning = 0
	app.v.svarighet = 1
	app.v.miljo = app.miljo.nu
	app.spar.v.topp.erase("klassiskt")
	app.meny.stang()
	await kor(2.0)
	kolla(app.sk.alla.is_empty(), "alla skyltar försvinner", str(app.sk.alla.size()))
	app.meny.visa("huvud")
	app.meny.stang()
	await kor(1.0)
	kolla(app.sk.alla.is_empty(), "skyltar som fälls direkt försvinner", str(app.sk.alla.size()))


func _textkoll(sida: String) -> void:
	var daliga := []
	var n := 0
	for id in app.sk.alla:
		var s: Dictionary = app.sk.alla[id]
		if s.mal == 0.0:
			continue
		var rutor := []
		for k in s.texter:
			var l: Label3D = s.texter[k]
			if l.text == "":
				continue
			n += 1
			var br := Skyltar.bredd(l)
			var hj := l.font_size * l.pixel_size * .72
			var x: float = l.position.x - (br * .5 if l.horizontal_alignment == HORIZONTAL_ALIGNMENT_CENTER else (br if l.horizontal_alignment == HORIZONTAL_ALIGNMENT_RIGHT else 0.0))
			var r := Rect2(x, l.position.y - hj * .5, br, hj)
			if not Rect2(-s.b * .5 + .03, -s.h * .5 + .008, s.b - .06, s.h - .016).encloses(r):
				daliga.append("%s: \"%s\" når utanför %s" % [s.namn, l.text, r])
			for q in rutor:
				if r.grow_individual(.02, 0, .02, 0).intersects(q[0]):
					daliga.append("%s: \"%s\" krockar med \"%s\"" % [s.namn, l.text, q[1]])
			rutor.append([r, l.text])
	kolla(n > 0 and daliga.is_empty(), "texterna får plats: " + sida, "%d texter %s" % [n, "; ".join(daliga)])


func _spela_rundor(namn: String, rundor: int, langst: float) -> Dictionary:
	skjuter = true
	var t0 := tid
	var r := {rundor = 0, slapp = 0}
	var start_ms := Time.get_ticks_msec()
	while r.rundor < rundor and tid - t0 < langst:
		var ok: bool = await kor(150.0, func(): return app.meny.sida in ["mellan", "slut", "namn"])
		if not ok:
			print("       fastnade: läge %s, fas %s, t %.1f, kvar %d, öppet %.2f, hund %s, uppe %s, resultat %s" % [app.spelet.lage, app.spelet.fas, app.spelet.t, app.vapen.kvar, app.vapen.oppet, app.hund.scen, app.spelet.uppe, app.spelet.resultat])
			break
		r.rundor += 1
		print("       %s runda %d: %d av 10 (krav %d), %d poäng, %d %%, svit %d, %.0f s (%.0f s på datorn)" % [namn, app.spelet.runda, app.spelet.tagna, app.spelet.krav(), app.spelet.poang, app.spelet.procent(), app.spelet.langsta, tid - t0, (Time.get_ticks_msec() - start_ms) * .001])
		if app.meny.sida != "mellan":
			break
		if r.rundor < rundor:
			skjuter = false
			await kor(1.0)
			await skjut_pa("nasta")
			skjuter = true
	skjuter = false
	r.sida = app.meny.sida
	return r


func prov_klassiskt(_a) -> void:
	for s in [[0, false], [0, true], [1, false], [1, true], [2, true], [3, false], [4, true]]:
		var namn: String = Meny.VAPEN[s[0]][0].to_lower() + (", två änder" if s[1] else ", en and")
		app.v.vapen = s[0]
		app.v.tva = s[1]
		traffsaker = .0035
		app.huvudmeny()
		await kor(1.2)
		await skjut_pa("lage_klassiskt")
		var r := await _spela_rundor(namn, 2, 400)
		kolla(r.rundor == 2 and r.sida == "mellan", "klassiskt med %s: två rundor" % namn, str(r))
	await prov_mellan(_a)
	# paus mitt i
	app._knapp("by_button")
	app.meny.stang()
	app.spelet.starta("klassiskt")
	skjuter = false
	await kor(8.0)
	app._knapp("by_button")
	await kor(1.0)
	kolla(app.spelet.pausad and app.meny.sida == "paus", "paus", "%s" % [app.spelet.resultat])
	await skjut_pa("fortsatt")
	kolla(not app.spelet.pausad, "fortsätt")
	# paus medan en träffad and faller: den ska räknas
	traffsaker = .0
	skjuter = true
	await kor(60.0, func(): return app.spelet.tagna >= 1)
	skjuter = false
	app._knapp("by_button")
	await kor(1.0)
	kolla(app.meny.sida == "paus" and app.spelet.resultat.count(2) == app.spelet.tagna, "paus medan en träffad and faller", "%d träffar, %s" % [app.spelet.tagna, app.spelet.resultat])
	await skjut_pa("fortsatt")
	# en som skjuter snett: spelet tar slut och namnet skrivs in
	traffsaker = .002
	skjuter = true
	await kor(60.0, func(): return app.spelet.tagna >= 2)
	traffsaker = .10
	var r := await _spela_rundor("dålig", 9, 900)
	traffsaker = .002
	kolla(r.sida in ["slut", "namn"], "den som missar förlorar", str(r))
	if app.meny.sida == "namn":
		await kor(1.5)
		for b in ["Å", "Ä", "Ö"]:
			await skjut_pa("bokstav_" + b)
		await kor(1.0)
		kolla(app.meny.sida == "slut" and app.spar.lista("klassiskt2").size() == 1 and app.spar.lista("klassiskt2")[0].n == "ÅÄÖ", "initialerna sparas", str(app.spar.lista("klassiskt2")))
	await kor(1.0)
	await skjut_pa("huvud")
	await kor(1.0)
	kolla(app.meny.sida == "huvud", "tillbaka till menyn", app.meny.sida)


## Mellan rundorna: hunden får klappas hur länge som helst, men det krävs aldrig, och nästa runda kommer alltid.
func prov_mellan(_a) -> void:
	app.v.vapen = 1
	app.v.tva = true
	traffsaker = .0035
	for satt in ["vänta", "klappa", "knappen A", "knappen B", "skylten", "öppet vapen"]:
		app.huvudmeny()
		await kor(1.2)
		app.meny.stang()
		app.spelet.starta("klassiskt")
		var r := await _spela_rundor(satt, 1, 400)
		if r.sida != "mellan":
			kolla(false, "mellan rundorna: " + satt, "kom inte dit: %s" % r)
			continue
		var t0 := tid
		var ryckt := 0.0
		if satt == "knappen A":
			await kor(1.0)
			app._knapp("ax_button")
		elif satt == "knappen B":
			await kor(1.0)
			app._knapp("by_button")
		elif satt == "skylten":
			await skjut_pa("nasta")
		elif satt in ["klappa", "öppet vapen"]:
			while app.spelet.runda == 1 and tid - t0 < 30.0: # handen på huvudet hela tiden, vapnet mot marken
				app.kamera.global_position = oga
				hall(Vector3(.6, 0, -1.2))
				karna.prov_hand(0, app.origo.transform.affine_inverse() * (app.hund.huvud if satt == "klappa" else oga), Quaternion.IDENTITY, Vector3.ZERO, 0, 0, true)
				if satt == "öppet vapen" and tid - t0 > 1.0 and tid - t0 < 1.0 + BILD:
					karna.vapen_knapp()
				ryckt = maxf(ryckt, app.hund.klappad)
				karna.prov_steg(BILD)
				app.bild(BILD)
				tid += BILD
				if Engine.get_process_frames() % 2 == 0 or int(tid * 90) % 45 == 0:
					await get_tree().process_frame
			kolla(satt != "klappa" or ryckt > 2.0, "klappar mellan rundorna", "%.1f s" % ryckt)
		await kor(20.0, func(): return app.spelet.runda == 2)
		var tog := tid - t0
		var igang: bool = await kor(20.0, func(): return app.spelet.fas == "flyger")
		kolla(app.spelet.runda == 2 and igang and tog < 14.0 and not app.meny.oppen(), "runda 2 börjar: " + satt, "efter %.1f s" % tog)
	# två knapptryck samtidigt ska inte hoppa över en runda
	app.spelet.nasta()
	kolla(app.spelet.runda == 2, "ingen runda hoppas över")


## En apa vid kontrollerna: skjuter på vilken skylt som helst, pausar, laddar om och byter plats när som helst. Pausen ska alltid
## visa en sida, spelet får aldrig fastna, och inget skriptfel får uppstå (det ser prov_spel.py i loggen).
func prov_apa(a: Dictionary) -> void:
	var r := RandomNumberGenerator.new()
	r.seed = int(a.get("fro", "1"))
	var sedda := {}
	var spar_ := ""
	var sen := tid
	var fast := 0
	var pauser := 0
	var tomma := 0
	await kor(1.5)
	for n in int(a.get("steg", "250")):
		skjuter = false
		var nu := "%s %s %s %d %d %d" % [app.spelet.lage, app.spelet.fas, app.meny.sida, app.spelet.runda, app.spelet.ute_tot, app.spelet.poang]
		if nu != spar_ or app.meny.oppen():
			spar_ = nu
			sen = tid
		elif tid - sen > 60.0 and not app.spelet.lage.begins_with("ova_"):
			fast += 1
			print("       fastnade: ", nu, " t ", app.spelet.t, " uppe ", app.spelet.uppe, " hund ", app.hund.scen)
			app.huvudmeny()
			await kor(2.0)
		var vad: String = app.meny.sida if app.meny.oppen() else app.spelet.lage + "/" + app.spelet.fas
		sedda[vad] = sedda.get(vad, 0) + 1
		if app.meny.oppen():
			var val := []
			for k in app.sk.alla:
				var s: Dictionary = app.sk.alla[k]
				if s.mal > 0 and s.upp > .9:
					val.append(s.namn)
			if val.is_empty():
				await kor(1.0)
				tomma += 1
				if tomma > 6:
					fast += 1
					print("       tom sida: ", app.meny.sida)
					app.huvudmeny()
					tomma = 0
				continue
			tomma = 0
			await skjut_pa(val[r.randi() % val.size()], 4.0)
			continue
		traffsaker = [.0, .003, .05][r.randi() % 3]
		skjuter = r.randf() < .8
		await kor([r.randf_range(.02, .6), r.randf_range(.5, 5.0), r.randf_range(4.0, 14.0)][r.randi() % 3])
		skjuter = false
		var igang: bool = app.spelet.igang() and not app.meny.oppen() and app.spelet.fas not in ["mellan", "slut"]
		match r.randi() % 8:
			0, 1, 2:
				app._knapp("by_button")
				await kor(.4)
				pauser += 1
				if igang and not app.meny.oppen():
					fast += 1
					print("       ingen sida efter paus: ", nu)
			3, 4:
				app._knapp("ax_button")
			5: # systemmenyn
				app._pausa()
				await kor(.4)
			6:
				app.centrera()
	skjuter = false
	kolla(fast == 0, "apan kommer inte åt att låsa spelet", "%.0f minuter, %d pauser, %d olika lägen" % [tid / 60.0, pauser, sedda.size()])
	print("       ", sedda)


func prov_duvkoll(_a) -> void: # hur långt från duvan går pistolskotten?
	app.v.vapen = 0
	traffsaker = 0.0
	reaktion = .32
	app.skjutet.connect(func(nr, _t, o: Vector3, d: Vector3, ns: float, _u):
		var l := karna.duvor()
		for i in 8:
			if l[i * 14] > 0:
				var p := Vector3(l[i * 14 + 11], l[i * 14 + 12], l[i * 14 + 13])
				var s := (p - o).dot(d)
				print("       skott %d: duva %d hel %d på %.1f m, %.1f cm bredvid, världen %.1f ms efter skottet" % [nr, l[i * 14], l[i * 14 + 1], s, (o + d * s).distance_to(p) * 100, (karna.varld_ns() - ns) * 1e-6]))
	app.huvudmeny()
	await kor(1.2)
	await skjut_pa("lage_duvor")
	skjuter = true
	await kor(8.0)


func prov_duvor(_a) -> void:
	for vap in Meny.VAPEN.size():
		var namn: String = Meny.VAPEN[vap][0].to_lower()
		app.v.vapen = vap
		traffsaker = .003
		reaktion = .32
		app.huvudmeny()
		await kor(1.2)
		await skjut_pa("lage_duvor")
		var r := await _spela_rundor("duvor, " + namn, 2, 300)
		kolla(r.rundor == 2 and app.spelet.tagna >= 5, "lerduvor med " + namn, str(r))
	reaktion = .45


## I eget rum: när ingen skjuter flyger en del änder in genom öppningen, ett varv runt spelaren och ut igen.
func prov_rumsand(_a) -> void:
	app.v.rum = true
	app._rum()
	app.huvudmeny()
	await kor(1.2)
	await skjut_pa("lage_fri")
	var r := {inne = 0, forbi = 0, vagg = 0, nara = 99.0, z = {}, hall = []}
	await kor(150.0, func():
		for k in app.faglar.ute:
			var p: Vector3 = app.faglar.ute[k]
			var fore: float = r.z.get(k, p.z)
			if (p.z > Miljo.VAGG_Z) != (fore > Miljo.VAGG_Z):
				r.forbi += 1
				r.hall.append("(%.2f %.2f)" % [p.x, p.y - Miljo.GOLV_RUM])
				if absf(p.x) > 1.70 - .12 or p.y - Miljo.GOLV_RUM < .35 + .1 or p.y - Miljo.GOLV_RUM > 2.40 - .1:
					r.vagg += 1
			r.z[k] = p.z
			if p.z > Miljo.VAGG_Z:
				r.inne += 1
				r.nara = minf(r.nara, p.distance_to(oga))
		return false)
	kolla(r.forbi >= 2 and r.vagg == 0, "änder flyger in i rummet genom öppningen och ut igen", "%d passager, %d genom väggen, %.0f s inne, som närmast %.2f m från ögat, %s" % [r.forbi, r.vagg, r.inne * BILD, r.nara, " ".join(r.hall)])
	app.huvudmeny()
	app.v.rum = false
	app._rum()


func prov_fri(_a) -> void:
	for rum in [false, true]:
		app.v.vapen = 1
		app.v.rum = rum
		app._rum()
		app.huvudmeny()
		await kor(1.2)
		await skjut_pa("lage_fri")
		skjuter = true
		var inne := {n = 0}
		await kor(150.0, func():
			for k in app.faglar.ute:
				if app.faglar.ute[k].z > Miljo.VAGG_Z:
					inne.n += 1
			return false)
		skjuter = false
		var n := 0
		for x in app.spelet.fangst:
			n += app.spelet.fangst[x]
		kolla(n >= 3, "fri jakt%s: hunden hämtar" % (" i eget rum" if rum else ""), "%d hämtade, %s, hunden %s, änder inne i rummet %.1f s" % [n, app.spelet.fangst, app.hund.scen, inne.n * BILD])
		await kor(30.0, func(): return not app.spelet.uppe.is_empty())
		var ute: int = app.spelet.uppe.size()
		app._knapp("by_button")
		await kor(.5)
		kolla(ute > 0 and app.meny.sida == "paus", "paus i fri jakt med en and i luften")
		await skjut_pa("huvud")
		await kor(1.0)
	app.v.rum = false
	app._rum()
	# klappa hunden
	await kor(6.0)
	var fore: float = app.hund.klappad
	var h: Vector3 = app.hund.huvud
	for i in 120:
		app.kamera.global_position = oga
		hall(Vector3(0, 1.5, -20))
		karna.prov_hand(0, h, Quaternion.IDENTITY, Vector3.ZERO, 0, 0, true)
		karna.prov_steg(BILD)
		app.bild(BILD)
		h = app.hund.huvud
	kolla(app.hund.klappad > .8 and app.hund.gor == HundVy.G.KLAPPAS, "hunden går att klappa", "%.1f s, avstånd %.2f m, höjd %.2f m" % [app.hund.klappad, Vector2(h.x, h.z).length(), h.y])
	# skott mot hunden
	await kor(2.0)
	vill = ""
	for i in 40:
		app.kamera.global_position = oga
		avtryck = clampf(i / 6.0, 0, 1)
		hall(app.hund.plats + Vector3(0, .45, 0))
		karna.prov_steg(BILD)
		app.bild(BILD)
	kolla(app.hund._duck > 0, "hunden duckar för skott", "gör %d" % app.hund.gor)
	for n in ["skrock", "gasp", "hanskratt"]:
		kolla(not app.ljud.id.has(n), "inget skratt: " + n)
	avtryck = 0.0


func prov_ovningar(_a) -> void:
	for i in Meny.VAPEN.size():
		await _sikta_och_folj(i)
	app.v.vapen = 1
	await skjut_pa("ova_fram")
	skjuter = true
	traffsaker = .003
	await kor(40.0)
	skjuter = false
	kolla(app.spelet._maln >= 2, "framförhållning", "%d träffar" % app.spelet._maln)
	app._knapp("by_button")
	await kor(.5)


func _sikta_och_folj(vapen: int) -> void:
	app.huvudmeny()
	app.v.vapen = vapen
	var med: String = Meny.VAPEN[vapen][0]
	await kor(1.0)
	await skjut_pa("lage_traning")
	await kor(1.0)
	kolla(app.meny.sida == "traning", med + ": träningen öppnas")
	traffsaker = 0.0
	await skjut_pa("ova_sikta")
	await kor(1.5)
	for i in 3:
		var n: int = app.spelet._maln
		var s: float = app.spelet._malsum
		for j in 5:
			await skjut_pa("mal%d" % i, 4.0)
		var k: int = app.spelet._maln - n
		var avvik: float = (app.spelet._malsum - s) / maxi(1, k)
		kolla(k == 5 and avvik < .15, "%s: tavlan på %d m" % [med, [5, 15, 30][i]], "%d träffar, i snitt %.3f cm från mitten" % [k, avvik])
	app._knapp("by_button")
	await kor(1.0)
	await skjut_pa("ova_folj")
	await kor(1.5)
	var n0: int = app.spelet._maln
	for j in 6:
		await skjut_pa("rorlig", 4.0)
	var cm: float = app.spelet._malsum / maxi(1, app.spelet._maln)
	kolla(app.spelet._maln - n0 >= 5 and cm < (3.0 if vapen > 0 else .5), med + ": den rörliga tavlan", "%d träffar, i snitt %.1f cm från mitten" % [app.spelet._maln, cm])
	app._knapp("by_button")
	await kor(1.0)


# --- bilder -----------------------------------------------------------------------------------------------------------

var frilagd := false # ingen bakgrund


func _kamera(b: int, h: int, fov: float) -> void:
	if _vy == null:
		_vy = SubViewport.new()
		_vy.render_target_update_mode = SubViewport.UPDATE_DISABLED
		_vy.msaa_3d = Viewport.MSAA_4X
		add_child(_vy)
		_kam = Camera3D.new()
		_kam.near = .035
		_kam.far = 130
		_vy.add_child(_kam)
	_vy.size = Vector2i(b, h)
	app.genomskinlig(_vy, app.v.rum or frilagd)
	_kam.fov = fov
	_kam.current = true


func fota(namn: String, p: Vector3, mot: Vector3, fov := 70.0, b := 1280, h := 860) -> void:
	if _vr != null:
		await _fota_tva(namn, p, mot, fov)
		return
	_kamera(b, h, fov)
	_kam.look_at_from_position(p, mot, Vector3.UP if absf((mot - p).normalized().y) < .98 else Vector3.FORWARD)
	_vy.render_target_update_mode = SubViewport.UPDATE_ONCE
	await get_tree().process_frame
	await RenderingServer.frame_post_draw
	var im := _vy.get_texture().get_image()
	im.save_png("%s/%s.png" % [ut, namn])
	print("     %s: %d ritanrop, %d 000 trianglar" % [namn, _vy.get_render_info(Viewport.RENDER_INFO_TYPE_VISIBLE, Viewport.RENDER_INFO_DRAW_CALLS_IN_FRAME),
		_vy.get_render_info(Viewport.RENDER_INFO_TYPE_VISIBLE, Viewport.RENDER_INFO_PRIMITIVES_IN_FRAME) / 1000])


func _miljo(n: String) -> void:
	if app.miljo.nu != n:
		app.v.miljo = n
		app.miljo.satt(n, Miljo.las(n, true))
		app.sk.satt_ljus()


func prov_bilder(a: Dictionary) -> void:
	for n in a.bild.split("+"):
		var d: PackedStringArray = n.split("-")
		_miljo(d[0])
		if app.v.rum != ("rum" in d):
			app.v.rum = "rum" in d
			app._rum()
		oga = Vector3(0, 1.62 if not app.v.rum else 1.38, 0)
		if has_method("bild_" + d[1]):
			await call("bild_" + d[1], n, d)
		else:
			print("okänd bild ", d[1])


func bild_fram(n, _d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	app.hund.gom()
	await kor(1.0)
	for k in app.sk.alla.keys():
		app.sk.bort(app.sk.alla[k])
	karna.prov_hand(0, Vector3.ZERO, Quaternion.IDENTITY, Vector3.ZERO, 0, 0, false)
	karna.prov_hand(1, Vector3.ZERO, Quaternion.IDENTITY, Vector3.ZERO, 0, 0, false)
	karna.prov_steg(BILD)
	app.bild(BILD)
	await fota(n, oga, oga + Vector3(0, -.12, -1), 82)


func bild_runt(n, d) -> void:
	await bild_fram(n + "-0", d)
	for i in [1, 2, 3]:
		await fota("%s-%d" % [n, i], oga, oga + Vector3(0, -.15, -1).rotated(Vector3.UP, -i * PI / 2), 82)
	await fota(n + "-ner", oga, oga + Vector3(.1, -1.0, -.7), 82)


func bild_meny(n, d) -> void:
	app.v.vapen = _vapentyp(d)
	app.huvudmeny()
	if d.size() > 2 and d[2] not in ["rum", "sidan"]:
		app.meny.visa(d[2])
	await kor(3.2)
	if "greppa" in d or "klar" in d: # greppvinkeln med geväret i båda händerna, eller i en
		app.vapen.framhand = "greppa" in d
		app._kalibrera()
	if "sidan" in d: # vapnet vid sidan av skylten
		await fota(n, oga + Vector3(-.36, .10, .30), Vector3(.25, 1.30, -5.7), 58)
	else:
		await fota(n, oga, Vector3(0, 1.35, -5.7), 58)


## Anden till appens ikon, utan bakgrund. Vingarna slår, så det blir flera att välja på.
func bild_ikon(n, _d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	var id := karna.and_ny(0, Vector3(-5, -.45, -13), .1, 20, 1.0)
	await kor(1.5)
	frilagd = true
	for i in 8:
		await kor(.034)
		var p: Vector3 = app.faglar.ute[id]
		var f: Vector3 = app.faglar.fart.get(id, Vector3.RIGHT).normalized()
		var sida := f.cross(Vector3.UP).normalized()
		for x in [app.miljo, app.hund, app.vapen]:
			x.visible = false
		await fota("%s-%d" % [n, i], p + sida * 1.45 + f * 1.05 + Vector3(0, -.42, 0), p + Vector3(0, .02, 0), 44, 1024, 1024)
		for x in [app.miljo, app.hund, app.vapen]:
			x.visible = true
	frilagd = false
	karna.rensa(false)


func _vapentyp(d) -> int: # pistol, hagel, bock, sida eller auto i bildens namn
	for i in VapenVy.ANTAL:
		if VapenVy.SORT[i] in d:
			return i
	return 0


func bild_vapen(n, d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	app.v.vapen = _vapentyp(d)
	_sikte = Vector3(2.0, 5.0, -18)
	await kor(1.2)
	if "sikte" in d:
		await fota(n, oga, _sikte, 40)
	else:
		var l: Transform3D = app.vapen.lage
		var s := 1.0 if app.v.vapen != 0 else .62
		await fota(n, l * (Vector3(.42, .20, .10) * s), l * (Vector3(0, .02, -.16) * s), 48)


func bild_oppet(n, d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	app.v.vapen = _vapentyp(d)
	_sikte = Vector3(0, .4, -12)
	app.spelet.starta("ova_sikta")
	await kor(1.0)
	karna.vapen_fyll(0)
	karna.vapen_knapp()
	await kor(.27)
	var l: Transform3D = app.vapen.lage
	await fota(n, l * Vector3(.20, .24, .26), l * Vector3(0, .03, -.05), 50)
	app.spelet.avbryt()


func bild_skott(n, d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	app.v.vapen = _vapentyp(d)
	_sikte = Vector3(2.0, 5.0, -18)
	await kor(1.0)
	avtryck = 1.0
	for i in 3:
		hall(_sikte)
		karna.prov_steg(BILD)
		app.bild(BILD)
	avtryck = 0.0
	await fota(n, oga + Vector3(.28, .10, .10), _sikte, 62)


func bild_hund(n, d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	app.hund.gom()
	app.hund.hos_dig()
	await kor(7.0)
	var g := {sta = 0, sitt = 1, nosa = 2, stand = 3, undrar = 5, spanar = 6, bar = 7, klappas = 9, ligg = 11, buga = 12, vinka = 13}
	if d.size() > 2 and g.has(d[2]):
		app.hund.gor_("hos", [{tid = 60.0, gor = g[d[2]], blick = "du", glad = 1.0, gap = .4}])
		if d[2] == "bar":
			app.hund.bar = 0
			for i in FaglarVy.ARTER.size():
				if FaglarVy.ARTER[i] in d:
					app.hund.bar = i
		await kor(1.15)
	var p: Vector3 = app.hund.plats
	var h: Vector3 = app.hund.huvud
	if "helsida" in d or "helbak" in d or "helfram" in d or "helhoger" in d: # hela hunden, från hundens egen sida
		var l := Nat.lage(app.hund._w, 0)
		var ut_: Vector3 = l.basis * ({helsida = Vector3(1.0, .12, 0), helbak = Vector3(.55, .30, .9), helfram = Vector3(-.5, .16, -.95), helhoger = Vector3(.7, .16, -.8)}[d[3]] as Vector3)
		var mitt := p + Vector3(0, .37, 0)
		await fota(n, mitt + ut_.normalized() * 1.35, mitt, 48)
	elif "flank" in d: # nära pälsen på sidan
		var l := Nat.lage(app.hund._w, 0)
		var mitt := l * Vector3(.09, .36, .05)
		await fota(n, mitt + l.basis * Vector3(.42, .16, -.05), mitt, 50)
	elif "mun" in d or "oga" in d:
		var l := Nat.lage(app.hund._w, 0) * Transform3D(Basis(Vector3(karna.hund_ben()[12].x, karna.hund_ben()[13].x, karna.hund_ben()[14].x), Vector3(karna.hund_ben()[12].y, karna.hund_ben()[13].y, karna.hund_ben()[14].y),
				Vector3(karna.hund_ben()[12].z, karna.hund_ben()[13].z, karna.hund_ben()[14].z)), Vector3(karna.hund_ben()[12].w, karna.hund_ben()[13].w, karna.hund_ben()[14].w))
		var mitt := l * (Vector3(0, .565, -.455) if "mun" in d else Vector3(.028, .652, -.41))
		await fota(n, mitt + l.basis * (Vector3(.09, .07, -.20) if "mun" in d else Vector3(.10, .03, -.17)), mitt, 45)
	elif "ansikte" in d or "profil" in d: # rakt framifrån eller från sidan, i huvudets egen riktning
		var ben := karna.hund_ben()
		var l := Nat.lage(app.hund._w, 0)
		var fram := (l.basis * Vector3(ben[4 * 3].z, ben[4 * 3 + 1].z, ben[4 * 3 + 2].z)).normalized() * -1.0
		var sida := fram.cross(Vector3.UP).normalized()
		var mitt := h + fram * .05
		await fota(n, mitt + ((fram * .42 + sida * .06) if "ansikte" in d else (sida * .50 + fram * .10)), mitt, 40)
	elif "nara" in d:
		await fota(n, h + (oga - h).normalized() * .62 + Vector3(.08, 0, 0), h, 50)
	else:
		await fota(n, p + (Vector3(oga.x, .9, oga.z) - Vector3(p.x, 0, p.z)).normalized() * 1.5 + Vector3(.35, .25, 0), p + Vector3(0, .34, 0), 50)


## Skvätt i full fart, simmande, och när han skakar av sig vattnet: dag-lopp-spring, -simma, -skaka, -skall
func bild_lopp(n, d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	var h: HundVy = app.hund
	h.gom()
	var z := HundVy.VASSKANT - 3.4 if "simma" in d else -4.4
	h.stall(Vector3(3.2, 0, z), PI / 2)
	h.visible = true
	if "skaka" in d or "skall" in d:
		h.blot = 1.0 if "skaka" in d else 0.0
		h.stall(Vector3(.6, 0, -3.2), PI + .7)
		h.gor_("prov", [{tid = 9.0, gor = HundVy.G.SKAKA if "skaka" in d else HundVy.G.SKALL, blick = "du", glad = 1.0}])
		await kor(.55)
	else:
		h.gor_("prov", [{till = Vector3(-5.0, 0, z), fart = 5.5, gor = HundVy.G.STA, blick = "mal", glad = 1.0, gap = .5}])
		await kor(1.6 if "simma" in d else .8)
	var p: Vector3 = h.plats
	await fota(n, p + Vector3(-.75, .55, 1.25), p + Vector3(0, .32 if not "simma" in d else .42, 0), 50)


## En träffad and på nära håll, medan den faller: dag-fall
func bild_fall(n, d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	app.v.vapen = 1
	app.spelet.starta("klassiskt")
	skjuter = true
	traffsaker = 0.0
	await kor(20.0, func(): return app.spelet.tagna > 0)
	skjuter = false
	await kor(.22)
	var w := karna.faglar()
	var p := Vector3(0, 3, -14)
	for i in 12:
		if w[i * 18] > 0 and w[i * 18 + 2] >= 4:
			p = Nat.lage(w, i * 18 + 4).origin
	await fota(n, p + (oga - p).normalized() * 1.5 + Vector3(0, -.1, 0), p, 50)
	app.spelet.avbryt()


func bild_and(n, d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	var art := 0
	for i in FaglarVy.ARTER.size():
		if FaglarVy.ARTER[i] in d:
			art = i
	var id := karna.and_ny(art, Vector3(-3, -.45, -13), .1, 20, 1.0)
	await kor(1.9 + (.5 if "hog" in d else 0.0))
	var p: Vector3 = app.faglar.ute[id]
	var f: Vector3 = app.faglar.fart.get(id, Vector3.RIGHT).normalized()
	var sida := f.cross(Vector3.UP).normalized()
	await fota(n, p + sida * 1.15 + Vector3(0, -.25, 0) + f * .25, p, 48)
	karna.rensa(false)


func bild_spel(n, d) -> void:
	app.meny.stang()
	app.v.vapen = _vapentyp(d)
	app.v.tva = true
	app.spelet.starta("klassiskt")
	_sikte = Vector3(0, 2.5, -14)
	var tillsatt := func(): return app.spelet.fas == "flyger" and app.spelet.t > 1.5
	await kor(14.0, tillsatt)
	var p := Vector3(0, 3, -14)
	for k in app.faglar.ute:
		p = app.faglar.ute[k]
	if "traff" in d:
		skjuter = true
		traffsaker = 0.0
		await kor(6.0, func(): return app.spelet.tagna > 0)
		skjuter = false
		await kor(.14)
	await fota(n, oga + Vector3(-.06, .05, .12), p.lerp(Vector3(0, 1.2, -14), .55), 74)
	app.spelet.avbryt()


func bild_intro(n, _d) -> void:
	app.meny.stang()
	app.spelet.starta("klassiskt")
	await kor(3.1)
	await fota(n, oga, Vector3(app.hund.plats.x * .6, .9, -7), 62)
	app.spelet.avbryt()


func bild_fangst(n, _d) -> void:
	app.meny.stang()
	app.spelet.starta("klassiskt")
	skjuter = true
	traffsaker = 0.0
	await kor(30.0, func(): return app.hund.scen == "fangst" and app.hund.plats.z > -5.2)
	skjuter = false
	await kor(.35)
	await fota(n, oga, Vector3(app.hund.plats.x * .6, .1, -5), 40)
	app.spelet.avbryt()


func bild_duvor(n, _d) -> void:
	app.meny.stang()
	app.spelet.starta("duvor")
	skjuter = true
	traffsaker = 0.0
	await kor(14.0, func(): return app.spelet.tagna > 0)
	skjuter = false
	await kor(.05)
	await fota(n, oga + Vector3(0, .04, .1), _sikte, 66)
	app.spelet.avbryt()


func bild_ovning(n, _d) -> void:
	app.meny.stang()
	app.v.vapen = 0
	app.spelet.starta("ova_sikta")
	traffsaker = .004
	await kor(1.4)
	for i in 3:
		await skjut_pa("mal%d" % i, 3.0)
	await fota(n, oga, Vector3(.4, 1.4, -10), 52)
	app.spelet.avbryt()


## Hur många gånger varje bildpunkt ritas av växterna, i medeltal och där det är som tätast.
func bild_overlapp(_n, _d) -> void:
	app.spelet.avbryt()
	app.meny.stang()
	await kor(.5)
	for x in [app.hund, app.vapen, app.faglar]:
		x.visible = false
	for x in app.miljo.find_children("*", "MeshInstance3D", true, false):
		x.visible = false
	var kort: Array = app.miljo._kort
	var vaxter: Array = app.miljo.find_children("*", "MultiMeshInstance3D", true, false)
	for m: ShaderMaterial in kort:
		var c: String = m.shader.code.replace("#include \"", "#include \"res://shader/").replace("blend_mix", "blend_add")
		var s := Shader.new()
		s.code = c.left(c.find("void fragment()")) + "void fragment() {\n\tALBEDO = vec3(1.0);\n\tALPHA = 2.0 / 255.0;\n}\n"
		m.shader = s
	for niva in 4:
		app.miljo.kvalitet(niva)
		for q in [["fram", Vector3(0, 1.4, -10)], ["ner", Vector3(0, .2, -3)], ["vanster", Vector3(-9, 1.0, -7)], ["hoger", Vector3(9, 1.0, -7)]]:
			if niva > 0 and q[0] != "fram":
				continue
			var delar := []
			for k in kort.size() + 1: # sist alla tillsammans
				for x in vaxter:
					x.visible = x.material_override == kort[k] if k < kort.size() else x.material_override in kort
				await fota("overlapp-%s" % q[0], oga, q[1], 96, 420, 420)
				var im := _vy.get_texture().get_image()
				var sum := 0.0
				var mest := 0.0
				for y in range(0, 420, 3):
					for x in range(0, 420, 3):
						var c := im.get_pixel(x, y).r * 127.5
						sum += c
						mest = maxf(mest, c)
				delar.append("%.2f (%d)" % [sum / 19600.0, roundi(mest)])
			print("     nivå %d %s: lager i medeltal (som mest) per material %s" % [niva, q[0], ", ".join(delar)])


# --- båda ögonen ------------------------------------------------------------------------------------------------------

var _vr: MobileVRInterface
var _vrplats: XROrigin3D
var _lasare: SubViewport # visar bildens två lager bredvid varandra, så att de går att läsa


## Båda ögonen ritas i ett svep till en bild med två lager, precis som i headsetet. Datorns egen drivrutin kan inte det, men
## OpenGL ES genom ANGLE kan, och Godots enkla VR-läge för mobiler går samma väg genom ritmotorn som OpenXR. Bilderna är de
## samma som i de andra bildproven, men tas i spelets egen vy.
func prov_ogon(a: Dictionary) -> void:
	_vr = XRServer.find_interface("Native mobile") as MobileVRInterface
	kolla(_vr != null, "tvåögonläget finns")
	if _vr == null:
		return
	DisplayServer.window_set_size(Vector2i(1280, 640))
	_vr.eye_height = 0.0
	_vr.iod = 6.4
	_vr.oversample = 1.0
	kolla(_vr.initialize(), "tvåögonläget startar")
	XRServer.primary_interface = _vr
	_vrplats = XROrigin3D.new()
	add_child(_vrplats)
	_vrplats.current = true
	var k := XRCamera3D.new()
	k.near = .035
	k.far = 130
	_vrplats.add_child(k)
	k.make_current()
	get_viewport().use_xr = true
	_lasare = SubViewport.new()
	_lasare.size = Vector2i(1280, 640)
	_lasare.transparent_bg = true
	_lasare.render_target_update_mode = SubViewport.UPDATE_ALWAYS
	add_child(_lasare)
	var ruta := ColorRect.new()
	ruta.size = Vector2(1280, 640)
	var sk := Shader.new()
	sk.code = "shader_type canvas_item; render_mode blend_disabled; uniform sampler2DArray bild; void fragment() { COLOR = texture(bild, vec3(fract(UV.x * 2.0), UV.y, step(0.5, UV.x))); }"
	var m := ShaderMaterial.new()
	m.shader = sk
	ruta.material = m
	_lasare.add_child(ruta)
	await prov_bilder({bild = a.ogon})
	get_viewport().use_xr = false
	_vr.uninitialize()
	_vr = null


func _fota_tva(namn: String, p: Vector3, mot: Vector3, fov: float) -> void:
	_vr.display_to_lens = _vr.display_width * .25 / tan(deg_to_rad(fov) * .5)
	_vrplats.look_at_from_position(p, mot, Vector3.UP if absf((mot - p).normalized().y) < .98 else Vector3.FORWARD)
	app.genomskinlig(get_viewport(), app.v.rum or frilagd)
	_lasare.get_child(0).material.set_shader_parameter("bild", get_viewport().get_texture().get_rid())
	for i in 4:
		await RenderingServer.frame_post_draw
	var im := _lasare.get_texture().get_image()
	im.convert(Image.FORMAT_RGBA8)
	im.save_png("%s/ogon-%s.png" % [ut, namn])
	im.resize(128, 64, Image.INTERPOLATE_TRILINEAR)
	var ljus := [0.0, 0.0]
	var tackt := [0.0, 0.0]
	for y in 64:
		for x in 128:
			var c := im.get_pixel(x, y)
			ljus[x / 64] += c.get_luminance() / 4096
			tackt[x / 64] += c.a / 4096
	kolla(tackt[0] > .02 and absf(tackt[0] - tackt[1]) < .08 and absf(ljus[0] - ljus[1]) < .06, "%s: båda ögonen ritas" % namn,
			"ljus %.3f och %.3f, täckning %.2f och %.2f, %d ritanrop" % [ljus[0], ljus[1], tackt[0], tackt[1],
			get_viewport().get_render_info(Viewport.RENDER_INFO_TYPE_VISIBLE, Viewport.RENDER_INFO_DRAW_CALLS_IN_FRAME)])


# --- levande: processen ligger kvar och tar emot order i en fil -------------------------------------------------------

var app_: Array: # det som uttryck kan nå
	get:
		return [app, self, app.miljo, app.hund, app.vapen, app.meny, app.spelet, app.v]


func _shaders() -> void:
	for n in DirAccess.get_files_at("res://shader"):
		if n.ends_with(".gdshaderinc"):
			var i: ShaderInclude = load("res://shader/" + n)
			i.code = FileAccess.get_file_as_string("res://shader/" + n)
	for n in Nat._shader:
		var s: Shader = Nat._shader[n]
		s.code = FileAccess.get_file_as_string("res://shader/%s.gdshader" % n)


func prov_live(_a) -> void:
	var f := ut + "/order.txt"
	DirAccess.remove_absolute(f)
	_klar()
	while true:
		OS.low_processor_usage_mode = true
		await get_tree().create_timer(.15).timeout
		if not FileAccess.file_exists(f):
			continue
		OS.low_processor_usage_mode = false
		var rader := FileAccess.get_file_as_string(f).split("\n", false)
		DirAccess.remove_absolute(f)
		for r in rader:
			var d := r.strip_edges().split(" ", true, 1)
			var arg := d[1] if d.size() > 1 else ""
			match d[0]:
				"slut":
					_klar()
					return
				"shader":
					_shaders()
				"byt": # nya modeller och bilder, utan omstart: byt hund har
					var nya := Nat.las("res://data/modeller.dat")
					for namn in nya:
						if Nat.alla.has(namn) and namn.get_slice("_", 0) in ["hund", "and"]:
							Nat.fyll(Nat.alla[namn], nya[namn])
					for namn in arg.split(" ", false):
						app.bilder[namn].set_image(Bilder.las(namn))
				"bild":
					await prov_bilder({bild = arg})
				"kor":
					await kor(float(arg))
				"gor":
					var e := Expression.new()
					if e.parse(arg, ["app", "prov", "miljo", "hund", "vapen", "meny", "spelet", "v"]) != OK:
						print("fel i uttrycket: ", e.get_error_text())
					else:
						var svar = e.execute(app_, self)
						if svar != null:
							print("   ", arg, " = ", svar)
				_:
					if has_method("prov_" + d[0]):
						await call("prov_" + d[0], {})
		_klar()


func _klar() -> void:
	var k := FileAccess.open(ut + "/klar.txt", FileAccess.WRITE)
	k.store_string("klar")
	k.close()
