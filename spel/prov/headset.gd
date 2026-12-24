extends Node
## Spelar den riktiga appen genom låtsasheadsetet (kod/prov/headset.cpp): siktar, trycker av, laddar om, pausar, byter rum
## och tar av headsetet. Allt går genom OpenXR, precis som i ett riktigt headset. Facit över skotten skriver headsetet själv.

const PORT := 47731
const RAMP := .088 # så lång tid tar det från att fingret börjar trycka tills skottet går

var app: Node3D
var udp := PacketPeerUDP.new()
var vad := "" # skylten som handen siktar på, eller "and"
var antal := 0
var fel := 0
var skott := 0
var _nyss := 0.0
var _pa_mal := 0.0
var _mal_id := -1
var _vila := 0.0
var _tyst := 0.0
var enhand := false # den andra handen hänger vid sidan i stället för att hålla i geväret


func _ready() -> void:
	udp.connect_to_host("127.0.0.1", PORT)
	if OS.get_environment("ANDJAKT_VAD") == "ogon": # börjar med de största bildbuffertarna, så att alla storlekar provas
		var s := Spara.new()
		s.ladda()
		s.satt("kvalitet", 0)
		s.skriv()
	app = load("res://start.tscn").instantiate()
	app.halv = true
	add_child(app)
	add_child(_sist())
	app.skjutet.connect(_skjutet)
	if not app.klar:
		await app.laddat
	if OS.get_environment("ANDJAKT_VAD") == "ogon":
		await _ogon()
	elif OS.get_environment("ANDJAKT_VAD") == "gevar":
		await _gevar()
	else:
		await _spela()
	print("\n%d prov, %d fel" % [antal, fel])
	_order("slut")


## Headsetet ritar båda ögonen i ett svep. Det kan inte datorns drivrutin, så där ritar motorn ett öga i taget, och då blir höger
## öga svart om det sista som ritades hade vanlig genomskinlighet (det händer även med en ensam kub i ett tomt projekt). En
## osynlig ruta av en annan sort, ritad allra sist, räcker för att båda ögonen ska gå att prova.
func _sist() -> MeshInstance3D:
	var m := StandardMaterial3D.new()
	m.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	m.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	m.blend_mode = BaseMaterial3D.BLEND_MODE_PREMULT_ALPHA
	m.albedo_color = Color(0, 0, 0, 0)
	m.no_depth_test = true
	m.render_priority = 127
	var q := MeshInstance3D.new()
	q.mesh = QuadMesh.new()
	q.mesh.size = Vector2(.001, .001)
	q.material_override = m
	q.custom_aabb = AABB(Vector3(-100, -100, -100), Vector3(200, 200, 200))
	return q


func _order(s: String) -> void:
	udp.put_packet((s + "\n").to_utf8_buffer())


func kolla(ok: bool, namn: String, extra := "") -> void:
	antal += 1
	if not ok:
		fel += 1
	print("%s %s  %s" % ["  ok " if ok else " FEL ", namn, extra])
	_order("logg %s %s" % ["ok" if ok else "FEL", namn])


func vanta(sek: float, tills := Callable()) -> bool:
	var t := 0.0
	while t < sek:
		await get_tree().process_frame
		t += minf(.1, get_process_delta_time())
		if tills.is_valid() and tills.call():
			return true
	return not tills.is_valid()


func _skjutet(nr: int, _typ: int, o: Vector3, d: Vector3, ns: float, upptackt: float) -> void:
	if vad == "and" and app.faglar.ute.has(_mal_id): # hur nära fågeln gick skottet, där den var just då?
		var efter: int = app.karna.varld_ns() - int(ns)
		var p: Vector3 = app.faglar.ute[_mal_id] - _fart.get(_mal_id, Vector3.ZERO) * (efter * 1e-9)
		print("SIKTE %d %.2f m fel på %.1f m håll, %.1f m/s, bilden %.0f ms senare, %d tagna innan" % [nr, (p - o - d * (p - o).dot(d)).length(), p.distance_to(o),
				_fart.get(_mal_id, Vector3.ZERO).length(), efter * 1e-6, app.spelet.tagna])
	var t: Transform3D = app.origo.transform.affine_inverse()
	o = t * o
	d = (t.basis * d).normalized()
	skott += 1
	print("SKOTT %d %d %.6f %.6f %.6f %.7f %.7f %.7f %d" % [nr, int(ns), o.x, o.y, o.z, d.x, d.y, d.z, int(upptackt)])


# --- handen -----------------------------------------------------------------------------------------------------------

