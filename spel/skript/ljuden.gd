class_name Ljuden
extends RefCounted
## Alla ljud. Klippen ligger i en fil och läses i en egen tråd. Skotten går inte den här vägen: dem spelar vapentråden själv.

enum B { VAPEN, DJUR, MILJO, MUSIK, MENY }
const RUM := 1 # hörs från sin plats i världen
const SLINGA := 2
const FORDROJ := 4 # ljudet behöver tid på sig att nå fram
const EKO := 8
const MUSIKNYCKEL := 9001
const MILJONYCKEL := 9002 # två om vartannat, så att de kan tonas i varandra
const VATTENNYCKEL := 9004
const VASSNYCKEL := 9005
const SENARE := ["gryning", "dag", "solnedgang", "host"] # långa slingor, läses först när de behövs

var karna: Jaktkarna
var id := {}
var grupp := {}
var langd := {}
var klart := false
var _data: PackedByteArray
var _plats := {}
var _miljo := ""
var _miljonr := 0
var _musik := ""
var _trad: Thread
var _slump := RandomNumberGenerator.new()
var _forra := {}


func _init(k: Jaktkarna) -> void:
	karna = k


## I en egen tråd.
func las() -> void:
	karna.satt_oron(FileAccess.get_file_as_bytes("res://data/oron.dat"))
	_data = FileAccess.get_file_as_bytes("res://data/ljud.dat")
	var n := _data.decode_u32(0)
	var l: Array = JSON.parse_string(_data.slice(4, 4 + n).get_string_from_utf8())
	var o := 4 + n
	for i in l.size():
		var namn: String = l[i][0]
		var storlek := int(l[i][1])
		id[namn] = i
		_plats[namn] = [o, storlek]
		o += storlek
		if namn not in SENARE:
			langd[namn] = karna.ladda_klipp(i, _data.slice(o - storlek, o))
		var g := namn.rstrip("0123456789")
		if g.ends_with("_") and g != namn:
			g = g.trim_suffix("_")
			if not grupp.has(g):
				grupp[g] = []
			grupp[g].append(namn)
	klart = true


## Ett klipp ur en grupp, aldrig samma två gånger i rad.
func valj(n: String) -> String:
	if not grupp.has(n):
		return n
	var g: Array = grupp[n]
	var i := _slump.randi() % g.size()
	if g.size() > 1 and i == _forra.get(n, -1):
		i = (i + 1) % g.size()
	_forra[n] = i
	return g[i]


## Från en plats i världen.
func fran(n: String, p: Vector3, g := 1.0, nara := 1.5, takt := 1.0, buss := B.DJUR, fl := RUM | EKO | FORDROJ, nyckel := 0) -> void:
	n = valj(n)
	if id.has(n):
		karna.spela(id[n], p, g, takt * _slump.randf_range(.97, 1.03), buss, fl, nyckel, 0.0, nara)


## Direkt i öronen: menyn och musiken.
func direkt(n: String, g := 1.0, takt := 1.0, buss := B.MENY, fl := 0, nyckel := 0, ton := 0.0) -> void:
	n = valj(n)
	if id.has(n):
		karna.spela(id[n], Vector3.ZERO, g, takt, buss, fl, nyckel, ton, 1.0)


func volymer(v: Dictionary) -> void:
	karna.volym(B.VAPEN, v.ljud_vapen)
	karna.volym(B.DJUR, v.ljud_natur)
	karna.volym(B.MILJO, v.ljud_natur * .85)
	karna.volym(B.MUSIK, v.ljud_musik * .8)
	karna.volym(B.MENY, .35 + .45 * v.ljud_vapen)


func musik(n: String, g := 1.0) -> void:
	if n == _musik:
		return
	if _musik != "":
		karna.sluta_ljud(MUSIKNYCKEL, 1.2)
	_musik = n
	if n != "" and id.has(n):
		direkt(n, g, 1.0, B.MUSIK, SLINGA, MUSIKNYCKEL, 1.0)


func jingel(n: String, g := 1.0) -> void:
	if id.has(n):
		direkt(n, g, 1.0, B.MUSIK)


## Byter bakgrundsljudet. Slingan läses i en egen tråd första gången.
func miljo(n: String) -> void:
	if n == _miljo or not klart:
		return
	_miljo = n
	if langd.has(n):
		_miljo_klar(n)
		return
	if _trad:
		_trad.wait_to_finish()
	_trad = Thread.new()
	_trad.start(func():
		var p: Array = _plats[n]
		var s := karna.ladda_klipp(id[n], _data.slice(p[0], p[0] + p[1]))
		_lagg.call_deferred(n, s))


func _lagg(n: String, s: float) -> void:
	if _trad:
		_trad.wait_to_finish()
		_trad = null
	langd[n] = s
	if n == _miljo:
		_miljo_klar(n)


func _miljo_klar(n: String) -> void:
	karna.sluta_ljud(MILJONYCKEL + _miljonr, 2.5)
	_miljonr = 1 - _miljonr
	direkt(n, .55, 1.0, B.MILJO, SLINGA, MILJONYCKEL + _miljonr, 2.5)


## Vattnet framför och vinden i vassen hörs från sina platser.
func borja_natur() -> void:
	fran("vagor", Vector3(1.5, -.5, -10.5), .55, 5.0, 1.0, B.MILJO, RUM | SLINGA, VATTENNYCKEL)
	fran("vassbrus", Vector3(-4.0, .8, -10.0), .40, 6.0, 1.0, B.MILJO, RUM | SLINGA, VASSNYCKEL)


func vind(styrka: float, p: Vector3) -> void:
	karna.flytta_ljud(VASSNYCKEL, p, Vector3.ZERO, .16 + .42 * styrka, .92 + .14 * styrka)


func sluta() -> void:
	if _trad:
		_trad.wait_to_finish()
		_trad = null
