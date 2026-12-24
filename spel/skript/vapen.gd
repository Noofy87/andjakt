class_name VapenVy
extends Node3D
## Ritar vapnen, händerna, patronerna och lasersiktet precis där kärnan räknar med att de är.

enum { PISTOL, DRILLING, BOCK, SIDA, AUTO, ANTAL }
const SORT := ["pistol", "hagel", "bock", "sida", "auto"] # så börjar nätens och ljudens namn
const LANGD := [.034, .058, .058, .058, .058] # patronens längd: så långt den sticker ut innan den är isatt
const BLIXT := [.055, .11, .11, .12, .09]
const SLAG := .054 # så långt bakåt halvautomatens slutstycke går

var karna: Jaktkarna
var syns := false
var lage := Transform3D.IDENTITY # vapnet i världen
var fri := Transform3D.IDENTITY # den fria handen i världen
var fri_syns := false
var framhand := false
var kvar := 3
var ficka := -1 # patroner som får laddas till, -1 = hur många som helst
var oppet := 0.0
var laser := false
var typ := -1
var hand := 1
var mynning := Vector3.ZERO
var _matt := []
var _vapen := [] # per typ: {rot, stomme, pipor, avtryckare, mat, patroner}
var _hander := {}
var _handmat: ShaderMaterial
var _strale: MeshInstance3D
var _stralmat: ShaderMaterial
var _prick: MeshInstance3D
var _blixt := 0.0
var _blixt_p := Vector3.ZERO
var _i_hand: Array[MeshInstance3D] = []
var _spar: Array[MeshInstance3D] = []


func bygg(k: Jaktkarna, b: Dictionary, miljo: Miljo) -> void:
	karna = k
	var gemensamt := {ytor = b.ytor, gravyr = b.gravyr}
	for t in ANTAL:
		_matt.append(karna.vapenmatten(t))
		var n: String = SORT[t]
		var v := {rot = Node3D.new(), patroner = []}
		add_child(v.rot)
		v.mat = Nat.material("vapen", gemensamt)
		miljo.spegel_mat.append(v.mat)
		for d in ["stomme", "pipor", "avtryckare"]:
			v[d] = Nat.ny("%s_%s" % [n, d], v.mat, v.rot)
			v[d].custom_aabb = AABB(Vector3(-.4, -.8, -1.1), Vector3(.8, 1.6, 1.9))
		for i in rymmer(t):
			var m := Nat.material("vapen", gemensamt)
			_vila(m)
			miljo.spegel_mat.append(m)
			v.patroner.append(Nat.ny("patron_pistol" if t == PISTOL else "patron_hagel", m, v.rot))
		_vapen.append(v)
	_handmat = Nat.material("vapen", gemensamt)
	_vila(_handmat)
	miljo.spegel_mat.append(_handmat)
	for n in ["grepp", "fram", "fri"]:
		var h := Nat.ny("hand_" + n, _handmat, self)
		h.custom_aabb = AABB(Vector3(-.3, -.3, -.3), Vector3(.6, .6, .7))
		_hander[n] = h
	for i in 3:
		_i_hand.append(Nat.ny("patron_hagel", _vapen[1].patroner[0].material_override, _hander.fri))
		_i_hand[i].position = Vector3(-.012 + .012 * i, .030, -.075)
	_strale = _linje(Color(1.0, .10, .05))
	_stralmat = _strale.material_override
	_prick = MeshInstance3D.new()
	_prick.mesh = QuadMesh.new()
	_prick.material_override = Nat.material("prick", {}, 11)
	add_child(_prick)
	_prick.visible = false
	for i in 4:
		_spar.append(_linje(Color(1.0, .93, .74)))
	visa(-1, 1)


func _vila(m: ShaderMaterial) -> void:
	var l := PackedVector4Array()
	for i in 3:
		l.append_array(Nat.rader(Transform3D.IDENTITY))
	m.set_shader_parameter("ben", l)


func _linje(f: Color) -> MeshInstance3D:
	var n := MeshInstance3D.new()
	n.mesh = QuadMesh.new()
	n.material_override = Nat.material("strale", {farg = Vector3(f.r, f.g, f.b)}, 11)
	n.custom_aabb = AABB(Vector3(-200, -50, -200), Vector3(400, 200, 400))
	n.visible = false
	add_child(n)
	return n


func visa(t: int, h: int) -> void:
	typ = t
	hand = h
	for i in ANTAL:
		_vapen[i].rot.visible = i == t
	for m in _i_hand:
		m.mesh = Nat.alla["patron_pistol" if t == PISTOL else "patron_hagel"]


func matt(t: int) -> PackedFloat32Array:
	return _matt[t]


func rymmer(t := typ) -> int: # patroner i ett laddat vapen
	return int(_matt[maxi(t, 0)][18])


func automat() -> bool:
	return _matt[maxi(typ, 0)][20] > .5


