extends Node3D
## Vingslag: huvudprogrammet. Startar headsetet, laddar allt och för skott och händelser vidare till det som ska synas och räknas.

const HUND_OGON := Vector3(0, 1.4, 0)
# upplösning, hur mycket växtlighet, kantutjämning, skärpa i utkanten (0 = full)
const NIVAER := [[1.15, 0, 2, 2], [1.0, 0, 2, 2], [1.0, 1, 2, 3], [.90, 2, 1, 3], [.85, 3, 1, 3]]

var karna: Jaktkarna
var spar := Spara.new()
var v: Dictionary
var ljud: Ljuden
var miljo: Miljo
var vapen: VapenVy
var faglar: FaglarVy
var hund: HundVy
var sk: Skyltar
var meny: Meny
var spelet: Spelet
var i_headset := false
var klar := false
signal laddat
signal skjutet(nr: int, typ: int, o: Vector3, d: Vector3, tid_ns: float, upptackt_ns: float)

var prov := false # satt av proven: ingen egen ljudutgång, ingen egen kamera, provad klocka
var utan_ljud := false
var halv := false # halva himlen, för en vanlig dators grafikkort

var origo: XROrigin3D
var kamera: Camera3D
var hander: Array[XRController3D] = []
var bilder := {}
var _xr: OpenXRInterface
var _varld: Environment
var _trad: Thread
var _miljotrad: Thread
var _nasta_miljo := ""
var _laddtext: Label3D
var _laddtid := 0.0
var _bas := Transform3D.IDENTITY
var _centrera_om := -1.0
var _svart: MeshInstance3D
var _morker := 1.0
var _morkmal := 0.0
var _efter_morker := Callable()
var _reserv: AudioStreamGeneratorPlayback
var _reservspel: AudioStreamPlayer
var _hz := 90.0
var _vaka := 0.0
var _grans_prov := 0
var _niva := 1
var _maxniva := 0
var _lugnt := 0.0
var _skala := 1.0 # bildens storlek när headsetet startade: den blir aldrig större under spelet
var _fokus := false # headsetet sitter på och spelet är framme
var _matt := {bilder = 0, tid = 0.0, tapp = 0, tapp_nu = 0, varst = 0.0, fps = 0.0, hoppa = 200, summa = 0}
var _logg := 0.0
var _matt_om := 0.0
var _skottid := [] # väntan avtryckare -> ljud, de senaste skotten
var _vapenkey := []


func _ready() -> void:
	spar.ladda()
	v = spar.v
	v.starter += 1
	spar.satt("starter", v.starter)
	karna = Jaktkarna.new()
	Bilder.karna = karna
	Bilder.astc = OS.has_feature("android")
	_varld = Environment.new()
	_varld.background_mode = Environment.BG_COLOR
	_varld.background_color = Color.BLACK
	_varld.ambient_light_source = Environment.AMBIENT_SOURCE_DISABLED
	_varld.reflected_light_source = Environment.REFLECTION_SOURCE_DISABLED
	_varld.tonemap_mode = Environment.TONE_MAPPER_LINEAR
	var we := WorldEnvironment.new()
	we.environment = _varld
	add_child(we)
	origo = XROrigin3D.new()
	add_child(origo)
	kamera = XRCamera3D.new() if not prov else Camera3D.new()
	kamera.near = .035
	kamera.far = 130.0
	kamera.position = Vector3(0, 1.62, 0)
	origo.add_child(kamera)
	for n in [&"left_hand", &"right_hand"]:
		var c := XRController3D.new()
		c.tracker = n
		c.button_pressed.connect(_knapp)
		origo.add_child(c)
		hander.append(c)
	_svart = MeshInstance3D.new()
	_svart.mesh = QuadMesh.new()
	_svart.material_override = Nat.material("blunda", {}, 100)
	_svart.custom_aabb = AABB(Vector3(-100, -100, -100), Vector3(200, 200, 200))
	add_child(_svart)
	var f := Bilder.typsnitt("fet")
	bilder.fet = f
	bilder.normal = Bilder.typsnitt("normal")
	_laddtext = Skyltar.etikett(.16, Skyltar.KRAM, f)
	_laddtext.text = "Vingslag"
	_laddtext.position = Vector3(0, 1.5, -3.0)
	_laddtext.no_depth_test = true
	_laddtext.render_priority = 101
	add_child(_laddtext)
	ljud = Ljuden.new(karna)
	_starta_headset()
	_starta_ljud()
	_trad = Thread.new()
	_trad.start(_las)


