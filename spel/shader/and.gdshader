shader_type spatial;
render_mode unshaded, cull_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;
// Änderna: tolv leder, en dräkt målad fjäder för fjäder och vingpennor som solen lyser igenom. De gröna och blå fjädrarna
// får sin färg av hur ljuset faller: nästan svarta från ett håll, lysande från ett annat.
#include "ljus.gdshaderinc"
uniform sampler2D drakt : source_color, filter_linear_mipmap_anisotropic, repeat_disable; // alfa: hur mycket fjädern skimrar
uniform sampler2D ring : filter_linear, repeat_enable;
uniform vec4 ben[36];
uniform vec3 skimmer_a = vec3(0.05, 0.95, 0.42); // huvudet: rakt på och från sidan
uniform vec3 skimmer_b = vec3(0.10, 0.35, 0.98);
uniform vec3 spegel_a = vec3(0.12, 0.22, 1.00); // vingspegeln: rakt på och från sidan
uniform vec3 spegel_b = vec3(0.45, 0.15, 0.95);
uniform vec3 under_tack = vec3(0.60, 0.58, 0.55); // vingens undersida: täckfjädrar och pennor
uniform vec3 under_penna = vec3(0.27, 0.25, 0.23);
uniform vec4 iris = vec4(0.050, 0.022, 0.010, 0.62); // ögats färg och pupillens storlek
varying vec3 wp;
varying vec3 wn;
varying vec4 v1;
varying float ao;
varying flat int del;
varying vec4 dim;

void vertex() {
	int a = int(CUSTOM0.r * 255.0 + 0.5) * 3, b = int(CUSTOM0.g * 255.0 + 0.5) * 3;
	float w = CUSTOM0.b;
	vec4 r0 = mix(ben[b], ben[a], w), r1 = mix(ben[b + 1], ben[a + 1], w), r2 = mix(ben[b + 2], ben[a + 2], w);
	vec4 p = vec4(VERTEX, 1.0);
	vec3 n = vec3(dot(r0.xyz, NORMAL), dot(r1.xyz, NORMAL), dot(r2.xyz, NORMAL));
	wp = (MODEL_MATRIX * vec4(dot(r0, p), dot(r1, p), dot(r2, p), 1.0)).xyz;
	wn = normalize(mat3(MODEL_MATRIX) * n);
	v1 = CUSTOM1;
	ao = CUSTOM0.a;
	del = int(CUSTOM1.a * 255.0 + 0.5);
	vec3 d = wp - CAMERA_POSITION_WORLD;
	dim = vec4(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb, dimmigt(CAMERA_POSITION_WORLD, wp));
	VERTEX = (VIEW_MATRIX * vec4(wp, 1.0)).xyz;
}
void fragment() {
	vec4 t = texture(drakt, UV);
	vec3 v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz), n = normalize(wn);
	bool bak = dot(n, v) < 0.0; // pennorna är tunna: baksidan är vingens undersida
	if (bak) {
		n = -n;
	}
	vec3 c = lin(t.rgb);
	float glans = 0.05, skarp = 16.0, genom = 0.0, skimmer = t.a, l = dot(c, vec3(0.3333));
	if (del == 1 && v1.b > 0.5) {
		c = under_tack * mix(0.80, 1.06, smoothstep(0.02, 0.24, l));
		skimmer = 0.0;
		genom = 0.10;
		for (int k = 0; k < 3; k++) { // tre rader fjädrar som överlappar varandra
			float r = fract(UV.x * 44.0 + 0.5 * float(k)) * 2.0 - 1.0, d = v1.g - (0.40 + 0.265 * float(k) - 0.055 * r * r);
			c *= 1.0 - 0.20 * step(0.0, d) * exp(-d * 26.0) - 0.05 * smoothstep(-0.05, 0.0, d) * step(d, 0.0);
			if (k == 2) {
				c = mix(c, under_penna * 1.25, smoothstep(-0.004, 0.010, d));
				genom += 0.28 * step(0.0, d);
			}
		}
	} else if (del == 2) {
		if (bak) {
			c = mix(under_penna * (0.82 + 1.2 * l), c, smoothstep(0.32, 0.55, l));
			skimmer = 0.0;
			glans = 0.16;
		}
		genom = 0.42;
	} else if (del == 3) {
		genom = 0.30;
	} else if (del == 4) { // näbben: horn med en tunn hinna
		glans = 0.42;
		skarp = 34.0;
	} else if (del == 5) {
		float r = sin(v1.r * 1.7593);
		c = mix(vec3(0.0012), iris.rgb * mix(1.0, 0.55, smoothstep(iris.a, 0.80, r)), smoothstep(iris.a - 0.05, iris.a + 0.03, r));
		c = mix(c, vec3(0.006), smoothstep(0.78, 0.84, r));
		skimmer = 0.0;
		glans = 2.4;
		skarp = 260.0;
	} else if (del == 6) {
		glans = 0.30;
		skarp = 22.0;
	}
	float s = dot(n, sol_rikt), nv = clamp(dot(n, v), 0.0, 1.0), nh = max(dot(n, normalize(v + sol_rikt)), 0.0), i = inne(wp);
	vec3 so = sol_farg * (1.0 - 0.85 * i), sken = ljuset(reflect(-v, n), i);
	float dun = del == 0 || del == 1 ? 0.30 : 0.16; // ljuset letar sig in bland kroppens mjuka fjädrar
	vec3 ut = c * (ljuset(n, i) * mix(0.35, 1.0, ao) * 1.05 + so * max(s * (1.0 - dun) + dun, 0.0) * mix(0.45, 1.0, ao) + flamljus(wp, n));
	ut += c * vec3(1.10, 0.92, 0.74) * so * max(-s, 0.0) * genom;
	ut += (so * pow(nh, skarp) * step(0.0, s) + sken * (0.04 + 0.5 * pow(1.0 - nv, 4.0))) * glans * mix(0.5, 1.0, ao);
	if (skimmer > 0.01) {
		vec3 f = del == 2 ? mix(spegel_b, spegel_a, smoothstep(0.30, 0.85, nv)) : mix(skimmer_b, skimmer_a, smoothstep(0.22, 0.72, nv));
		float n2 = nh * nh, n6 = n2 * n2 * n2;
		ut += f * skimmer * (sken * 0.17 + so * (n6 * 0.20 + n6 * n6 * n6 * 0.24) * smoothstep(-0.05, 0.3, s)) * mix(0.4, 1.0, ao);
	}
	if (del == 5) { // det som gör att blicken lever
		ut += (0.25 + sken * 0.5) * smoothstep(0.972, 0.988, dot(reflect(-v, n), normalize(v + vec3(0.20, 0.62, 0.0))));
	}
	ALBEDO = ton(mix(ut, dim.rgb, dim.a));
}
