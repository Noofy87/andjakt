// Vingslag – det som Godot ser av jaktkärnan.
#pragma once
#include "hund.h"
#include "karna.h"
#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/packed_float32_array.hpp>
#include <godot_cpp/variant/packed_float64_array.hpp>
#include <godot_cpp/variant/packed_int32_array.hpp>
#include <godot_cpp/variant/packed_vector2_array.hpp>
#include <godot_cpp/variant/packed_vector4_array.hpp>
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/transform3d.hpp>

namespace jakt {

class Jaktkarna : public godot::RefCounted {
	GDCLASS(Jaktkarna, godot::RefCounted)

public:
	Jaktkarna();
	~Jaktkarna();

	// ljud
	float ladda_klipp(int i, const godot::PackedByteArray &data);
	bool satt_oron(const godot::PackedByteArray &data);
	void spela(int klipp, const godot::Vector3 &pos, float gain, float takt, int buss, int flaggor, int nyckel, float ton, float nara);
	void flytta_ljud(int nyckel, const godot::Vector3 &pos, const godot::Vector3 &fart, float gain, float takt);
	void sluta_ljud(int nyckel, float ton);
	void volym(int buss, float v);
	void allt(float v) { k->ljud.allt(v); }
	void dampning(float v) { k->ljud.dampning(v); }
	void lyssnare(const godot::Transform3D &t);
	bool ljud_starta() { return k->ut.starta(true); }
	void ljud_stoppa() { k->ut.stoppa(); }
	void ljud_vaka() { k->ut.vaka(); }
	godot::Dictionary ljud_status() const;
	godot::PackedVector2Array hamta_ljud(int ramar);
	int64_t ram_nu() const { return k->ljud.ram_nu(); }
	int64_t tid_ns() const { return nu(); }
	void satt_klocka(int64_t ram, int64_t ns) { k->ljud.klocka({ ram, ns, 1 }); }

	// vapen
	void vapen(int typ, int hand, float vinkel, float sida, const godot::Vector3 &flytt, bool tvahand, int omladdning, bool fritt, bool sakrad, float rekyl);
	void vapenljud(int typ, const godot::PackedInt32Array &klipp, int eko, float niva, float ekoniva);
	void vapen_fyll(int n) { k->vapen.fyll(n); }
	void vapen_forrad(int n) { k->vapen.satt_forrad(n); }
	void vapen_knapp() { k->vapen.knapp_ladda(); }
	void vapen_vaska(const godot::Vector3 &p, float r);
	void vapen_rum(const godot::Transform3D &t);
	godot::PackedFloat32Array vapen_bild();
	godot::PackedFloat64Array vapen_handelser();
	godot::PackedFloat32Array vapenmatten(int typ) const;
	godot::PackedFloat64Array skott(); // tar emot nya skott, räknar träffar och ger dem till spelet
	void prov_hand(int h, const godot::Vector3 &p, const godot::Quaternion &q, const godot::Vector3 &w, float avtryck, float kram, bool ok);
	void prov_steg(float dt); // utan headset: vapentrådens arbete görs här
	void prov_framtid(float ms) { prov_fram = (int64_t)(ms * 1e6f); }

	// världen
	void varld_val(float traffyta, int hagelkrav, float sektor, bool rum, float vagg_z);
	int and_ny(int art, const godot::Vector3 &fran, float vantar, float tid, float svarighet);
	int duva_ny(const godot::Vector3 &fran, const godot::Vector3 &fart) { return k->varld.ny_duva({ (float)fran.x, (float)fran.y, (float)fran.z }, { (float)fart.x, (float)fart.y, (float)fart.z }); }
	void and_fly(int id) { k->varld.fly(id); }
	void and_hamta(int id) { k->varld.hamta(id); }
	void tavla(int id, const godot::Transform3D &t, bool rund, float bx, float by, bool pa);
	void rensa(bool tavlor) { k->varld.rensa(tavlor); }
	void steg(float dt);
	godot::PackedFloat64Array handelser();
	godot::PackedFloat32Array faglar();
	godot::PackedVector4Array fagelben(int plats) const;
	int64_t varld_ns() const; // tiden som världen just nu visar, samma klocka som tid_ns
	godot::PackedVector4Array buren() const; // samma, för den som hunden bär
	godot::PackedFloat32Array duvor();
	godot::PackedFloat32Array partiklar(int sort, const godot::Vector3 &oga);
	godot::PackedVector4Array spar() const;
	int studsar(); // hylsor som slagit i golvet sedan sist
	godot::Vector3 studs() const { return godot::Vector3(k->varld.studs_p.x, k->varld.studs_p.y, k->varld.studs_p.z); }
	int partiklar_antal() const { return part_antal; }
	godot::PackedVector4Array ringar();
	void plask(const godot::Vector3 &p, float kraft) { k->varld.plask({ (float)p.x, (float)p.y, (float)p.z }, kraft); }
	void fjadrar(const godot::Vector3 &p, int art, int antal, float kraft) { k->varld.fjadrar({ (float)p.x, (float)p.y, (float)p.z }, {}, art, antal, kraft); }
	void damm(const godot::Vector3 &p, int antal) { k->varld.damm({ (float)p.x, (float)p.y, (float)p.z }, antal); }
	bool siktar_pa(const godot::Vector3 &o, const godot::Vector3 &d) { return k->varld.traffa_linje({ (float)o.x, (float)o.y, (float)o.z }, { (float)d.x, (float)d.y, (float)d.z }, tid, 60, 0, false); }
	static float markhojd_(float x, float z) { return markhojd(x, z); }
	static float vass(float x, float z) { return vasstathet(x, z); }
	static int underlag_(float x, float z) { return underlag(x, z); }

	// hunden
	void hund_mal(const godot::Vector3 &mal, float fart, int gor, const godot::Vector3 &blick, float glad, float gap);
	void hund_satt(const godot::Vector3 &p, float riktning);
	godot::PackedFloat32Array hund_steg(float dt);
	godot::PackedVector4Array hund_ben() const;

	// headsetet
	void xr_haptik(float niva);
	void xr_vibrera(int hand, int typ, float kraft) { k->vibrera(hand, typ, kraft); }
	float xr_avtryckare(int hand) const;
	godot::Dictionary xr_matt() const;
	bool xr_igang() const;

	// bilder
	godot::PackedByteArray packa_astc(const godot::PackedByteArray &rgba, int b, int h, int tradar) const;
	static godot::PackedByteArray nat(const godot::PackedByteArray &data); // reserverad för modeller

protected:
	static void _bind_methods();

private:
	std::unique_ptr<Karna> k;
	Hund hund;
	int64_t tid = 0; // när bilden som ritas nu visas, vår klocka
	HandIn prov[2];
	float prov_avt = 0;
	int64_t prov_tid = 0; // provens egen klocka
	int64_t prov_fram = 0; // så långt fram i tiden visas bilden
	int64_t nu() const { return provar ? prov_tid : nu_ns(); }
	bool provar = false;
	int part_antal = 0;
};

} // namespace jakt