# --- laddning ---------------------------------------------------------------------------------------------------------

const TEXTURER := ["mark_gras", "mark_lera", "golv_farg", "golv_yta", "plank_farg", "plank_yta", "sten_farg", "vagor", "hund", "har", "partiklar",
	"and_grasand", "and_grasand_hona", "and_kricka", "and_knipa", "and_guldand", "ikoner"]


func _las() -> void: # egen tråd
	if not utan_ljud:
		ljud.las()
	var ut := {nat = Nat.las("res://data/modeller.dat"), varld = Nat.las("res://data/varld.dat"), bild = {}}
	for n in TEXTURER:
		ut.bild[n] = Bilder.las(n, true, n not in ["vagor", "har"])
	ut.miljo = Miljo.las(v.miljo, halv)
	_last.call_deferred(ut)


func _last(d: Dictionary) -> void:
	_trad.wait_to_finish()
	_trad = null
	Nat.skapa(d.nat)
	Nat.skapa(d.varld)
	for n in d.bild:
		bilder[n] = ImageTexture.create_from_image(d.bild[n])
	bilder.merge(Bilder.vapenytor())
	miljo = Miljo.new()
	add_child(miljo)
	miljo.bygg(bilder)
	vapen = VapenVy.new()
	add_child(vapen)
	vapen.bygg(karna, bilder, miljo)
	faglar = FaglarVy.new()
	add_child(faglar)
	faglar.bygg(karna, bilder, miljo)
	hund = HundVy.new()
	add_child(hund)
	hund.bygg(karna, ljud, miljo, faglar, bilder)
	sk = Skyltar.new()
	add_child(sk)
	miljo.satt(v.miljo, d.miljo)
	sk.bygg(karna, ljud, miljo, bilder)
	meny = Meny.new(sk, spar)
	meny.vapen = vapen
	meny.valde.connect(_valde)
	spelet = Spelet.new()
	for q in [["karna", karna], ["ljud", ljud], ["sk", sk], ["hund", hund], ["miljo", miljo], ["spar", spar], ["vapen", vapen], ["faglar", faglar]]:
		spelet.set(q[0], q[1])
	add_child(spelet)
	spelet.bygg()
	spelet.sida.connect(func(vad: String, extra: Dictionary): meny.visa(vad, extra))
	_vapenljud()
	ljud.volymer(v)
	if ljud.klart:
		ljud.borja_natur()
		ljud.miljo(v.miljo)
	karna.xr_haptik(v.vibration)
	_rum()
	_satt_vapen()
	_nivaer(clampi(v.kvalitet, 0, 4) if v.kvalitet >= 0 else 1)
	klar = true
	_laddtext.visible = false
	_morkmal = 0.0
	huvudmeny()
	laddat.emit()


func _vapenljud() -> void:
	if not ljud.klart:
		return
	for t in VapenVy.ANTAL:
		var k := PackedInt32Array()
		for i in 3:
			k.append(ljud.id["%s_%d" % [VapenVy.SORT[t], i + 1]])
		karna.vapenljud(t, k, ljud.id[VapenVy.SORT[t] + "_eko"], [.90, 1.0, 1.0, 1.0, .95][t], [.34, .62, .56, .80, .52][t])


func _starta_ljud() -> void:
	if prov or karna.ljud_starta():
		return
	# Reserv: motorns eget ljud. Mer fördröjning, men det låter alltid.
	var g := AudioStreamGenerator.new()
	g.mix_rate = 48000
	g.buffer_length = .06
	_reservspel = AudioStreamPlayer.new()
	_reservspel.stream = g
	add_child(_reservspel)
	_reservspel.play()
	_reserv = _reservspel.get_stream_playback()


