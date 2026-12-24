class_name Miljo
extends Node3D
## Våtmarken: himlen, skogen, vattnet, vassen, ängen och bryggan, i fyra ljus. I genomsikt öppnas en vägg mot den.

const NAMN := {gryning = "Gryning", dag = "Dag", solnedgang = "Solnedgång", host = "Höst"}
const ORDNING := ["gryning", "dag", "solnedgang", "host"]
const EGET := {
	gryning = {vind = .30, krus = .42, gras = Vector3(.70, .70, .30), torrt = .10, djup = Vector3(.034, .036, .026)},
	dag = {vind = .75, krus = .95, gras = Vector3(.24, .30, .17), torrt = .0, djup = Vector3(.028, .040, .028)},
	solnedgang = {vind = .45, krus = .60, gras = Vector3(.70, .66, .30), torrt = .12, djup = Vector3(.030, .034, .026)},
	host = {vind = .95, krus = 1.10, gras = Vector3(1.30, .86, .55), torrt = .85, djup = Vector3(.034, .036, .030)},
}
const VAGG_Z := -2.4
const GOLV_RUM := -.27
const VATTEN_Y := -.52
const RINGAR := [0.0, 4.6, 6.6, 9.5, 15.0, 1e9] # korten ritas ring för ring utifrån och in, så att hundens päls hamnar rätt emellan
const RINGPRIO := [-4, -6, -8, -10, -12]

var nu := ""
var i_rum := false
var data := {} # himlens ljus just nu, för det som räknas i skripten
var vindstyrka := .5
var tid := 0.0
var ring_mat: Array[ShaderMaterial] = [] # allt som ligger i dimman
var spegel_mat: Array[ShaderMaterial] = [] # allt som speglar omgivningen
var skugg_mat: Array[ShaderMaterial] = [] # allt som hunden kan kasta skugga på
var _himmel: ShaderMaterial
var _vatten: ShaderMaterial
var _kort: Array[ShaderMaterial] = []
var _mark: ShaderMaterial
var _tuva: ShaderMaterial
var _bara_varld: Array[Node3D] = [] # sådant som inte finns i genomsikt
var _bara_rum: Array[Node3D] = []
var _tuvor: Array[MultiMeshInstance3D] = []
var _spegelkort: Array[MultiMeshInstance3D] = []
var _namn: Array = []
var _kant := {} # växtbildernas ytterkanter i varje ljus
var _golvskugga: MeshInstance3D


func bygg(b: Dictionary) -> void:
	var v: Dictionary = JSON.parse_string(FileAccess.get_file_as_string("res://data/varld.txt"))
	_namn = v.namn
	for m in v.kant:
		var kant := PackedVector4Array()
		for k in v.kant[m]:
			kant.append(Vector4(k[0], k[1], k[2], k[3]))
			kant.append(Vector4(k[4], k[5], k[6], k[7]))
			kant.append(Vector4(k[8], k[9], 0, 0))
		_kant[m] = kant
	_himmel = Nat.material("himmel")
	Nat.ny("himmel", _himmel, self).custom_aabb = AABB(Vector3(-90, -20, -90), Vector3(180, 110, 180))
	_mark = Nat.material("mark", {gras = b.mark_gras, lera = b.mark_lera})
	Nat.ny("mark", _mark, self)
	_vatten = Nat.material("vatten", {vagor = b.vagor})
	Nat.ny("vatten", _vatten, self)
	var sten := Nat.material("sten", {farg = b.sten_farg})
	Nat.ny("stenar", sten, self)
	var golv := Nat.material("tra", {farg = b.golv_farg, yta = b.golv_yta, nyans = Vector3(1.35, 1.30, 1.22)})
	var plank := Nat.material("tra", {farg = b.plank_farg, yta = b.plank_yta, skala = .62})
	for n in [["golv", golv], ["brygga", plank], ["lada", plank]]:
		_bara_varld.append(Nat.ny(n[0], n[1], self))
	_tuva = Nat.material("tuva")
	for i in 3:
		_tuvor.append_array(Nat.planta("tuvor_%d" % i, "tuva_%d" % i, _tuva, self, 6))
	# växterna på kort: långt bort, stänk, nära (se render_priority)
	var spegel := Nat.material("vaxtspegel", {vagor = b.vagor}, -14)
	_kort = [spegel]
	_spegelkort = Nat.planta("vaxtspegel", "kort", spegel, self, 8)
	for i in RINGPRIO.size():
		var m := Nat.material("vaxt", {}, RINGPRIO[i])
		_kort.append(m)
		Nat.planta("vaxter", "kort", m, self, 8 if i > 1 else 6, RINGAR[i], RINGAR[i + 1])
	# genomsikt
	var karm := Nat.material("tra", {farg = b.plank_farg, yta = b.plank_yta, skala = .62, nyans = Vector3(2.0, 1.85, 1.62), minst = .2})
	for n in [["mask", Nat.material("mask", {}, 5)], ["karm", karm]]:
		var m := Nat.ny(n[0], n[1], self)
		m.position = Vector3(0, GOLV_RUM, VAGG_Z)
		_bara_rum.append(m)
	_bara_rum[0].custom_aabb = AABB(Vector3(-70, -40, -5), Vector3(140, 90, 80))
	var q := PlaneMesh.new()
	q.size = Vector2(3.2, 3.2)
	_golvskugga = MeshInstance3D.new()
	_golvskugga.mesh = q
	var gs := Nat.material("golvskugga", {}, 6)
	_golvskugga.material_override = gs
	add_child(_golvskugga)
	_bara_rum.append(_golvskugga)
	skugg_mat = [_mark, golv, plank, gs]
	ring_mat = [_mark, _vatten, sten]
	ring_mat.append_array(_kort)
	for n in _bara_rum:
		n.visible = false