## w kommer från Jaktkarna.vapen_bild()
func rita(dt: float, w: PackedFloat32Array) -> void:
	syns = w[0] > .5 and typ >= 0
	kvar = int(w[20])
	ficka = int(w[37])
	oppet = w[13]
	framhand = w[21] > .5
	fri_syns = w[24] > .5
	if fri_syns:
		fri = Nat.lage(w, 25)
	var g: MeshInstance3D = _hander.grepp
	var spegel := Vector3(1, 1, 1) if hand == 1 else Vector3(-1, 1, 1)
	g.visible = syns
	if syns:
		lage = Nat.lage(w, 1)
		var v: Dictionary = _vapen[typ]
		var m: PackedFloat32Array = _matt[typ]
		v.rot.transform = lage
		var gang := Vector3(m[5], m[6], m[7])
		var bryt := Transform3D(Basis(Vector3.RIGHT, -oppet * m[17]), Vector3.ZERO) # piporna fälls kring gångjärnet
		bryt.origin = gang - bryt.basis * gang
		if automat():
			bryt = Transform3D(Basis.IDENTITY, Vector3(0, 0, oppet * SLAG)) # slutstycket går rakt bakåt
		var av := Vector3(0, .006 if typ == PISTOL else -.008, -.024 if typ == PISTOL else -.040)
		var tr := Transform3D(Basis(Vector3.RIGHT, -.34 * minf(1.0, w[23] * 1.15)), Vector3.ZERO)
		tr.origin = av - tr.basis * av
		var ben := PackedVector4Array()
		ben.append_array(Nat.rader(Transform3D.IDENTITY))
		ben.append_array(Nat.rader(bryt))
		ben.append_array(Nat.rader(tr))
		v.mat.set_shader_parameter("ben", ben)
		for i in v.patroner.size():
			var p: MeshInstance3D = v.patroner[i]
			var s := int(w[14 + i])
			if automat(): # patronen trycks in underifrån och glider fram i magasinet
				var ute: float = 1.0 - w[17 + i]
				p.visible = s == 1 and ute > .03
				p.transform = Transform3D(Basis(Vector3.RIGHT, .45 * ute), Vector3(0, -.002 - .036 * ute, -.150 + .072 * ute))
				continue
			p.visible = s > 0 and oppet > .02
			if p.visible:
				var ut: float = (1.0 - w[17 + i]) * LANGD[typ] + (.012 if s == 2 else 0.0) * oppet
				p.transform = bryt * Transform3D(Basis.IDENTITY, Vector3(m[8 + i * 2], m[9 + i * 2], m[4] + ut))
				p.material_override.set_shader_parameter("avfyrad", 1.0 if s == 2 else 0.0)
		g.transform = lage.scaled_local(spegel)
		mynning = lage * Vector3(0, m[0], m[3])
		var fh: MeshInstance3D = _hander.fram
		fh.visible = m[19] > .5 and framhand
		if fh.visible:
			fh.transform = (lage * (Transform3D.IDENTITY if automat() else bryt) * Transform3D(Basis.IDENTITY, Vector3(m[14], m[15], m[16]))).scaled_local(spegel)
	else:
		_hander.fram.visible = false
		if typ >= 0:
			_vapen[typ].rot.visible = false
	if typ >= 0 and syns:
		_vapen[typ].rot.visible = true
	var ff: MeshInstance3D = _hander.fri
	ff.visible = fri_syns and not _hander.fram.visible
	if ff.visible:
		ff.transform = fri.scaled_local(Vector3(-spegel.x, 1, 1)) # den andra handen är spegelvänd
	for i in 3:
		_i_hand[i].visible = i < int(w[22])
	_laser()
	_blixt = maxf(0.0, _blixt - dt)
	var b: float = _blixt / BLIXT[maxi(0, typ)]
	RenderingServer.global_shader_parameter_set("blixten", Vector4(_blixt_p.x, _blixt_p.y, _blixt_p.z, b * b * (.30 if typ == PISTOL else .55)))
	var sp := karna.spar()
	for i in _spar.size():
		var s := _spar[i]
		s.visible = i * 2 < sp.size()
		if s.visible:
			var a := sp[i * 2]
			var e := sp[i * 2 + 1]
			s.material_override.set_shader_parameter("fran", Vector3(a.x, a.y, a.z))
			s.material_override.set_shader_parameter("till", Vector3(e.x, e.y, e.z))
			s.material_override.set_shader_parameter("styrka", a.w * .6)
			s.material_override.set_shader_parameter("bredd", .004)


func _laser() -> void:
	var pa := laser and syns and (oppet < .1 or automat())
	_strale.visible = pa
	_prick.visible = pa
	if not pa:
		return
	var m: PackedFloat32Array = _matt[typ]
	var o := lage * Vector3(0, m[0], m[2])
	var d := -lage.basis.z
	var l := 60.0
	for i in 30: # var strålen når mark eller vatten
		var s := 1.5 + i * i * .08
		var q := o + d * s
		if q.y < maxf(Miljo.VATTEN_Y, Jaktkarna.markhojd(q.x, q.z)):
			l = s
			break
	_stralmat.set_shader_parameter("fran", mynning)
	_stralmat.set_shader_parameter("till", o + d * minf(l, 34.0))
	_stralmat.set_shader_parameter("styrka", .55)
	_prick.position = o + d * l
	_prick.scale = Vector3.ONE * (.010 + l * .0042)


## Hänger upp ett vapen på en skylt, med pipan åt höger och mitten x meter från skyltens mitt.
func pa_skylt(t: int, nod: Node3D, x: float) -> void:
	var r := Node3D.new()
	nod.add_child(r)
	var s := 1.35 if t == PISTOL else 1.0
	var m: PackedFloat32Array = _matt[t]
	var bak := .055 if t == PISTOL else .32
	r.transform = Transform3D(Basis(Vector3(0, 0, 1), Vector3.UP, Vector3(-1, 0, 0)).scaled(Vector3.ONE * s), Vector3(x + (m[3] + bak) * .5 * s, .012 if t == PISTOL else .030, .055))
	for d in ["stomme", "pipor"]:
		Nat.ny("%s_%s" % [SORT[t], d], _handmat, r)


## Mynningen flammar till: ljuset faller på allt i närheten.
func skott(p: Vector3, t: int) -> void:
	_blixt = BLIXT[t]
	_blixt_p = p