func _mata_reserv() -> void:
	if _reserv == null:
		return
	var n := _reserv.get_frames_available()
	var fyllt := int(48000 * .06) - n
	karna.satt_klocka(karna.ram_nu() - maxi(0, fyllt), karna.tid_ns() + int(AudioServer.get_output_latency() * 1e9))
	if n > 0:
		_reserv.push_buffer(karna.hamta_ljud(n))


# --- headsetet --------------------------------------------------------------------------------------------------------

func _starta_headset() -> void:
	_xr = XRServer.find_interface("OpenXR") as OpenXRInterface
	if prov or _xr == null or not _xr.is_initialized():
		return
	i_headset = true
	# Större bildbuffertar görs bara här, innan bilden är igång. Att byta dem mitt i spelet kan låsa bilden.
	_skala = NIVAER[clampi(v.kvalitet, 0, 4) if v.kvalitet >= 0 else 1][0]
	_xr.render_target_size_multiplier = _skala
	DisplayServer.window_set_vsync_mode(DisplayServer.VSYNC_DISABLED)
	get_viewport().use_xr = true
	_xr.session_begun.connect(_session_borjar)
	_xr.session_focussed.connect(func():
		_fokus = true
		karna.ljud_vaka()
		if _centrera_om < 0 and _bas == Transform3D.IDENTITY:
			_centrera_om = .8)
	_xr.session_visible.connect(func():
		_fokus = false
		spar.skriv()
		_pausa())
	_xr.session_stopping.connect(func():
		_fokus = false
		spar.skriv()
		_pausa())
	_xr.pose_recentered.connect(func(): _centrera_om = .25)


func _session_borjar() -> void:
	var bast := 0.0
	var mal := 120.0 if v.hz120 else 90.0
	for h in _xr.get_available_display_refresh_rates():
		if absf(h - mal) < absf(bast - mal):
			bast = h
	if bast > 0:
		_xr.display_refresh_rate = bast
		_hz = bast
	Engine.max_fps = 0
	if _xr.has_method("set_gpu_level"): # be om full fart, spelet är litet men bilden stor
		_xr.set_cpu_level(OpenXRInterface.PERF_SETTINGS_LEVEL_SUSTAINED_HIGH)
		_xr.set_gpu_level(OpenXRInterface.PERF_SETTINGS_LEVEL_SUSTAINED_HIGH)
	_blandning()


## Genomsikt: bakgrunden är genomskinlig så att det riktiga rummet syns. Annars täcker våtmarken allt.
func _blandning() -> void:
	var rum: bool = v.rum and klar
	if not rum:
		_spelgrans(true)
	_grans_prov = 5 if rum else 0
	genomskinlig(get_viewport(), rum)
	_varld.background_color = Color(0, 0, 0, 0 if rum else 1)
	if i_headset:
		var lagen := _xr.get_supported_environment_blend_modes()
		if rum and XRInterface.XR_ENV_BLEND_MODE_ALPHA_BLEND in lagen:
			_xr.environment_blend_mode = XRInterface.XR_ENV_BLEND_MODE_ALPHA_BLEND
		elif XRInterface.XR_ENV_BLEND_MODE_OPAQUE in lagen:
			_xr.environment_blend_mode = XRInterface.XR_ENV_BLEND_MODE_OPAQUE


## Motorns kantutjämning behåller den gamla bildens färgformat när genomskinligheten byts, och då kan bilden bli tom.
## Därför görs buffertarna om samtidigt.
static func genomskinlig(vy: Viewport, pa: bool) -> void:
	if vy.transparent_bg == pa:
		return
	vy.transparent_bg = pa
	var m := vy.msaa_3d
	vy.msaa_3d = Viewport.MSAA_DISABLED
	vy.msaa_3d = m


func _spelgrans(synlig: bool) -> void:
	if not i_headset or not Engine.has_singleton("OpenXRMetaBoundaryVisibilityExtension"):
		return
	var g: Object = Engine.get_singleton("OpenXRMetaBoundaryVisibilityExtension")
	if g.is_boundary_visibility_supported() and g.is_boundary_visible() != synlig:
		g.set_boundary_visible(synlig)