# --- byta ljus --------------------------------------------------------------------------------------------------------

## I en egen tråd: allt som tar tid.
static func las(n: String, halvera: bool) -> Dictionary:
	var b := FileAccess.get_file_as_bytes("res://data/%s_ljus.dat" % n)
	var nj := b.decode_u32(0)
	var nz := b.decode_u32(4)
	var d: Dictionary = JSON.parse_string(b.slice(8, 8 + nj).get_string_from_utf8())
	var storlek := 0
	var w := 512
	var h := 256
	while true:
		storlek += w * h * 8
		if w == 1 and h == 1:
			break
		w = maxi(1, w >> 1)
		h = maxi(1, h >> 1)
	d.spegel_bild = Image.create_from_data(512, 256, true, Image.FORMAT_RGBAH, b.slice(8 + nj, 8 + nj + nz).decompress(storlek, FileAccess.COMPRESSION_DEFLATE))
	d.himmel_bild = Bilder.las(n + "_himmel", false, true, halvera)
	d.vaxt_bild = Bilder.las(n + "_vaxter", true, true)
	d.spegling_bild = Bilder.las(n + "_spegling", true, true)
	return d


func satt(n: String, d: Dictionary) -> void:
	nu = n
	data = d
	var e: Dictionary = EGET[n]
	var v3 := func(a) -> Vector3: return Vector3(a[0], a[1], a[2])
	_global("sol_rikt", v3.call(d.sol).normalized())
	_global("sol_farg", v3.call(d.solfarg))
	for i in 6:
		var h: Vector3 = v3.call(d.himmel[i])
		if i != 2 and i != 3: # det som står i motljus lyfts lite, som ögat gör
			h *= maxf(1.0, pow(.17 / maxf(h.dot(Vector3(.21, .72, .07)), .01), .75))
		_global("him_%d" % i, h)
	_global("dimman", Vector4(d.dimma, d.dis, d.dis_h, 1.0))
	var ring := PackedFloat32Array()
	for a in d.ring:
		ring.append_array([a[0], a[1], a[2], 1.0])
	var ri := Image.create_from_data(d.ring.size(), 1, false, Image.FORMAT_RGBAF, ring.to_byte_array())
	ri.convert(Image.FORMAT_RGBAH)
	var rt := ImageTexture.create_from_image(ri)
	for m in ring_mat:
		m.set_shader_parameter("ring", rt)
	_himmel.set_shader_parameter("bild", ImageTexture.create_from_image(d.himmel_bild))
	_vatten.set_shader_parameter("spegelbild", ImageTexture.create_from_image(d.spegling_bild))
	_vatten.set_shader_parameter("djup", e.djup)
	_vatten.set_shader_parameter("krusning", e.krus)
	var uv := PackedVector4Array()
	var matt := PackedVector4Array()
	for k in _namn:
		var r: Array = d.rutor[k]
		uv.append(Vector4(r[0], r[1], r[2], r[3]))
		matt.append(Vector4(r[4], r[5], r[6], r[7]))
	var at := ImageTexture.create_from_image(d.vaxt_bild)
	for m in _kort:
		m.set_shader_parameter("atlas", at)
		m.set_shader_parameter("ruta_uv", uv)
		m.set_shader_parameter("ruta_matt", matt)
		m.set_shader_parameter("kant", _kant[n])
	var sp := ImageTexture.create_from_image(d.spegel_bild)
	for m in spegel_mat:
		m.set_shader_parameter("spegel", sp)
	_mark.set_shader_parameter("grasfarg", e.gras)
	_tuva.set_shader_parameter("torrt", e.torrt)
	vindstyrka = e.vind
	for k in ["himmel_bild", "vaxt_bild", "spegling_bild", "spegel_bild"]: # ligger nu i grafikminnet
		d.erase(k)


