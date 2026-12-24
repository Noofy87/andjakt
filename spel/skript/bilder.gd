class_name Bilder
extends RefCounted
## Läser spelets bilder. På headsetet packas de till ASTC första gången, så att de tar en fjärdedel av minnet. Resultatet sparas.

const MAPP := "user://cache"
static var karna: Jaktkarna
static var astc := false


## Packar upp en bild. Kan göras i en egen tråd. halvera: för proven på en vanlig dator.
static func las(namn: String, mip := true, packa := true, halvera := false) -> Image:
	var vag := "res://data/%s.dat" % namn
	if astc and packa:
		var data := FileAccess.get_file_as_bytes(vag)
		var fil := "%s/%s_%d_%d.astc" % [MAPP, namn, data.size(), int(mip)]
		if FileAccess.file_exists(fil):
			var c := FileAccess.get_file_as_bytes(fil)
			if c.size() > 8:
				var im := Image.create_from_data(c.decode_u32(0), c.decode_u32(4), mip, Image.FORMAT_ASTC_4x4, c.slice(8))
				if im and not im.is_empty():
					return im
		var im := Image.new()
		im.load_webp_from_buffer(data)
		var p := _astc(im, mip)
		DirAccess.make_dir_recursive_absolute(MAPP)
		var f := FileAccess.open(fil + ".ny", FileAccess.WRITE)
		if f:
			f.store_32(im.get_width())
			f.store_32(im.get_height())
			f.store_buffer(p.get_data())
			f.close()
			DirAccess.rename_absolute(fil + ".ny", fil)
		return p
	var im := Image.new()
	im.load_webp_from_buffer(FileAccess.get_file_as_bytes(vag))
	if halvera:
		im.resize(im.get_width() / 2, im.get_height() / 2, Image.INTERPOLATE_BILINEAR)
	im.convert(Image.FORMAT_RGBA8)
	if mip:
		im.generate_mipmaps()
	return im


static func _astc(im: Image, mip: bool) -> Image:
	im.convert(Image.FORMAT_RGBA8)
	if mip:
		im.generate_mipmaps()
	var b := im.get_width()
	var h := im.get_height()
	var data := im.get_data()
	var ut := PackedByteArray()
	var o := 0
	while true:
		ut.append_array(karna.packa_astc(data.slice(o, o + b * h * 4), b, h, 4))
		o += b * h * 4
		if not mip or (b == 1 and h == 1):
			break
		b = maxi(1, b >> 1)
		h = maxi(1, h >> 1)
	return Image.create_from_data(im.get_width(), im.get_height(), mip, Image.FORMAT_ASTC_4x4, ut)


static func bild(namn: String, mip := true, packa := true) -> ImageTexture:
	return ImageTexture.create_from_image(las(namn, mip, packa))


static func typsnitt(namn: String) -> FontFile:
	var f := FontFile.new()
	f.data = FileAccess.get_file_as_bytes("res://data/%s.dat" % namn)
	f.subpixel_positioning = TextServer.SUBPIXEL_POSITIONING_ONE_HALF
	f.generate_mipmaps = true
	return f


## Vapnens ytor: valnöt, läder, väv och kamouflage i en stapel, och gravyren för sig.
static func vapenytor() -> Dictionary:
	var im := Image.new()
	im.load_webp_from_buffer(FileAccess.get_file_as_bytes("res://data/vapenytor.dat"))
	im.convert(Image.FORMAT_RGBA8)
	var b := im.get_width()
	var lager: Array[Image] = []
	for i in [0, 1, 3, 4]:
		var d := im.get_region(Rect2i(0, i * b, b, b))
		d.generate_mipmaps()
		lager.append(d)
	var ta := Texture2DArray.new()
	ta.create_from_images(lager)
	var g := im.get_region(Rect2i(0, 2 * b, b, b))
	g.generate_mipmaps()
	return {ytor = ta, gravyr = ImageTexture.create_from_image(g)}
