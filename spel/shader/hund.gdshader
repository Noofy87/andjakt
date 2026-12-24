shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled, skip_vertex_transform;
// Skvätts nos, tänder, tunga, ögon, klor och halsduk. Delen står i färgens fjärde tal.
#include "ljus.gdshaderinc"
#include "hundben.gdshaderinc"
uniform float blot = 0.0;
uniform float tunga = 0.0; // 0 inne i munnen, 1 långt ute
varying vec3 wp;
varying vec3 wn;
varying vec3 vila; // läget i vila, för ytans små knottror
varying vec3 blick; // ögat: mot betraktaren, sett från ögat
varying vec4 v1;
varying float ao;
varying flat int del;

// Tungan följer en bana: fram över tänderna, runt läppen och sedan rakt ner.
void tungan(inout vec3 p, inout vec3 n) {
	float s = max(-0.392 - p.z, 0.0), l = s * mix(0.94, 1.60, tunga), fram = 0.0860, r = 0.0095, h = (p.y - 0.5643) * mix(1.0, 0.85, tunga);
	float a = clamp((l - fram) / r, 0.0, mix(0.5, 1.52, smoothstep(0.1, 0.5, tunga))), rest = max(l - fram - a * r, 0.0), ca = cos(a), sa = sin(a);
	float upp = 0.0092 * smoothstep(0.0, 0.35, tunga) * smoothstep(0.02, fram, l); // över framtänderna
	vec2 c = vec2(0.5643 + upp - r + r * ca - rest * sa, -0.392 - min(l, fram) - r * sa - rest * ca);
	p = vec3(p.x * mix(1.0, 1.18, tunga * smoothstep(0.02, 0.07, s)), c + vec2(ca, -sa) * h);
	p.y += abs(p.x) * abs(p.x) * 14.0 * tunga * ca; // kanterna viker sig uppåt
	n = vec3(n.x, n.y * ca + n.z * sa, n.z * ca - n.y * sa);
}
void vertex() {
	vec3 p, n, p0 = VERTEX, n0 = NORMAL;
	del = int(CUSTOM1.a * 255.0 + 0.5);
	if (del == 4) {
		tungan(p0, n0);
	}
	led(CUSTOM0, p0, n0, p, n);
	wp = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * n;
	vila = VERTEX;
	v1 = CUSTOM1;
	ao = del == 4 ? mix(CUSTOM0.a, 1.0, smoothstep(0.46, 0.49, -p0.z)) : CUSTOM0.a;
	blick = vec3(0.0);
	if (del == 5) {
		vec3 x, ex, ey, ez, v = CAMERA_POSITION_WORLD - wp;
		led(CUSTOM0, VERTEX, vec3(1.0, 0.0, 0.0), x, ex);
		led(CUSTOM0, VERTEX, vec3(0.0, 1.0, 0.0), x, ey);
		led(CUSTOM0, VERTEX, vec3(0.0, 0.0, 1.0), x, ez);
		mat3 m = mat3(MODEL_MATRIX);
		blick = vec3(dot(v, m * ex), dot(v, m * ey), dot(v, m * ez));
	}
	VERTEX = (VIEW_MATRIX * vec4(wp, 1.0)).xyz;
}
void fragment() {
	vec3 n = normalize(wn), v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz), c = v1.rgb * v1.rgb;
	float gl = 0.05, sk = 14.0, skugga = ao;
	if (del == 1) { // nos, tänder, klor: läder och horn
		vec3 q = vila * 3100.0;
		q += 1.4 * sin(q.yzx * 0.41 + vec3(1.0, 2.0, 3.0));
		n = normalize(n + cos(q) * (sin(q.yzx) + sin(q.zxy)) * 0.075 * step(c.r, 0.2) * clamp(1.6 - length(fwidth(vila)) * 1500.0, 0.0, 1.0));
		gl = 0.9;
		sk = 38.0;
	} else if (del == 4) { // tungan: våt, med fina knottror
		vec3 q = vila * 4300.0;
		q += 1.7 * sin(q.zxy * 0.37 + vec3(0.0, 2.0, 4.0));
		float nara = clamp(1.6 - length(fwidth(vila)) * 2200.0, 0.0, 1.0);
		n = normalize(n + cos(q) * (sin(q.yzx) + sin(q.zxy)) * 0.085 * nara);
		c *= 0.94 + 0.10 * sin(q.x) * sin(q.z) * nara;
		gl = 0.7;
		sk = 60.0;
	} else if (del == 5) { // ögat: regnbågshinnan ligger en bit in bakom den klara hornhinnan
		vec3 o = normalize(v1.rgb * 2.0 - 1.0); // riktningen i ögat
		vec3 in_ = refract(-normalize(blick), o, 0.75);
		vec2 h = o.xy * 1.07 + in_.xy * max(-0.73 - o.z * 1.07, 0.0) / max(in_.z, 0.3);
		float r = length(h), ro = length(o.xy), w = atan(h.y, h.x), stral = sin(w * 41.0) * 0.5 + sin(w * 67.0 + 2.0) * 0.3 + sin(w * 23.0 + 1.0) * 0.4;
		vec3 iris = mix(vec3(0.105, 0.043, 0.012), vec3(0.032, 0.012, 0.005), smoothstep(0.36, 0.72, r)) * (0.88 + 0.22 * stral * smoothstep(0.32, 0.42, r));
		iris *= 1.0 - 0.80 * smoothstep(0.69, 0.78, r);
		c = mix(vec3(0.0008), iris, smoothstep(0.325, 0.365, r));
		vec3 vitt = mix(vec3(0.17, 0.125, 0.10), vec3(0.05, 0.024, 0.019), smoothstep(0.82, 0.95, ro)); // hundens ögonvita syns bara i vrårna
		c = o.z > 0.0 ? vitt : mix(c, vitt, smoothstep(0.765, 0.81, r));
		skugga = mix(1.0, 0.22, smoothstep(0.10, 0.50, o.y)) * mix(1.0, 0.50, smoothstep(0.55, 0.85, abs(o.x))); // locket skuggar
		gl = 3.0;
		sk = 420.0;
	} else if (del == 6) { // bomullstyg med tryckta prickar, sydd fåll och väv som bara syns på nära håll
		c = vec3(0.500, 0.225, 0.026);
		vec2 q = UV * 5.4;
		q.x += 0.5 * mod(floor(q.y), 2.0);
		float ruta = length(fwidth(UV)), f = fwidth(q.x) + fwidth(q.y), d = length(fract(q) - 0.5);
		c = mix(c, vec3(0.62, 0.56, 0.44), (1.0 - smoothstep(0.150 - f * 0.5, 0.150 + f * 0.5, d)) * clamp(1.4 - f * 1.6, 0.0, 1.0));
		float fall = v1.r * 20.0; // millimeter till kanten
		c *= 1.0 - 0.30 * smoothstep(1.2, 0.0, abs(fall - 7.0)) * step(0.5, fract((UV.x + UV.y) * 28.0)) - 0.18 * smoothstep(7.2, 6.6, fall);
		vec2 tr = sin(UV * 1050.0); // trådarna, 0,6 mm
		n = normalize(n + vec3(tr.x, tr.y, tr.x * tr.y) * 0.16 * clamp(1.5 - ruta * 420.0, 0.0, 1.0));
		c *= 1.0 + 0.10 * tr.x * tr.y * clamp(1.5 - ruta * 420.0, 0.0, 1.0);
		gl = 0.02;
		sk = 6.0;
	}
	float s = dot(n, sol_rikt), nv = clamp(dot(n, v), 0.0, 1.0), i = inne(wp);
	vec3 h = normalize(v + sol_rikt), him = ljuset(n, i), so = sol_farg * (1.0 - 0.85 * i);
	vec3 ut = c * (him * mix(0.3, 1.0, skugga) + so * max(s * 0.85 + 0.15, 0.0) * mix(0.4, 1.0, skugga));
	vec3 r = reflect(-v, n);
	if (del == 5) { // hornhinnan speglar himlen svagt, men inte det som locket skymmer
		float fri = smoothstep(0.42, 0.10, v1.g * 2.0 - 1.0);
		ut += so * pow(max(dot(n, h), 0.0), sk) * 2.0 + ljuset(r, i) * (0.018 + 0.45 * pow(1.0 - nv, 5.0)) * fri;
		ut += (0.25 + him * 0.5) * smoothstep(0.980, 0.992, dot(r, normalize(v + vec3(0.20, 0.62, 0.0)))); // det som gör att blicken lever
	} else {
		ut += (so * pow(max(dot(n, h), 0.0), sk) + ljuset(r, i) * (0.035 + 0.5 * pow(1.0 - nv, 5.0))) * gl * 0.6 * mix(ao, 1.0, 0.4);
	}
	ut += c * flamljus(wp, n);
	ALBEDO = ton(ut);
}
