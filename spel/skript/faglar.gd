class_name FaglarVy
extends Node3D
## Änderna, lerduvorna och allt som yr: fjädrar, rök, stänk, hylsor och skärvor.

const ARTER := ["grasand", "grasand_hona", "kricka", "knipa", "guldand"]
const NAMN := ["Gräsand", "Gräsandshona", "Kricka", "Knipa", "Guldand"]
const UTSEENDE := [ # skimmer på huvudet och i vingspegeln (rakt på, från sidan), vingens undersida, ögat och pupillen
	{skimmer_a = Vector3(.04, .95, .38), skimmer_b = Vector3(.06, .42, .95), spegel_a = Vector3(.12, .20, 1.0), spegel_b = Vector3(.45, .14, .95)},
	{spegel_a = Vector3(.12, .20, 1.0), spegel_b = Vector3(.45, .14, .95)},
	{skimmer_a = Vector3(.04, .90, .42), skimmer_b = Vector3(.08, .45, .90), spegel_a = Vector3(.05, 1.0, .40), spegel_b = Vector3(.10, .55, .95),
		under_tack = Vector3(.46, .44, .42), under_penna = Vector3(.20, .18, .17)},
	{skimmer_a = Vector3(.05, .70, .38), skimmer_b = Vector3(.38, .14, .80), under_tack = Vector3(.060, .055, .052), under_penna = Vector3(.075, .068, .064),
		iris = Color(.72, .46, .02, .46)},
	{skimmer_a = Vector3(1.0, .66, .16), skimmer_b = Vector3(1.0, .34, .08), spegel_a = Vector3(1.0, .72, .22), spegel_b = Vector3(1.0, .36, .10),
		under_tack = Vector3(.78, .58, .24), under_penna = Vector3(.55, .36, .12)}]
const LANGT := 24.0
var karna: Jaktkarna
var _f := [] # {nod, mat, art, langt}
var _duvor: Array[MeshInstance3D] = []
var _dukt: Array[ImageTexture] = []
var _nara: MultiMeshInstance3D
var _bort: MultiMeshInstance3D
var _skarvor: MultiMeshInstance3D
var _hylsor: MultiMeshInstance3D
var ute := {} # id -> var fågeln är, för dem som flyger
var tillstand := {} # id -> läge
var fart := {} # id -> fart och riktning


func bygg(k: Jaktkarna, b: Dictionary, miljo: Miljo) -> void:
	karna = k
	for a in ARTER:
		_dukt.append(b["and_" + a])
	for i in 12:
		var m := Nat.material("and")
		miljo.ring_mat.append(m)
		var n := Nat.ny("and_grasand", m, self)
		n.custom_aabb = AABB(Vector3(-1, -1, -1), Vector3(2, 2, 2))
		n.visible = false
		_f.append({nod = n, mat = m, art = -1, langt = false})
	var dm := Nat.material("hard", {instans = 0.0, nyans = Vector3(1, 1, 1)})
	miljo.ring_mat.append(dm)
	for i in 8:
		_duvor.append(Nat.ny("lerduva", dm, self))
	var kort := QuadMesh.new()
	_nara = Nat.svarm(kort, Nat.material("partikel", {karta = b.partiklar}, 10), 320, self)
	_bort = Nat.svarm(kort, Nat.material("partikel", {karta = b.partiklar}, -11), 320, self)
	var hm := Nat.material("hard")
	miljo.ring_mat.append(hm)
	_skarvor = Nat.svarm(Nat.alla.skarva, hm, 96, self)
	_hylsor = Nat.svarm(Nat.alla.patron_hagel, hm, 96, self)


static func drakt(m: ShaderMaterial, art: int, dukt: ImageTexture) -> void:
	m.set_shader_parameter("drakt", dukt)
	for q in UTSEENDE[0]: # det som arten inte har själv är som hos gräsanden eller shaderns eget
		m.set_shader_parameter(q, UTSEENDE[0][q])
	for q in ["under_tack", "under_penna", "iris"]:
		m.set_shader_parameter(q, UTSEENDE[art].get(q))
	for q in UTSEENDE[art]:
		m.set_shader_parameter(q, UTSEENDE[art][q])


static func form(art: int, langt := false) -> ArrayMesh: # guldanden har gräsandens kropp
	return Nat.alla["and_" + ARTER[art if art < 4 else 0] + ("_langt" if langt else "")]


func dukt(art: int) -> ImageTexture:
	return _dukt[art]


func rita(oga: Vector3) -> void:
	var w := karna.faglar()
	var fore := ute
	ute = {}
	tillstand = {}
	for i in 12:
		var o := i * 18
		var f: Dictionary = _f[i]
		var pa := w[o] > 0 and w[o + 2] > 0
		f.nod.visible = pa
		if not pa:
			continue
		var art := int(w[o + 1])
		if art != f.art:
			f.art = art
			f.nod.mesh = form(art, f.langt)
			drakt(f.mat, art, _dukt[art])
		var t := Nat.lage(w, o + 4)
		var id := int(w[o])
		tillstand[id] = int(w[o + 2])
		if w[o + 2] < 4:
			ute[id] = t.origin
			if fore.has(id) and fore[id] != t.origin:
				fart[id] = t.origin - fore[id]
		else:
			fart.erase(id)
		var langt := t.origin.distance_to(oga) > (LANGT if not f.langt else LANGT - 2.0)
		if langt != f.langt:
			f.langt = langt
			f.nod.mesh = form(art, langt)
		f.nod.transform = t.scaled_local(Vector3.ONE * w[o + 16])
		var ben := karna.fagelben(i)
		f.mat.set_shader_parameter("ben", ben)
	var d := karna.duvor()
	for i in 8:
		_duvor[i].visible = d[i * 14] > 0
		if _duvor[i].visible:
			_duvor[i].transform = Nat.lage(d, i * 14 + 2)
	_fyll(_nara, 0, oga)
	_fyll(_bort, 2, oga)
	_harda(oga)


func _fyll(n: MultiMeshInstance3D, sort: int, oga: Vector3) -> void:
	var b := karna.partiklar(sort, oga)
	var a := karna.partiklar_antal()
	if a > 0:
		n.multimesh.buffer = b
	n.multimesh.visible_instance_count = a
	n.visible = a > 0


func _harda(oga: Vector3) -> void:
	var b := karna.partiklar(1, oga)
	var a := karna.partiklar_antal()
	if a == 0:
		_skarvor.visible = false
		_hylsor.visible = false
		return
	var s := PackedFloat32Array()
	var h := PackedFloat32Array()
	for i in a:
		if b[i * 20 + 16] > .5:
			h.append_array(b.slice(i * 20, i * 20 + 20))
		else:
			var p := b.slice(i * 20, i * 20 + 20)
			for j in [0, 1, 2, 4, 5, 6, 8, 9, 10]: # nätet är fyra centimeter långt, storleken anges i meter
				p[j] *= 24.0
			s.append_array(p)
	for q in [[_skarvor, s], [_hylsor, h]]:
		var n: int = q[1].size() / 20
		q[0].visible = n > 0
		q[0].multimesh.visible_instance_count = n
		if n > 0:
			q[1].resize(96 * 20)
			q[0].multimesh.buffer = q[1]
