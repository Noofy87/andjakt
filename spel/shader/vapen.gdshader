shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;
// Vapnen, handskarna och patronerna. Metallen speglar den riktiga omgivningen, suddigare ju mattare ytan är.
#include "ljus.gdshaderinc"
uniform sampler2D spegel : filter_linear_mipmap, repeat_enable; // himlen runt om, i scenljus
uniform sampler2DArray ytor : source_color, filter_linear_mipmap_anisotropic, repeat_enable; // valnöt, läder, väv, kamouflage
uniform sampler2D gravyr : filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec4 ben[9]; // stommen, piporna, avtryckaren
uniform float avfyrad = 0.0; // hylsan är använd
varying vec3 wp;
varying vec3 wn;
varying vec4 v1;
varying float ao;
varying flat int del;

vec3 speglad(vec3 r, float matt) {
	float el = asin(clamp(r.y, -1.0, 1.0));
	return textureLod(spegel, vec2(riktning(r), 0.5 - el * 0.31830989), matt * 6.5).rgb;
}
vec3 glansstyrka(vec3 f0, float matt, float nv) { // Karis förenkling av GGX
	vec4 r = matt * vec4(-1.0, -0.0275, -0.572, 0.022) + vec4(1.0, 0.0425, 1.04, -0.04);
	float a = min(r.x * r.x, exp2(-9.28 * nv)) * r.x + r.y;
	vec2 ab = vec2(-1.04, 1.04) * a + r.zw;
	return f0 * ab.x + ab.y;
}
void vertex() {
	int a = int(CUSTOM0.r * 255.0 + 0.5) * 3;
	vec4 p = vec4(VERTEX, 1.0);
	VERTEX = vec3(dot(ben[a], p), dot(ben[a + 1], p), dot(ben[a + 2], p));
	NORMAL = vec3(dot(ben[a].xyz, NORMAL), dot(ben[a + 1].xyz, NORMAL), dot(ben[a + 2].xyz, NORMAL));
	wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * NORMAL;
	v1 = CUSTOM1;
	ao = CUSTOM0.a;
	del = int(CUSTOM1.a * 255.0 + 0.5);
}
void fragment() {
	vec3 n = normalize(wn), v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz), c = v1.rgb * v1.rgb, f0 = vec3(0.04);
	float matt = 0.5;
	vec2 lut = vec2(0.0); // ytans små lutningar, längs kartans två riktningar
	if (del == 0) { // blånerat stål
		f0 = vec3(0.150, 0.165, 0.205);
		c = vec3(0.006);
		matt = 0.24 + 0.10 * texture(gravyr, UV * 3.0).b;
	} else if (del == 1 || del == 11 || del == 13 || del == 14 || del == 16) { // mässing, gravyr, blankt, nysilver, färghärdat
		f0 = del == 1 || del == 11 ? vec3(0.88, 0.64, 0.30) : (del == 14 ? vec3(0.62, 0.61, 0.585) : vec3(0.72, 0.71, 0.68));
		matt = 0.22;
		if (del == 16) { // stål som härdats i benkol: blått, halmgult och brunt i moln
			vec2 q = UV * 88.0;
			q += 1.5 * sin(q.yx * 0.73 + vec2(0.4, 2.1)) + 0.5 * sin(q.yx * 2.3 + vec2(1.0, 0.0));
			float x = 0.5 + 0.5 * sin(q.x + 1.4 * sin(q.y * 1.3)), y = 0.5 + 0.5 * sin(q.y * 1.2 + 1.8 * sin(q.x * 0.7 + 1.0));
			f0 = mix(vec3(0.26, 0.33, 0.45), vec3(0.56, 0.44, 0.27), smoothstep(0.45, 0.95, x));
			f0 = mix(f0, vec3(0.27, 0.17, 0.15), 0.8 * smoothstep(0.58, 0.95, y));
		}
		if (del >= 11 && del != 13) {
			vec3 g = texture(gravyr, UV * 9.0).rgb;
			lut = (g.rg - 0.5) * (del == 16 ? 1.3 : 2.0);
			f0 *= 0.45 + 0.75 * g.b;
			matt = 0.30;
		}
		c = vec3(0.0);
		f0 *= 0.75 + 0.25 * ao;
	} else if (del == 2 || del == 15) { // oljad valnöt
		c = lin(texture(ytor, vec3(UV * vec2(2.6, 6.5), 0.0)).rgb);
		matt = 0.34;
		if (del == 15) { // nätskärning: små spetsiga rutor skurna i träet, innanför en skarp kant
			float d = (min(min(v1.r, v1.g), v1.b) - 0.5) * 0.10, fd = fwidth(d) + 1e-5; // meter innanför kanten
			vec2 q = vec2(UV.x * 0.36 + UV.y, UV.x * 0.36 - UV.y) * 760.0, w = fract(q) - 0.5;
			float nara = clamp(1.7 - 2.2 * max(fwidth(q.x), fwidth(q.y)), 0.0, 1.0), inne_ = smoothstep(-fd, fd, d - 0.0011);
			vec2 g = abs(w.x) > abs(w.y) ? vec2(sign(w.x), 0.0) : vec2(0.0, sign(w.y));
			lut = vec2(0.36 * (g.x + g.y), g.x - g.y) * 0.55 * nara * inne_;
			c *= mix(1.0, mix(0.66, 1.0 - 1.1 * max(abs(w.x), abs(w.y)) + 0.12, nara), inne_);
			c *= 1.0 - 0.6 * smoothstep(-fd, fd, d) * (1.0 - inne_);
			matt = mix(0.34, 0.46, inne_);
		}
	} else if (del == 18) { // vasskamouflage på syntet
		c = lin(texture(ytor, vec3(UV * 3.6, 3.0)).rgb);
		matt = 0.60;
	} else if (del == 3) { // emalj
		c *= 1.05;
		matt = 0.10;
	} else if (del == 4) {
		matt = 0.75;
	} else if (del == 5) { // pärlan man siktar med lyser lite av sig själv
		c = v1.rgb * 1.2;
		matt = 0.25;
	} else if (del == 6) {
		c = vec3(0.012);
		matt = 0.42;
	} else if (del == 7) {
		matt = 0.38;
	} else if (del == 8) { // läder
		c *= lin(texture(ytor, vec3(UV * 7.0, 1.0)).rgb) * 4.4;
		matt = 0.55;
	} else if (del == 9) {
		c *= lin(texture(ytor, vec3(UV * 9.0, 2.0)).rgb) * 4.6;
		matt = 0.85;
	} else if (del == 10) {
		c = vec3(0.85);
	} else if (del == 12) {
		c = vec3(0.002);
		f0 = vec3(0.01);
	}
	if (lut != vec2(0.0)) {
		vec3 p1 = dFdx(wp), p2 = dFdy(wp);
		vec2 u1 = dFdx(UV), u2 = dFdy(UV);
		vec3 a = cross(p2, n), b = cross(n, p1), tx = a * u1.x + b * u2.x, ty = a * u1.y + b * u2.y;
		n = normalize(n + (tx * lut.x + ty * lut.y) * inversesqrt(max(max(dot(tx, tx), dot(ty, ty)), 1e-14)));
	}
	float nv = clamp(dot(n, v), 0.02, 1.0), s = max(dot(n, sol_rikt), 0.0);
	float i = inne(wp);
	vec3 r = reflect(-v, n), so = sol_farg * (1.0 - 0.85 * i) * smoothstep(0.15, 0.6, ao);
	vec3 him = ljuset(n, i), re = mix(speglad(r, matt), rumsljus(r) * (0.6 + 0.9 * smoothstep(-0.1, 0.8, r.y)), i * 0.7);
	float oc = clamp(pow(nv + ao, exp2(-16.0 * matt - 1.0)) - 1.0 + ao, 0.0, 1.0);
	vec3 h = normalize(v + sol_rikt);
	float a2 = max(matt * matt, 0.012), nh = max(dot(n, h), 0.0), q = nh * nh * (a2 * a2 - 1.0) + 1.0;
	float d = a2 * a2 / (3.14159 * q * q);
	vec3 fl = flamljus(wp, n);
	vec3 ut = c * (him * ao + so * s + fl);
	ut += glansstyrka(f0, matt, nv) * (re * oc + so * min(d * s * 0.25 / max(matt, 0.1), 14.0) + fl * 0.6);
	if (del == 5) {
		ut += c * 0.35;
	}
	ut *= mix(1.0, 0.55, avfyrad * float(del == 7));
	ALBEDO = ton(ut);
}