## Var målet är när bilden som räknas nu visas, och hur fort det rör sig.
func _mal() -> Array:
	if vad == "and":
		var bast := 1e9
		var ut := []
		var forra := _mal_id
		_mal_id = -1
		for k in app.faglar.ute:
			var u = app.spelet.uppe.get(k)
			var p: Vector3 = app.faglar.ute[k]
			if u == null or u.traffad or u.klar or p.y < 1.0 or app.faglar.tillstand[k] == 0:
				continue
			var l := p.length() - (100.0 if k == forra else 0.0)
			if l < bast:
				bast = l
				_mal_id = k
				ut = [p, _fart.get(k, Vector3.ZERO)]
		if _mal_id != forra:
			_pa_mal = 0
		return ut
	if vad != "":
		for k in app.sk.alla:
			var s: Dictionary = app.sk.alla[k]
			if s.namn == vad and s.upp > .9 and s.mal > 0:
				return [s.nod.global_transform.origin, Vector3.ZERO]
	return []


var _forra := {}
var _fart := {}
var _forra_ns := 0


func _process(dt: float) -> void:
	if app == null or not app.klar:
		return
	var ns: int = app.karna.varld_ns()
	if ns != _forra_ns:
		var s := (ns - _forra_ns) * 1e-9
		for k in app.faglar.ute:
			var p: Vector3 = app.faglar.ute[k]
			if _forra.has(k) and s > 0 and s < .2:
				_fart[k] = _fart.get(k, (p - _forra[k]) / s).lerp((p - _forra[k]) / s, .5)
		_forra = app.faglar.ute.duplicate()
		_forra_ns = ns
	_nyss -= dt
	_vila -= dt
	var m := _mal()
	if m.is_empty():
		_pa_mal = 0
		return
	_pa_mal += dt
	if _vila <= 0 and app.vapen.kvar == 0 and app.vapen.oppet < .05 and app.spelet.igang() and not app.meny.oppen() and app.vapen.ficka != 0:
		_order("knapp 1 a")
		_vila = 1.5
	if _nyss <= 0 and _vila <= 0:
		_nyss = .05
		_sikta(m[0], m[1], ns, .05)
		if _pa_mal > .55 and app.vapen.oppet < .05 and (app.vapen.kvar > 0 or not app.spelet.igang() or app.meny.oppen()):
			_order("tryck 1 .10")
			_vila = .75


## Vapnet hålls så att ögat ser längs siktlinjen mot målet, och vrids i takt med det.
func _sikta(p: Vector3, v: Vector3, ns: int, bl: float) -> void:
	var hagel: bool = app.v.vapen != 0
	var m: PackedFloat32Array = app.vapen.matt(app.v.vapen)
	var oga: Vector3 = app.origo.transform * Vector3(0, 1.62, 0)
	var d := (p - oga).normalized()
	var b := Basis.looking_at(d, Vector3.UP)
	var h := oga + d * (.30 if hagel else .55) - b.y * m[0]
	for i in 3: # från siktet, inte från ögat
		d = (p - h - b.y * m[0]).normalized()
		b = Basis.looking_at(d, Vector3.UP)
	var r := p - h - b.y * m[0]
	var w := r.cross(v) / r.length_squared()
	var lage := Transform3D(b, h)
	_hand(1, lage, w, bl, ns)
	if hagel and not enhand: # främre handen håller i geväret och följer med det
		_order("fast 0 %.5f %.5f %.5f 0 0 0 1" % [m[14], m[15], m[16]])
	else:
		_order("fast -1")
		_hand(0, Transform3D(b, oga + Vector3(-.28, -.55, -.25)), Vector3.ZERO, .2, ns)
	_order("kram 0 %.1f" % (.8 if hagel and not enhand else 0.0))


func _hand(h: int, lage: Transform3D, w: Vector3, bl: float, ns: int) -> void:
	var o: Transform3D = app.origo.transform.affine_inverse()
	lage = o * lage
	w = o.basis * w
	var q := lage.basis.get_rotation_quaternion()
	_order("hand %d %.6f %.6f %.6f %.8f %.8f %.8f %.8f %.6f %.6f %.6f %.3f %d" % [h, lage.origin.x, lage.origin.y, lage.origin.z, q.x, q.y, q.z, q.w, w.x, w.y, w.z, bl, ns])


func skjut_pa(namn: String, sek := 7.0) -> bool:
	var rest := {k = false}
	var f := func(n: String, _x, _y, _d):
		if n == namn:
			rest.k = true
	app.sk.traffad.connect(f)
	vad = namn
	_pa_mal = 0
	var ok := await vanta(sek, func(): return rest.k)
	app.sk.traffad.disconnect(f)
	vad = ""
	await vanta(.5)
	return ok


