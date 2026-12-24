// Skvätts långa hår: tofsar på remsor som hänger från öron, bringa, buk, ben och svans.
#include "ljus.gdshaderinc"
#include "hundben.gdshaderinc"
#include "palsljus.gdshaderinc"
uniform sampler2D karta : filter_linear_mipmap;
uniform vec3 svaj = vec3(0.0);
varying vec3 farg;

void vertex() {
	vec3 p, n;
	led(CUSTOM0, VERTEX, NORMAL, p, n);
	n = normalize(n);
	float fri = CUSTOM1.a, t0 = vinden.w; // 0 vid roten, 1 i toppen
	p += (svaj * 0.012 + vec3(sin(t0 * 2.3 + p.z * 11.0 + p.y * 7.0), 0.0, cos(t0 * 1.7 + p.x * 12.0)) * 0.006 * vinden.z) * fri;
	p = mix(p, p - n * 0.006, fri * blot);
	vec3 wp = (MODEL_MATRIX * vec4(p, 1.0)).xyz, wn = normalize(mat3(MODEL_MATRIX) * n);
	vec3 ner = vec3(0.0, -1.0, 0.0);
	ner = normalize(ner - wn * dot(ner, wn) * 0.9);
	PALSLJUS(wp, wn, ner, mix(0.25, 1.0, CUSTOM0.a));
	farg = CUSTOM1.rgb * CUSTOM1.rgb;
	VERTEX = (VIEW_MATRIX * vec4(wp, 1.0)).xyz;
}
void fragment() {
	vec4 k = texture(karta, UV);
#ifdef MJUK
	float a = k.a / 0.55;
	if (a < 0.04 || a >= 1.0) {
		discard;
	}
	ALPHA = a * smoothstep(0.08, 0.42, UV.y); // nere i pälsen syns inga kanter
#else
	if (k.a < 0.55) {
		discard;
	}
#endif
	ALBEDO = ton(palsfarg(farg * lin(k.rgb) * 1.25, UV.y * 0.6 + 0.2));
}
