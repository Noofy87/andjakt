class_name Nat
extends RefCounted
## Läser spelets egna modellfiler (se kod/bygge/form.h) och sätter ihop nät och material.

static var alla := {} # namn -> ArrayMesh
static var plantor := {} # namn -> PackedFloat32Array, 20 tal per planta
static var _shader := {}


## Läser en fil till färdiga fält. Kan göras i en egen tråd.
static func las(vag: String) -> Dictionary:
	var b := FileAccess.get_file_as_bytes(vag)
	var ut := {}
	var o := 0
	while o < b.size():
		var namn := b.slice(o, o + 32).get_string_from_ascii()
		var nh := b.decode_u32(o + 32)
		var ni := b.decode_u32(o + 36)
		o += 40
		if ni == 0xFFFFFFFF:
			ut[namn] = b.slice(o, o + nh * 80).to_float32_array()
			o += nh * 80
			continue
		var a := []
		a.resize(Mesh.ARRAY_MAX)
		a[Mesh.ARRAY_VERTEX] = b.slice(o, o + nh * 12).to_vector3_array()
		o += nh * 12
		a[Mesh.ARRAY_NORMAL] = b.slice(o, o + nh * 12).to_vector3_array()
		o += nh * 12
		a[Mesh.ARRAY_TEX_UV] = b.slice(o, o + nh * 8).to_vector2_array()
		o += nh * 8
		a[Mesh.ARRAY_CUSTOM0] = b.slice(o, o + nh * 4)
		o += nh * 4
		a[Mesh.ARRAY_CUSTOM1] = b.slice(o, o + nh * 4)
		o += nh * 4
		a[Mesh.ARRAY_INDEX] = b.slice(o, o + ni * 4).to_int32_array()
		o += ni * 4
		ut[namn] = a
	return ut


static func skapa(d: Dictionary) -> void:
	for namn in d:
		if d[namn] is PackedFloat32Array:
			plantor[namn] = d[namn]
			continue
		alla[namn] = ArrayMesh.new()
		fyll(alla[namn], d[namn])


static func fyll(m: ArrayMesh, a: Array) -> void:
	m.clear_surfaces()
	m.add_surface_from_arrays(Mesh.PRIMITIVE_TRIANGLES, a, [], {},
			(Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM0_SHIFT) | (Mesh.ARRAY_CUSTOM_RGBA8_UNORM << Mesh.ARRAY_FORMAT_CUSTOM1_SHIFT))


static func shader(namn: String) -> Shader:
	if not _shader.has(namn):
		_shader[namn] = load("res://shader/%s.gdshader" % namn)
	return _shader[namn]


static func material(namn: String, v := {}, prio := 0) -> ShaderMaterial:
	var m := ShaderMaterial.new()
	m.shader = shader(namn)
	m.render_priority = prio
	for k in v:
		m.set_shader_parameter(k, v[k])
	return m


static func ny(namn: String, mat: Material, foralder: Node = null) -> MeshInstance3D:
	var i := MeshInstance3D.new()
	i.mesh = alla[namn]
	i.material_override = mat
	i.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	i.gi_mode = GeometryInstance3D.GI_MODE_DISABLED
	if foralder:
		foralder.add_child(i)
	return i


## Plantorna, delade i tårtbitar runt spelaren så att det som ligger bakom ryggen inte räknas.
static func planta(namn: String, nat: String, mat: Material, foralder: Node, delar := 8, r0 := 0.0, r1 := 1e9) -> Array[MultiMeshInstance3D]:
	var alla_p: PackedFloat32Array = plantor[namn]
	var bitar: Array[PackedFloat32Array] = []
	for i in delar:
		bitar.append(PackedFloat32Array())
	for i in range(0, alla_p.size(), 20):
		var x := alla_p[i + 3]
		var z := alla_p[i + 11]
		var r := sqrt(x * x + z * z)
		if r >= r0 and r < r1:
			bitar[posmod(floori((atan2(x, -z) / TAU + .5) * delar), delar)].append_array(alla_p.slice(i, i + 20))
	var ut: Array[MultiMeshInstance3D] = []
	for b in bitar:
		if b.is_empty():
			continue
		var mm := MultiMesh.new()
		mm.transform_format = MultiMesh.TRANSFORM_3D
		mm.use_colors = true
		mm.use_custom_data = true
		mm.mesh = alla[nat]
		mm.instance_count = b.size() / 20
		mm.buffer = b
		var lo := Vector3.INF
		var hi := -Vector3.INF
		for i in range(0, b.size(), 20):
			var p := Vector3(b[i + 3], b[i + 7], b[i + 11])
			var s := maxf(b[i + 19], 1.0) * 4.0 if nat == "kort" else 1.0
			lo = lo.min(p - Vector3(s, s, s))
			hi = hi.max(p + Vector3(s, s, s))
		mm.custom_aabb = AABB(lo, hi - lo)
		var n := MultiMeshInstance3D.new()
		n.multimesh = mm
		n.material_override = mat
		n.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
		foralder.add_child(n)
		ut.append(n)
	return ut


## Ett tomt MultiMesh med kort eller nät som fylls på varje bild.
static func svarm(mesh: Mesh, mat: Material, antal: int, foralder: Node) -> MultiMeshInstance3D:
	var mm := MultiMesh.new()
	mm.transform_format = MultiMesh.TRANSFORM_3D
	mm.use_colors = true
	mm.use_custom_data = true
	mm.mesh = mesh
	mm.instance_count = antal
	mm.visible_instance_count = 0
	mm.custom_aabb = AABB(Vector3(-150, -20, -150), Vector3(300, 120, 300))
	var n := MultiMeshInstance3D.new()
	n.multimesh = mm
	n.material_override = mat
	n.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	foralder.add_child(n)
	return n


## Tre rader per led till leder i en shader.
static func rader(t: Transform3D) -> Array[Vector4]:
	var b := t.basis
	var o := t.origin
	return [Vector4(b.x.x, b.y.x, b.z.x, o.x), Vector4(b.x.y, b.y.y, b.z.y, o.y), Vector4(b.x.z, b.y.z, b.z.z, o.z)]


static func lage(w: PackedFloat32Array, i: int) -> Transform3D:
	return Transform3D(Vector3(w[i], w[i + 1], w[i + 2]), Vector3(w[i + 3], w[i + 4], w[i + 5]), Vector3(w[i + 6], w[i + 7], w[i + 8]), Vector3(w[i + 9], w[i + 10], w[i + 11]))
