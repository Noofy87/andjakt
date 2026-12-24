class_name Skyltar
extends Node3D
## Målade träskyltar och tavlor som man skjuter på. De reser sig ur gräset, lyser upp när man siktar och får hål där man träffar.

signal traffad(namn: String, x: float, y: float, avstand: float)

const TJOCK := .036
const KRAM := Color(.93, .86, .68)
const DOV := Color(.78, .72, .56)
const GULD := Color(1.0, .74, .26)
const ROD := Color(.95, .32, .20)
const GRON := Vector3(.040, .115, .100)
const BRUN := Vector3(.160, .075, .035)
const NATT := Vector3(.040, .060, .105)

static var fet: Font
static var normal: Font
var karna: Jaktkarna
var ljud: Ljuden
var miljo: Miljo
var bilder: Dictionary
var alla := {} # id -> {namn, nod, mat, b, h, rund, upp, mal, vanta, puls, lyft, hal, texter, lage, kvar}
var _id := 100
var _slump := RandomNumberGenerator.new()
var _stolpmat: ShaderMaterial


func bygg(k: Jaktkarna, l: Ljuden, m: Miljo, b: Dictionary) -> void:
	karna = k
	ljud = l
	miljo = m
	bilder = b
	fet = b.fet
	normal = b.normal
	_stolpmat = Nat.material("tra", {farg = b.plank_farg, yta = b.plank_yta, skala = .62, nyans = Vector3(2.0, 1.85, 1.6), minst = .17})
	miljo.skugg_mat.append(_stolpmat)


## o: rund, farg, tackning, mal (prick till vänster), lutar (vrids mot spelaren), klickbar, vanta
func ny(namn: String, p: Vector3, b: float, h: float, o := {}) -> Dictionary:
	_id += 1
	var rund: bool = o.get("rund", false)
	var mat := Nat.material("skylt", {farg = bilder.plank_farg, ikoner = bilder.ikoner, matt = Vector3(b * .5, h * .5, .5) if rund else Vector3(b, h, TJOCK),
		rund = 1.0 if rund else 0.0, malad = o.get("farg", GRON), tackning = o.get("tackning", .88), slump = _slump.randf(), ring = miljo.ring_mat[0].get_shader_parameter("ring")})
	if o.get("mal", false):
		mat.set_shader_parameter("ringmal", Vector3(-b * .5 + h * .5, 0, h * .36))
	var nod := Node3D.new()
	add_child(nod)
	var nat := Nat.ny("tavla_rund" if rund else "skylt", mat, nod)
	nat.custom_aabb = AABB(Vector3(-b, -h, -.2), Vector3(b * 2, h * 2, .4))
	var till: Vector3 = o.get("mot", Vector3(0, p.y, .2))
	var r := Basis(Vector3.UP, atan2(till.x - p.x, till.z - p.z)) if o.get("lutar", true) else Basis.IDENTITY
	var s := {namn = namn, id = _id, nod = nod, mat = mat, b = b, h = h, rund = rund, upp = 0.0, fart = 0.0, mal = 1.0, vanta = o.get("vanta", 0.0), puls = 0.0, lyft = 0.0,
		hal = PackedVector4Array(), texter = {}, lage = Transform3D(r, p), klick = o.get("klickbar", true), kvar = -1.0, x = 0.0, y = 0.0, d = 0.0}
	alla[_id] = s
	nod.visible = false
	return s


func stolpar(s: Dictionary, dx: float, topp := .06) -> void:
	var l: Transform3D = s.lage
	for i in ([-1.0, 1.0] if dx > 0 else [0.0]):
		var p := l * Vector3(i * dx, 0, -.075)
		var n := Nat.ny("stolpe", _stolpmat, s.nod)
		var ner := Jaktkarna.markhojd(p.x, p.z) - .1
		var upp: float = p.y + s.h * .5 + topp
		n.position = Vector3(i * dx, ner - p.y, -.075)
		n.scale = Vector3(1, upp - ner, 1)


## h är bokstävernas höjd i meter.
func text(s: Dictionary, namn: String, t: String, p: Vector2, h: float, farg := KRAM, justering := HORIZONTAL_ALIGNMENT_CENTER, f: Font = null) -> Label3D:
	var l: Label3D = s.texter.get(namn)
	if l == null:
		l = etikett(h, farg, f)
		l.horizontal_alignment = justering
		l.position = Vector3(p.x, p.y, (TJOCK * .5 if not s.rund else .032) + .004)
		s.nod.add_child(l)
		s.texter[namn] = l
	if l.text != t:
		l.text = t
	l.modulate = farg
	return l


static func etikett(h: float, farg := KRAM, f: Font = null) -> Label3D:
	var l := Label3D.new()
	l.font = f if f else fet
	l.font_size = 72
	l.pixel_size = h / (72 * .72)
	l.outline_size = 0
	l.modulate = farg
	l.double_sided = false
	l.shaded = false
	l.texture_filter = BaseMaterial3D.TEXTURE_FILTER_LINEAR_WITH_MIPMAPS_ANISOTROPIC
	l.render_priority = 3
	l.outline_render_priority = 2
	l.vertical_alignment = VERTICAL_ALIGNMENT_CENTER
	return l


static func bredd(l: Label3D) -> float: # i meter
	return l.font.get_string_size(l.text, HORIZONTAL_ALIGNMENT_LEFT, -1, l.font_size).x * l.pixel_size


## Krymper texten om den är bredare än platsen.
static func rym(l: Label3D, plats: float, h: float) -> void:
	l.pixel_size = h / (72 * .72)
	l.pixel_size *= clampf(plats / maxf(bredd(l), .001), .5, 1.0)