func centrera() -> void:
	var k := kamera.transform
	var f := -k.basis.z
	if absf(f.y) > .85: # tittar rakt ner eller upp
		f = k.basis.y * (-signf(f.y))
	_bas = Transform3D(Basis(Vector3.UP, atan2(-f.x, -f.z)), Vector3(k.origin.x, 0, k.origin.z))
	_satt_origo()


func _satt_origo() -> void:
	var h := Miljo.GOLV_RUM if v.rum else (.38 if v.sittande else 0.0)
	var p := Transform3D(Basis.IDENTITY, Vector3(0, h, 0)) * _bas.affine_inverse()
	origo.transform = p
	karna.vapen_rum(p)


func _rum() -> void:
	miljo.rum(v.rum)
	_satt_origo()
	_blandning()
	_varldsval()


func _varldsval() -> void:
	karna.varld_val(Spelet.TRAFFYTA[v.svarighet], 1 + v.svarighet, .50 if v.rum else .92, v.rum, Miljo.VAGG_Z)


func _satt_vapen() -> void:
	var fritt := not spelet.igang() or meny.oppen()
	var sakrad := _morkmal > .5
	var key := [v.vapen, v.vanster, v.vinkel, v.sida, v.tvahand, v.omladdning, fritt, sakrad]
	if key == _vapenkey:
		return
	_vapenkey = key
	vapen.visa(v.vapen, 0 if v.vanster else 1)
	vapen.laser = v.laser
	karna.vapen(v.vapen, 0 if v.vanster else 1, v.vinkel, v.sida, Vector3.ZERO, v.tvahand, v.omladdning, fritt, sakrad, 1.0)


# --- menyn ------------------------------------------------------------------------------------------------------------

func huvudmeny() -> void:
	spelet.avbryt()
	meny.visa("huvud")
	hund.vid_menyn()
	ljud.musik("meny")


func _pausa() -> void:
	if klar and spelet.igang() and not spelet.pausad and spelet.fas not in ["mellan", "slut"] and not meny.oppen():
		spelet.paus()


func _knapp(namn: String) -> void:
	if not klar:
		return
	match namn:
		"ax_button":
			if meny.sida == "sikta":
				_kalibrera()
			elif meny.sida == "mellan":
				_valde("nasta", null)
			else:
				karna.vapen_knapp()
		"by_button", "menu_button":
			ljud.direkt("backa", .5)
			if spelet.igang():
				if spelet.pausad:
					meny.stang()
					spelet.fortsatt()
				elif spelet.lage.begins_with("ova_"):
					huvudmeny()
					meny.visa("traning")
				elif meny.sida == "mellan":
					_valde("nasta", null)
				elif meny.sida == "slut":
					huvudmeny()
				elif not meny.oppen():
					_pausa()
			elif meny.sida != "huvud":
				meny.visa("huvud")


## Håll vapnet som det känns naturligt mot tavlan: skillnaden mot siktlinjen blir den nya vinkeln.
func _kalibrera() -> void:
	if not vapen.syns:
		return
	var m: Dictionary = meny._s.mal
	var mm := vapen.matt(v.vapen)
	var mitt: Vector3 = m.nod.global_transform.origin
	if vapen.framhand: # i två händer pekar geväret från den ena till den andra, och då betyder vinkeln ingenting
		ljud.direkt("backa", .5)
		meny.hjalp("Nu hålls geväret i två händer. Håll det bara i skjuthanden och tryck igen.", Skyltar.GULD)
		return
	var d := vapen.lage.affine_inverse() * mitt # tavlans mitt sedd från handen, som vapnet vrids kring
	var upp := atan2(d.y, Vector2(d.x, d.z).length()) - asin(mm[0] / d.length()) # siktlinjen ligger en bit över handen
	var sida := atan2(-d.x, -d.z)
	v.vinkel = clampf(v.vinkel + upp, -.9, .9)
	spar.satt("vinkel", v.vinkel)
	spar.satt("sida", clampf(v.sida + (sida if not v.vanster else -sida), -.4, .4))
	ljud.direkt("klar" if ljud.id.has("klar") else "valj", .5)
	karna.xr_vibrera(vapen.hand, 8, .8)
	var andrat := ("%+.1f° upp, %+.1f° i sidled" % [rad_to_deg(upp), rad_to_deg(-sida)]).replace(".", ",")
	meny.hjalp("Klart: %s. Tryck igen om det inte känns rätt." % andrat, Skyltar.GULD)


