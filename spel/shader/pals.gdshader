shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, shadows_disabled, fog_disabled, skip_vertex_transform;
// Skvätts päls i några tunna skal utanför kroppen, förskjutna åt det håll håret ligger. Varje skal visar bara de strån som når dit.
#include "ljus.gdshaderinc"
#include "hundben.gdshaderinc"
#include "palsljus.gdshaderinc"
uniform sampler2D karta : filter_linear_mipmap;
uniform vec3 svaj = vec3(0.0); // hur pälsen släpar efter i rörelsen
varying float hojd;
varying float skal;

void vertex() {
	vec3 p, n, t, x;
	led(CUSTOM0, VERTEX, NORMAL, p, n);
	led(CUSTOM0, VERTEX, CUSTOM1.rgb * 2.0 - 1.0, x, t);
	n = normalize(n);
	t = normalize(t);
	hojd = INSTANCE_CUSTOM.x;
	skal = CUSTOM1.a * 0.012 * mix(1.0, 0.45, blot);
	float t0 = vinden.w;
	vec3 vind = vec3(sin(t0 * 1.9 + p.z * 9.0), 0.0, cos(t0 * 1.4 + p.x * 8.0)) * 0.16 * vinden.z;
	p += (n + (t * 1.35 + vind + svaj) * hojd) * skal * hojd;
	vec3 wp = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
	PALSLJUS(wp, normalize(mat3(MODEL_MATRIX) * n), normalize(mat3(MODEL_MATRIX) * t), mix(0.25, 1.0, CUSTOM0.a) * mix(0.90, 1.10, hojd));
	VERTEX = (VIEW_MATRIX * vec4(wp, 1.0)).xyz;
}
void fragment() {
	vec4 k = texture(karta, UV);
	float a = smoothstep(hojd * 0.80 - 0.09, hojd * 0.80 + 0.18, k.a);
	if (a < 0.03 || skal < 0.0004) {
		discard;
	}
	ALBEDO = ton(palsfarg(lin(k.rgb), k.a));
	ALPHA = a * (1.0 - 0.35 * hojd);
}
