// Vass, gräs, buskar och träd på kort. Korten är skurna efter växtens form, böjs av vinden och ljussätts efter hur de står mot solen.
// INSTANCE_CUSTOM: x = vilken växt, y = slump, z = hur mjuk den är, w = höjd.
#include "ljus.gdshaderinc"
uniform sampler2D atlas : source_color, filter_linear_mipmap, repeat_disable;
uniform sampler2D ring : filter_linear, repeat_enable;
uniform vec4 ruta_uv[18];
uniform vec4 ruta_matt[18]; // bredd, höjd, mitt i sidled, botten
uniform vec4 kant[54]; // ytterkanterna på fem höjder
uniform float glesning = 0.0; // så stor del av korten ritas inte
varying vec3 vf;
varying vec4 dim;

vec3 kortljus(vec3 n) { // ljuset på en växt som man ser från hållet n
	float f = dot(n, sol_rikt), m = max(-dot(normalize(n.xz), sol_rikt.xz), 0.0);
	return himlen(n) * 1.05 + sol_farg * (max(f * 0.75 + 0.25, 0.0) * 0.55 + m * m * 0.40);
}
vec3 vaxt_plats(vec3 kort, vec4 inst, mat4 m, out vec2 uv, out vec4 ruta) {
	int k = clamp(int(inst.x + 0.5), 0, 17), j = int(kort.y * 4.0 + 0.5);
	vec4 kk = kant[k * 3 + j / 2];
	vec2 kx = (j % 2) == 0 ? kk.xy : kk.zw;
	float fx = mix(kx.x, kx.y, kort.x + 0.5);
	ruta = ruta_uv[k];
	uv = vec2(ruta.x + ruta.z * fx, ruta.y + ruta.w * (1.0 - kort.y));
	vec4 mt = ruta_matt[k] * step(glesning, inst.y);
	vec3 p = (m * vec4(mt.z + (fx - 0.5) * mt.x, mt.w + kort.y * mt.y, 0.0, 1.0)).xyz;
	float h = kort.y * kort.y * mt.y * abs(m[1].y) * inst.z;
	vec3 v = vind_vid(m[3].xyz, inst.y) * h * 0.11;
	v.y = -0.35 * dot(v.xz, v.xz) / max(h * 0.2, 0.05);
	return p + v;
}