func _valde(vad: String, varde) -> void:
	match vad:
		"sida":
			if varde == "huvud" and (spelet.igang() or meny.sida in ["slut", "paus", "traning"]):
				huvudmeny()
			else:
				meny.visa(varde)
		"installning": _installning(varde)
		"matt":
			meny.matvarden(matvarden())
		"fortsatt":
			meny.stang()
			spelet.fortsatt()
		"om":
			var l := spelet.lage
			meny.stang()
			spelet.starta(l)
		"nasta":
			meny.stang()
			spelet.nasta()
		"namn":
			spelet.namnat(varde)
		_:
			if vad.begins_with("lage_") or vad.begins_with("ova_"):
				meny.stang()
				spelet.starta(vad.trim_prefix("lage_"))


func _installning(n: String) -> void:
	match n:
		"miljo": byt_miljo(v.miljo)
		"rum":
			blunda(func():
				_rum()
				hund.gom()
				hund.vid_menyn()
				meny.visa(meny.sida))
		"sittande": _satt_origo()
		"svarighet": _varldsval()
		"vibration":
			karna.xr_haptik(v.vibration)
			karna.xr_vibrera(vapen.hand, 0, 1.0)
		"ljud_vapen", "ljud_natur", "ljud_musik": ljud.volymer(v)
		"laser": vapen.laser = v.laser


func blunda(gor: Callable) -> void:
	_morkmal = 1.0
	_efter_morker = gor


func byt_miljo(n: String) -> void:
	_nasta_miljo = n
	if _miljotrad == null:
		_miljotrad = Thread.new()
		_miljotrad.start(func():
			var d := Miljo.las(n, halv)
			_miljo_last.call_deferred(n, d))


func _miljo_last(n: String, d: Dictionary) -> void:
	_miljotrad.wait_to_finish()
	_miljotrad = null
	if n != _nasta_miljo: # spelaren hann vidare
		byt_miljo(_nasta_miljo)
		return
	blunda(func():
		miljo.satt(n, d)
		sk.satt_ljus()
		ljud.miljo(n))


# --- varje bild -------------------------------------------------------------------------------------------------------

func _process(dt: float) -> void:
	if prov:
		return
	bild(dt)


func bild(dt: float) -> void:
	_mata_reserv()
	spar.rita(dt)
	_centrering(dt)
	_morka(dt)
	if not klar:
		_laddtid += dt
		_laddtext.modulate.a = .45 + .4 * sin(_laddtid * 2.2)
		return
	var oga := kamera.global_transform
	karna.lyssnare(oga)
	hund.oga = oga.origin
	_vaskan(oga)
	_satt_vapen()
	var w := karna.vapen_bild()
	vapen.rita(dt, w)
	hund.hander[0] = vapen.fri.origin if vapen.fri_syns else Vector3(9, 9, 9)
	hund.hander[1] = vapen.lage.origin if vapen.syns else Vector3(9, 9, 9)
	_skott()
	_vapenhandelser()
	karna.steg(dt)
	var e := karna.handelser()
	for i in range(0, e.size(), 13):
		spelet.handelse(int(e[i]), int(e[i + 1]), int(e[i + 2]), int(e[i + 3]), e[i + 4], e[i + 5], e[i + 6], Vector3(e[i + 7], e[i + 8], e[i + 9]), Vector3(e[i + 10], e[i + 11], e[i + 12]))
	var st := karna.studsar()
	if st > 0:
		ljud.fran("hylsa" if v.vapen == VapenVy.PISTOL else "plasthylsa", karna.studs(), .5, .8, 1.0, Ljuden.B.VAPEN, Ljuden.RUM)
	faglar.rita(oga.origin)
	spelet.rita(dt)
	_mellan(dt)
	hund.rita(dt)
	if vapen.syns:
		var m := vapen.matt(v.vapen)
		sk.rita(dt, vapen.lage * Vector3(0, m[0], m[2]), -vapen.lage.basis.z)
	else:
		sk.rita(dt, Vector3.ZERO, Vector3.ZERO)
	miljo.rita(dt, karna.ringar())
	_vaka += dt
	if _vaka > 1.0:
		_vaka = 0
		ljud.vind(clampf(miljo.byig(), 0, 1), Vector3(-4.0, .8, -10.0))
		if _reserv == null and not prov:
			karna.ljud_vaka()
		if _grans_prov > 0:
			_grans_prov -= 1
			_spelgrans(false)
	if meny.sida == "matt":
		_matt_om -= dt
		if _matt_om <= 0:
			_matt_om = .5
			meny.uppdatera_matvarden(matvarden())
	_mat(dt)


