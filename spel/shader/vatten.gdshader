shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;
// Vattnet speglar himlen och skogen på rätt avstånd, i små vågor som drar med vinden. Plask lämnar ringar.
#include "ljus.gdshaderinc"
uniform sampler2D ring : filter_linear, repeat_enable;
uniform sampler2D spegelbild : source_color, filter_linear_mipmap, repeat_enable;
uniform sampler2D vagor : filter_linear_mipmap, repeat_enable;
uniform vec4 ringar[12]; // x, z, tid, styrka
uniform int ringar_antal = 0;
uniform vec3 djup = vec3(0.030, 0.036, 0.022);
uniform float krusning = 1.0;
varying vec3 wp;
varying vec4 dim;
varying vec3 yta; // djup, vass, kant

void vertex() {
	wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	yta = CUSTOM1.rgb;
	if (rummet.x > 0.5) {
		wp.z = min(wp.z, rummet.y - 0.15);
		VERTEX = wp;
	}
	vec3 d = wp - CAMERA_POSITION_WORLD;
	dim = vec4(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb, dimmigt(CAMERA_POSITION_WORLD, wp));
}
void fragment() {
	vec3 v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz);
	vec2 w = vinden.xy;
	float t = vinden.w;
	vec2 l = (texture(vagor, wp.xz * 0.43 + w * t * 0.050).xy - 0.5) * 0.30;
	l += (texture(vagor, wp.zx * vec2(0.17, -0.17) + vec2(w.y, -w.x) * t * 0.026).zw - 0.5) * 0.38;
	l += (texture(vagor, wp.xz * 0.041 - w * t * 0.007).xy - 0.5) * 0.30;
	l *= krusning * mix(1.0, 0.35, yta.g);
	for (int i = 0; i < ringar_antal; i++) {
		vec2 d = wp.xz - ringar[i].xy;
		float r = length(d), tid = ringar[i].z, front = 0.10 + tid * 0.62;
		float b = 0.16 + tid * 0.13, q = (r - front) / b;
		if (abs(q) < 2.6) {
			l += d / max(r, 0.02) * (sin(q * 4.2) * exp(-q * q) * ringar[i].w * 0.55 / (1.0 + tid * 1.4) * (1.0 - tid / 5.5));
		}
	}
	vec3 n = normalize(vec3(-l.x, 1.0, -l.y));
	float nv = clamp(dot(n, v), 0.015, 1.0);
	vec3 r = reflect(-v, n);
	r.y = abs(r.y) + 0.003;
	// speglingen hämtas där strålen når skogsbrynet, inte oändligt långt bort
	float a = max(dot(r.xz, r.xz), 1e-4), b = dot(wp.xz, r.xz), c = dot(wp.xz, wp.xz) - 7921.0;
	vec3 q = wp + r * ((sqrt(max(b * b - a * c, 0.0)) - b) / a) - vec3(0.0, OGA_Y, 0.0);
	float el = degrees(atan(q.y, length(q.xz)));
	vec3 sp = ton_bak(texture(spegelbild, vec2(riktning(q), (90.0 - el) / 93.8672), 0.6).rgb);
	float f = 0.02 + 0.92 * pow(1.0 - nv, 5.0);
	float s = max(dot(r, sol_rikt), 0.0);
	vec3 farg = djup * himlen(vec3(0.0, 1.0, 0.0)) * mix(2.2, 1.0, yta.r) * 1.5;
	farg = mix(farg, sp, f) + sol_farg * (pow(s, 1400.0) * 46.0 + pow(s, 120.0) * 0.55) * min(1.0, f * 3.0 + 0.1);
	farg += flamljus(wp, n) * 0.05;
	farg *= 1.0 - 0.38 * yta.g;
	ALBEDO = ton(mix(farg, dim.rgb, dim.a));
}
