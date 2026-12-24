shader_type spatial;
render_mode unshaded, cull_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;
// Gräset närmast spelaren: riktiga strån som rör sig i vinden och viker undan för hunden.
#include "ljus.gdshaderinc"
uniform vec3 farg = vec3(0.125, 0.205, 0.046);
uniform vec3 torrfarg = vec3(0.36, 0.28, 0.115);
uniform float torrt = 0.0; // hösten: allt blir torrare
uniform vec4 hund = vec4(0.0, 0.0, 0.0, 0.0); // var hunden går, w = hur bred den är
uniform vec4 hund2 = vec4(0.0, 0.0, 0.0, 0.0);
varying vec3 f;

void vertex() {
	vec4 w = MODEL_MATRIX * vec4(VERTEX, 1.0);
	vec3 rot = MODEL_MATRIX[3].xyz, p = w.xyz;
	float h = UV.y, hojd = max(p.y - rot.y, 0.0);
	p += vind_vid(rot, INSTANCE_CUSTOM.y) * hojd * h * 0.34;
	for (int i = 0; i < 2; i++) { // trampas ner av hunden
		vec4 q = i == 0 ? hund : hund2;
		vec2 d = p.xz - q.xz;
		float l = length(d), t = q.w * (1.0 - smoothstep(0.10, 0.34, l));
		p.xz += d / max(l, 0.03) * t * hojd * 0.7;
		p.y = mix(p.y, rot.y + hojd * 0.25, t * 0.8);
	}
	if (rummet.x > 0.5 && rot.z > rummet.y - 0.2) {
		p = rot - vec3(0.0, 9.0, 0.0);
	}
	vec3 n = normalize(mat3(MODEL_MATRIX) * NORMAL), v = normalize(CAMERA_POSITION_WORLD - p);
	float ao = CUSTOM0.a * INSTANCE_CUSTOM.w, sol = dot(n, sol_rikt);
	vec3 bas = mix(farg, torrfarg, max(CUSTOM1.g, torrt * fract(INSTANCE_CUSTOM.y * 7.3 + CUSTOM1.r * 3.1)));
	bas *= CUSTOM1.r * 1.25 * COLOR.r * mix(vec3(0.75, 0.80, 0.8), vec3(1.25, 1.18, 1.0), h);
	float genom = pow(max(dot(-v, sol_rikt), 0.0), 3.0); // solen lyser igenom stråna
	vec3 l = himlen(n) * ao + sol_farg * ao * (max(sol * 0.6 + 0.4, 0.0) * 0.62 + genom * 0.9 * h) + flamljus(p, n) * 0.5;
	f = ton(bas * l * 1.15);
	VERTEX = (VIEW_MATRIX * vec4(p, 1.0)).xyz;
}
void fragment() {
	ALBEDO = f;
}