## Nästa runda börjar av sig själv, så att man aldrig blir stående. Den som vill kan skjuta på skylten eller trycka på en knapp.
func _mellan(dt: float) -> void:
	if spelet.nasta_om < 0 or meny.sida != "mellan" or (i_headset and not _fokus):
		return
	spelet.nasta_om -= dt
	if spelet.nasta_om <= 0:
		_valde("nasta", null)
	else:
		meny.rakna(spelet.vantetext())


func _centrering(dt: float) -> void:
	if _centrera_om > 0:
		_centrera_om -= dt
		if _centrera_om <= 0:
			centrera()


func _morka(dt: float) -> void:
	if not klar:
		_morker = 1.0
	else:
		_morker = move_toward(_morker, _morkmal, dt * 5.5)
		if _morker >= 1.0 and _efter_morker.is_valid():
			var g := _efter_morker
			_efter_morker = Callable()
			g.call()
			_morkmal = 0.0
			_matt.hoppa = 60
	_svart.visible = _morker > .001
	_svart.material_override.set_shader_parameter("morker", _morker)


func _vaskan(oga: Transform3D) -> void: # patronväskan sitter vid höften på den fria handens sida
	var f := -oga.basis.z
	f.y = 0
	f = f.normalized() if f.length() > .2 else Vector3.FORWARD
	var hoger := f.cross(Vector3.UP)
	var sida := -1.0 if not v.vanster else 1.0
	karna.vapen_vaska(oga.origin + Vector3(0, -.50 if v.sittande else -.66, 0) + hoger * sida * .20 + f * .06, .21)


func _skott() -> void:
	var s := karna.skott()
	for i in range(0, s.size(), 15):
		var typ := int(s[i + 1])
		var o := Vector3(s[i + 3], s[i + 4], s[i + 5])
		var d := Vector3(s[i + 6], s[i + 7], s[i + 8])
		vapen.skott(Vector3(s[i + 9], s[i + 10], s[i + 11]), typ)
		spelet.skott(int(s[i]), typ, o, d)
		skjutet.emit(int(s[i]), typ, o, d, s[i + 13], s[i + 14])


func _vapenhandelser() -> void:
	var e := karna.vapen_handelser()
	for i in range(0, e.size(), 8):
		var p := Vector3(e[i + 2], e[i + 3], e[i + 4])
		var n: String = ["tomklick", "oppna", "", "patron", "slutstycke" if vapen.automat() else "stang", "", "grepp", "patron", "patron"][int(e[i])]
		if n != "":
			ljud.fran(n, p, [.8, 1.0, 0.0, .8, 1.0, 0.0, .5, .5, .35][int(e[i])], .5, [1.22, .94, 1.06, .84, 1.0][v.vapen], Ljuden.B.VAPEN, Ljuden.RUM)


# --- bildfrekvensen ---------------------------------------------------------------------------------------------------

func _nivaer(n: int) -> void:
	_niva = clampi(n, 0, NIVAER.size() - 1)
	var q: Array = NIVAER[_niva]
	miljo.kvalitet(q[1])
	get_viewport().msaa_3d = q[2] as Viewport.MSAA
	if i_headset:
		var sk_ := minf(q[0], _skala) # mindre går bra när som helst: samma buffertar, men bara en del av dem används
		if not is_equal_approx(_xr.render_target_size_multiplier, sk_):
			_xr.render_target_size_multiplier = sk_
		_xr.foveation_level = q[3]
	_matt.hoppa = 90
	_lugnt = 0