static func _global(n: StringName, v) -> void:
	RenderingServer.global_shader_parameter_set(n, v)


func rum(pa: bool) -> void:
	i_rum = pa
	for n in _bara_varld:
		n.visible = not pa
	for n in _bara_rum:
		n.visible = pa
	_global("rummet", Vector4(1.0 if pa else 0.0, VAGG_Z, 1.70, GOLV_RUM))


## 0 = allt, högre = glesare. Det som ligger längst bort tas först.
func kvalitet(niva: int) -> void:
	niva = clampi(niva, 0, 3)
	var g: float = [0.0, .2, .35, .5][niva]
	_kort[-1].set_shader_parameter("glesning", g)
	_kort[0].set_shader_parameter("glesning", g)
	for l in _spegelkort:
		l.visible = niva < 3
	for l in _tuvor:
		l.multimesh.visible_instance_count = -1 if niva < 2 else int(l.multimesh.instance_count * (.75 if niva == 2 else .45))


func rita(dt: float, ringar: PackedVector4Array) -> void:
	tid += dt
	var by := .5 + .5 * sin(tid * .21) * sin(tid * .083 + 1.7)
	_global("vinden", Vector4(.94, .34, vindstyrka * (.65 + .6 * by), tid))
	var n := 0
	for r in ringar:
		if r.w > 0.0:
			n += 1
	_vatten.set_shader_parameter("ringar", ringar)
	_vatten.set_shader_parameter("ringar_antal", n)


## Vilken ritordning något genomskinligt ska ha på ett visst avstånd: efter växterna bakom, före växterna framför.
static func ordning(avstand: float) -> int:
	for i in RINGPRIO.size():
		if avstand < RINGAR[i + 1]:
			return RINGPRIO[i] + 1 if avstand > 3.2 else 6
	return RINGPRIO[-1] - 1


func byig() -> float:
	return vindstyrka * (.65 + .6 * (.5 + .5 * sin(tid * .21) * sin(tid * .083 + 1.7)))


## Hundens kropp som klot, för mjuka skuggor. Tom lista = ingen skugga.
func skuggor(klot: PackedVector4Array, mitt: Vector3) -> void:
	for m in skugg_mat:
		m.set_shader_parameter("klot_antal", klot.size())
		if not klot.is_empty():
			var k := klot.duplicate()
			k.resize(12)
			m.set_shader_parameter("klot", k)
			m.set_shader_parameter("klot_mitt", Vector4(mitt.x, mitt.y, mitt.z, 1.35))
	_tuva.set_shader_parameter("hund", Vector4(klot[0].x, 0, klot[0].z, 1.0) if klot.size() > 1 else Vector4.ZERO)
	_tuva.set_shader_parameter("hund2", Vector4(klot[1].x, 0, klot[1].z, 1.0) if klot.size() > 1 else Vector4.ZERO)
	if i_rum:
		_golvskugga.visible = klot.size() > 0 and mitt.z > VAGG_Z - .8
		_golvskugga.position = Vector3(mitt.x, GOLV_RUM + .004, maxf(mitt.z, VAGG_Z + 1.62))