## Fria texter i luften får en mörk kant så att de syns mot himlen.
static func kant(l: Label3D, st := 14) -> Label3D:
	l.outline_size = st
	l.outline_modulate = Color(.05, .05, .06, .85)
	return l


func ner(s: Dictionary) -> void: # fälls ner i gräset och försvinner
	s.mal = 0.0
	s.kvar = -1.0
	karna.tavla(s.id, s.nod.global_transform, s.rund, 0.0, 0.0, false)


func bort(s: Dictionary) -> void: # direkt
	karna.tavla(s.id, s.nod.global_transform, s.rund, 0.0, 0.0, false)
	alla.erase(s.id)
	s.nod.queue_free()


func tom() -> void:
	for id in alla.keys():
		if alla[id].mal > 0:
			ner(alla[id])


func traff(id: int, x: float, y: float, avst: float, hagel: bool) -> void:
	var s = alla.get(id)
	if s == null or s.mal == 0.0:
		return
	var h: PackedVector4Array = s.hal
	if hagel:
		for i in 5:
			var p := Vector2(x, y) + Vector2(_slump.randfn(0, .035), _slump.randfn(0, .035))
			h.append(Vector4(p.x, p.y, .0055, 0))
	else:
		h.append(Vector4(x, y, maxf(.009, avst * .0009), 0))
	while h.size() > 8:
		h.remove_at(0)
	s.hal = h
	var u := h.duplicate()
	u.resize(8)
	s.mat.set_shader_parameter("hal", u)
	s.mat.set_shader_parameter("hal_antal", h.size())
	s.puls = 1.0
	s.fart -= 2.2 # rycker till bakåt
	var p3: Vector3 = s.nod.global_transform * Vector3(x, y, .02)
	ljud.fran("tra", p3, 1.0, 3.0)
	karna.damm(p3 + s.lage.basis.z * .03, 5)
	if s.klick:
		if s.kvar < 0:
			s.kvar = .16
			s.x = x
			s.y = y
			s.d = avst
	else:
		traffad.emit(s.namn, x, y, avst)


func ikoner(s: Dictionary, l: PackedVector4Array) -> void:
	var u := l.duplicate()
	u.resize(24)
	s.mat.set_shader_parameter("ik", u)
	s.mat.set_shader_parameter("ik_antal", mini(24, l.size()))


## o och d: siktlinjen. d = noll när inget vapen syns.
func rita(dt: float, o: Vector3, d: Vector3) -> void:
	var narmast := -1
	var bast := 200.0
	if d != Vector3.ZERO:
		for id in alla:
			var s: Dictionary = alla[id]
			if not s.klick or s.upp < .8 or s.mal == 0.0:
				continue
			var t: Transform3D = s.nod.global_transform
			var n := t.basis.z.normalized()
			var nd := n.dot(d)
			if nd > -.05:
				continue
			var l := (t.origin - o).dot(n) / nd
			if l < 0 or l > bast:
				continue
			var k := t.affine_inverse() * (o + d * l)
			if (k.x * k.x + k.y * k.y <= s.b * s.b * .25) if s.rund else (absf(k.x) <= s.b * .5 and absf(k.y) <= s.h * .5):
				bast = l
				narmast = id
	for id in alla.keys():
		var s: Dictionary = alla[id]
		if s.mal == 0.0 and s.upp < .06: # nere, eller fälld innan den hann resa sig
			bort(s)
			continue
		if s.vanta > 0:
			s.vanta -= dt
			if s.vanta <= 0:
				ljud.fran("lucka", s.lage.origin, .22, 3.0)
			continue
		var stilla: bool = s.upp == s.mal and s.fart == 0.0
		if not stilla:
			var a: float = (s.mal - s.upp) * (190.0 if s.mal > 0 else 120.0) - s.fart * 17.0
			s.fart += a * dt
			s.upp += s.fart * dt
			if absf(s.upp - s.mal) < .002 and absf(s.fart) < .02:
				s.upp = s.mal
				s.fart = 0.0
		s.nod.visible = true
		var u: float = s.upp
		var fot: float = s.lage.origin.y - (Jaktkarna.markhojd(s.lage.origin.x, s.lage.origin.z) if not s.rund else s.lage.origin.y - .4)
		var vrid := Transform3D(Basis(Vector3.RIGHT, -(1.0 - u) * 1.45), Vector3.ZERO)
		s.nod.transform = s.lage * Transform3D(Basis.IDENTITY, Vector3(0, -fot, 0)) * vrid * Transform3D(Basis.IDENTITY, Vector3(0, fot, 0))
		if s.mal > 0.0:
			karna.tavla(id, s.nod.global_transform, s.rund, s.b * .5, s.h * .5, u > .7)
		var ly := 1.0 if id == narmast else 0.0
		if ly > .5 and s.lyft < .01:
			ljud.direkt("tick", .16)
		s.lyft = move_toward(s.lyft, ly, dt * 9.0)
		s.puls = maxf(0.0, s.puls - dt * 4.0)
		s.mat.set_shader_parameter("lyft", s.lyft)
		s.mat.set_shader_parameter("puls", s.puls)
		if s.kvar >= 0.0:
			s.kvar -= dt
			if s.kvar < 0.0:
				traffad.emit(s.namn, s.x, s.y, s.d)


func satt_ljus() -> void:
	for id in alla:
		alla[id].mat.set_shader_parameter("ring", miljo.ring_mat[0].get_shader_parameter("ring"))