## Tappas bilder sänks detaljerna, först längst bort. Uppåt byts det aldrig under spelet: har allt gått bra en längre stund prövas
## en skarpare bild nästa gång spelet startas.
func _vakt(dt: float) -> void:
	if not i_headset:
		return
	if _matt.tapp_nu >= 7:
		_matt.tapp_nu = 0
		if _niva < NIVAER.size() - 1:
			_maxniva = _niva + 1
			_nivaer(_niva + 1)
			spar.satt("kvalitet", _niva)
		return
	_lugnt += dt
	if _lugnt > 90.0:
		var nasta := maxi(_niva - 1, _maxniva)
		if v.kvalitet != nasta:
			spar.satt("kvalitet", nasta)


func _mat(dt: float) -> void:
	_matt.bilder += 1
	_matt.tid += dt
	if _matt.hoppa > 0:
		_matt.hoppa -= 1
	else:
		_matt.summa += 1
		_matt.varst = maxf(_matt.varst, dt)
		if dt > 1.5 / _hz:
			_matt.tapp += 1
			_matt.tapp_nu += 1
			_lugnt = minf(_lugnt, 5.0)
	if _matt.tid >= 1.0:
		_matt.fps = _matt.bilder / _matt.tid
		_matt.bilder = 0
		_matt.tid = 0.0
		_vakt(1.0)
		_matt.tapp_nu = maxi(0, _matt.tapp_nu - 1)
	_logg += dt
	if _logg > 10.0 and i_headset:
		_logg = 0
		var l := karna.ljud_status()
		var x := karna.xr_matt()
		print("VINGSLAG bilder/s=%.1f tappade=%d av %d längst=%.1fms nivå=%d ljud=%.1fms skott->ljud=%.1fms (%d skott) upptäckt=%.1fms avbrott=%d handtråd=%.0fHz ritanrop=%d" % [
			_matt.fps, _matt.tapp, _matt.summa, _matt.varst * 1000, _niva, l.ms, l.skott_ms, l.skott, l.upptackt_ms, l.avbrott, x.hz,
			RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME)])


func matvarden() -> Array:
	var l := karna.ljud_status()
	var x := karna.xr_matt()
	return [
		["Bilder per sekund", "%.1f av %d" % [_matt.fps, roundi(_hz)]],
		["Tappade bilder", "%d av %d" % [_matt.tapp, _matt.summa]],
		["Längsta bilden", "%.1f ms" % (_matt.varst * 1000)],
		["Från avtryckare till ljud", "%.1f ms (snitt av %d skott)" % [l.skott_ms, l.skott] if l.skott > 0 else "skjut några skott"],
		["Därav ljudutgången", ("%.1f ms, %s" % [l.ms, "exklusiv" if l.exklusiv else "delad"]) if l.igang else "reservljud"],
		["Avbrott i ljudet", "%d" % l.avbrott],
		["Handkontrollen läses", "%d gånger/s" % roundi(x.hz)],
		["Vibration", ["ingen", "enkel", "parametrisk", "vågform, %d Hz" % roundi(x.haptik_hz)][clampi(x.haptik, 0, 3)]],
		["Bildens detaljnivå", "%d av %d" % [NIVAER.size() - _niva, NIVAER.size()]],
		["Bilden", "%d delar, %d 000 trianglar" % [RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME),
			RenderingServer.get_rendering_info(RenderingServer.RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME) / 1000]],
	]


func _notification(vad: int) -> void:
	match vad:
		NOTIFICATION_APPLICATION_PAUSED, NOTIFICATION_WM_CLOSE_REQUEST, NOTIFICATION_WM_GO_BACK_REQUEST:
			spar.skriv()
			if klar:
				_pausa()
		NOTIFICATION_APPLICATION_RESUMED:
			if karna and not prov and _reserv == null:
				karna.ljud_vaka()


func _exit_tree() -> void:
	for tr in [_trad, _miljotrad]:
		if tr and tr.is_started():
			tr.wait_to_finish()
	if ljud:
		ljud.sluta()
	if karna:
		karna.ljud_stoppa()
