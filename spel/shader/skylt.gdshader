shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;
// Skyltar och måltavlor av målat trä. Färgen är sliten, kulhålen sitter där man träffade.
#include "ljus.gdshaderinc"
uniform sampler2D farg : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D ikoner : filter_linear_mipmap, repeat_disable;
uniform sampler2D ring : filter_linear, repeat_enable;
uniform vec3 matt = vec3(1.0); // bredd, höjd, tjocklek
uniform float rund = 0.0; // 1 = rund tavla med ringar
uniform vec3 malad = vec3(0.09, 0.20, 0.19);
uniform float tackning = 0.85; // hur mycket färg som sitter kvar
uniform vec3 ringmal = vec3(0.0, 0.0, 0.0); // målad prick på skylten: x, y, radie
uniform vec3 ringfarg = vec3(0.72, 0.10, 0.05);
uniform float lyft = 0.0; // någon siktar på den
uniform float puls = 0.0; // nyss träffad
uniform float slump = 0.0;
uniform vec4 hal[8]; // x, y, radie, ålder
uniform int hal_antal = 0;
uniform vec4 ik[24]; // ikoner: x, y, storlek, bild + 8 * hur den ser ut
uniform int ik_antal = 0;
varying vec3 wp;
varying vec3 wn;
varying vec3 lp;
varying float fram;
varying float ao;
varying vec4 dim;

void vertex() {
	VERTEX *= matt;
	lp = VERTEX;
	fram = NORMAL.z;
	NORMAL = normalize(NORMAL / matt);
	wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * NORMAL;
	ao = CUSTOM0.a;
	vec3 d = wp - CAMERA_POSITION_WORLD;
	dim = vec4(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb, dimmigt(CAMERA_POSITION_WORLD, wp) * 0.7);
}
void fragment() {
	vec3 n = normalize(wn);
	vec2 u = vec2(lp.x, lp.y + lp.z) * 0.62 + vec2(slump * 7.3, slump * 3.1);
	vec3 tr = lin(texture(farg, u).rgb);
	float korn = dot(tr, vec3(0.33)), px = fwidth(lp.x) + 1e-5;
	vec3 c = tr * 0.95;
	float slit = smoothstep(0.02, 0.16, korn + tackning * 0.22 - 0.10);
	if (fram > 0.5) {
		if (rund > 0.5) {
			float r = length(lp.xy) / matt.x, k = r * 5.0;
			vec3 f = mix(vec3(0.80, 0.76, 0.66), vec3(0.045, 0.050, 0.055), step(0.5, fract(k * 0.5 + 0.001)));
			f = r < 0.2 ? vec3(0.74, 0.085, 0.045) : f;
			c = mix(c, f * (0.70 + korn * 1.1), slit * 0.93);
		} else {
			float kant = min(matt.x * 0.5 - abs(lp.x), matt.y * 0.5 - abs(lp.y));
			vec3 f = malad * (0.70 + korn * 1.4);
			f = mix(f, vec3(0.78, 0.68, 0.46) * 0.75, smoothstep(px, 0.0, abs(kant - 0.026) - 0.0035) * 0.8);
			c = mix(c, f, slit * tackning);
			if (ringmal.z > 0.0) {
				float r = length(lp.xy - ringmal.xy) / ringmal.z;
				vec3 g = r < 0.30 ? ringfarg : (r < 0.62 ? vec3(0.80, 0.76, 0.66) : ringfarg);
				c = mix(c, g * (0.72 + korn), smoothstep(1.0, 1.0 - 2.0 * px / ringmal.z, r) * mix(0.8, 1.0, slit));
			}
		}
		for (int i = 0; i < ik_antal; i++) {
			vec2 q = (lp.xy - ik[i].xy) / ik[i].z;
			if (abs(q.x) < 0.5 && abs(q.y) < 0.5) {
				float bild = mod(ik[i].w, 8.0), lage = floor(ik[i].w / 8.0);
				vec2 k = texture(ikoner, vec2((bild + clamp(q.x, -0.49, 0.49) + 0.5) * 0.25, 0.5 - q.y)).rg;
				vec3 g = lage < 0.5 ? c * 0.45 : (lage < 1.5 ? vec3(0.88, 0.80, 0.60) : (lage < 2.5 ? vec3(0.95, 0.62, 0.12) : vec3(0.55, 0.07, 0.04)));
				c = mix(c, g, k.r * (lage < 0.5 ? 0.55 : 1.0));
				c = mix(c, c * 0.25, k.g * step(0.5, lage) * 0.8);
			}
		}
		for (int i = 0; i < hal_antal; i++) {
			float r = length(lp.xy - hal[i].xy) / hal[i].z;
			c = mix(c, vec3(0.50, 0.36, 0.20), smoothstep(2.1, 1.3, r + 0.5 * korn));
			c = mix(c, vec3(0.006), smoothstep(1.1, 0.8, r));
		}
	}
	vec3 l = himlen(n) * ao + sol_farg * max(dot(n, sol_rikt), 0.0) * 0.9 + flamljus(wp, n);
	l = max(l, vec3(0.20)); // alltid läsbar
	vec3 ut = c * l * (1.0 + lyft * 0.55) + vec3(1.0, 0.72, 0.30) * puls * 0.5;
	ALBEDO = ton(mix(ut, dim.rgb, dim.a));
}