func _bildtid() -> float: # hur långt fram bilden som räknas nu visas, ms
	return (app.karna.varld_ns() - app.karna.tid_ns()) * 1e-6


func knapp(h: int, namn: String) -> void:
	_order("knapp %d %s" % [h, namn])
	await vanta(.8)


# --- provet -----------------------------------------------------------------------------------------------------------

## Bara bilder av båda ögonen: varje detaljnivå, med och utan genomsikt.
func _ogon() -> void:
	await vanta(2.5)
	for rum in [false, true]:
		app.v.rum = rum
		app._rum()
		for n in app.NIVAER.size():
			app._nivaer(n)
			app._matt.hoppa = 1000000 # nivån ska inte ändras av sig själv
			await vanta(1.0)
			_order("foto niva%d%s" % [n, "-rum" if rum else ""])
			await vanta(.5)


## Hela menyn med varje gevär, i två händer och i en, med bilden lika långt fram i tiden som i ett riktigt headset. Varje skylt ska
## gå att välja med ett enda skott.
func _gevar() -> void:
	kolla(app.i_headset, "appen hittade headsetet")
	await vanta(2.0)
	for i in [1, 2, 3, 4]:
		await _valj("vapen", func(): return app.meny.sida == "vapen")
		await _valj("vapen_%d" % i, func(): return app.v.vapen == i)
		await _valj("huvud", func(): return app.meny.sida == "huvud")
		await _valj("inst", func(): return app.meny.sida == "inst")
		var fore: int = app.v.svarighet
		await _valj("svarighet", func(): return app.v.svarighet != fore)
		await _valj("huvud", func(): return app.meny.sida == "huvud")
		if i % 2:
			await _valj("lage_traning", func(): return app.meny.sida == "traning")
			await _valj("ova_sikta", func(): return app.spelet.lage == "ova_sikta")
			var n: int = app.spelet._maln
			await vanta(1.0)
			await _valj("mal0", func(): return app.spelet._maln == n + 1)
		else:
			await _valj("lage_fri", func(): return app.spelet.lage == "fri")
		await knapp(1, "b")
		if app.meny.sida == "paus":
			await _valj("fortsatt", func(): return not app.spelet.pausad)
			await knapp(1, "b")
		await _valj("huvud", func(): return app.meny.sida == "huvud")
		print("bilden visas %.0f ms fram, %.0f bilder/s" % [_bildtid(), Engine.get_frames_per_second()])
	await _valj("vapen", func(): return app.meny.sida == "vapen")
	await _valj("vapen_0", func(): return app.v.vapen == 0)


var _varannan := false


func _valj(namn: String, blev: Callable) -> void:
	_varannan = not _varannan
	enhand = _varannan
	var med: String = Meny.VAPEN[app.v.vapen][0]
	var fore := skott
	var ok := await skjut_pa(namn, 5.0)
	kolla(ok and skott - fore == 1 and blev.call(), "%s i %s: %s" % [med, "en hand" if enhand else "två händer", namn], "%d skott" % (skott - fore))
	if not ok: # så att resten går att prova ändå
		app.sk.traffad.emit(namn, 0.0, 0.0, 5.0)
		await vanta(.8)


func _spela() -> void:
	kolla(app.i_headset, "appen hittade headsetet")
	await vanta(2.5)
	var x: Dictionary = app.karna.xr_matt()
	kolla(x.hz > 200, "handtråden går", "%.0f gånger/s, vibration %d" % [x.hz, x.haptik])
	kolla(app.vapen.syns, "vapnet syns")
	_order("foto meny")
	kolla(await skjut_pa("inst"), "menyn går att skjuta på", app.meny.sida)
	await vanta(1.0)
	await skjut_pa("huvud")
	await vanta(1.0)
	# klassiskt med pistol, på Lätt: låtsashanden är inte lika snabb som en riktig på en långsam dator
	app.spar.satt("svarighet", 0)
	await skjut_pa("lage_klassiskt")
	# headsetets klocka hoppar en timme fram och rättas igen: världen ska hitta tillbaka, annars träffar inget skott i flykten
	var topp := {v = 0.0}
	_order("hopp 3600")
	await vanta(1.0, func():
		topp.v = maxf(topp.v, _bildtid())
		return false)
	kolla(topp.v > 3.5e6 and absf(_bildtid()) < 500.0, "klockan rättas efter ett hopp", "som mest %.0f s fel, sedan %.0f ms" % [topp.v * .001, _bildtid()])
	vad = "and"
	await vanta(180.0, func(): return app.spelet.tagna >= 3)
	kolla(app.spelet.tagna >= 3, "klassiskt: änder träffas i flykten", "%d tagna, %d %% träff" % [app.spelet.tagna, app.spelet.procent()])
	_order("foto spel")
	await vanta(.3)
	vad = ""
	# paus på tre sätt
	await knapp(1, "b")
	kolla(app.spelet.pausad, "B pausar")
	kolla(await skjut_pa("fortsatt") and not app.spelet.pausad, "fortsätt")
	await vanta(1.0)
	_order("meny")
	await vanta(2.0)
	kolla(app.spelet.pausad, "systemmenyn pausar")
	_order("av")
	await vanta(4.0)
	kolla(app.karna.xr_igang(), "headsetet av och på: handtråden går igen")
	kolla(await skjut_pa("huvud", 12.0) and app.meny.sida == "huvud", "spelet lever efter pausen", app.meny.sida)
	await vanta(1.0)
	# mellan rundorna: handen ligger kvar på hunden hela tiden, och nästa runda kommer ändå
	await skjut_pa("lage_klassiskt")
	await vanta(1.0)
	app.karna.rensa(false)
	app.spelet._efter.clear()
	app.spelet.uppe.clear()
	app.spelet.resultat.fill(2)
	app.spelet.tagna = 10
	app.spelet._runda_klar()
	var klappad := {v = 0.0}
	await vanta(45.0, func():
		var o: Vector3 = app.hund.huvud
		_order("fast -1")
		_hand(0, Transform3D(Basis.IDENTITY, o), Vector3.ZERO, .05, app.karna.varld_ns())
		_hand(1, Transform3D(Basis.looking_at(Vector3(.3, -1, -.5)), Vector3(.3, .8, -.3)), Vector3.ZERO, .05, app.karna.varld_ns())
		klappad.v = maxf(klappad.v, app.hund.klappad)
		return app.spelet.runda == 2)
	kolla(klappad.v > 2.0 and app.spelet.runda == 2, "klappa hunden mellan rundorna: nästa runda börjar", "klappad %.1f s" % klappad.v)
	vad = "and"
	await vanta(90.0, func(): return app.spelet.tagna >= 1)
	kolla(app.spelet.tagna >= 1, "runda 2 går att spela", "%d tagna" % app.spelet.tagna)
	vad = ""
	await knapp(1, "b")
	await skjut_pa("huvud")
	await vanta(1.0)
	# hagelgevär i fri jakt, hunden hämtar
	await skjut_pa("vapen")
	await vanta(1.0)
	_order("foto vapen")
	await skjut_pa("vapen_2")
	kolla(app.v.vapen == 2, "vapnet byts till bockbössan")
	await skjut_pa("huvud")
	await vanta(1.0)
	await skjut_pa("lage_fri")
	vad = "and"
	var hamtade := func():
		var n := 0
		for a in app.spelet.fangst:
			n += app.spelet.fangst[a]
		return n
	await vanta(70.0, func(): return hamtade.call() >= 1)
	kolla(hamtade.call() >= 1, "fri jakt med bockbössa: hunden hämtar", str(app.spelet.fangst))
	_order("foto fri")
	vad = ""
	await knapp(1, "b")
	await skjut_pa("huvud")
	await vanta(1.0)
	# det riktiga rummet
	await skjut_pa("rum")
	await vanta(3.0)
	kolla(app.v.rum and app.miljo.i_rum, "rummet visas")
	_order("foto rum")
	await vanta(.5)
	await skjut_pa("rum")
	await vanta(2.0)
	_order("omcentrera")
	await vanta(1.5)
	# träffpunkten genom hela kedjan
	await skjut_pa("vapen")
	await vanta(1.0)
	await skjut_pa("vapen_0")
	await skjut_pa("huvud")
	await vanta(1.0)
	await skjut_pa("lage_traning")
	await vanta(1.0)
	await skjut_pa("ova_sikta")
	await vanta(1.5)
	for i in 3:
		var n: int = app.spelet._maln
		var s: float = app.spelet._malsum
		for j in 3:
			await skjut_pa("mal%d" % i)
		var k: int = app.spelet._maln - n
		var cm: float = (app.spelet._malsum - s) / maxi(1, k)
		kolla(k == 3 and cm < 1.0, "träffpunkten på %d m" % [5, 15, 30][i], "%d träffar, i snitt %.2f cm från mitten" % [k, cm])
	await vanta(1.0)
