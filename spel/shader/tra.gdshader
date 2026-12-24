shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;
// Bryggan, karmen och lådan: väderbitet trä med ådring som fångar ljuset.
#include "ljus.gdshaderinc"
#include "skugga.gdshaderinc"
uniform sampler2D farg : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D yta : filter_linear_mipmap_anisotropic, repeat_enable; // lutning (RG), matthet (B)
uniform float skala = 1.0;
uniform vec3 nyans = vec3(1.0);
uniform float blott = 0.0;
uniform float minst = 0.0; // det som står i motljus blir aldrig helt svart
varying vec3 wp;
varying vec3 wn;
varying vec4 v1;

void vertex() {
	wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wn = normalize(mat3(MODEL_MATRIX) * NORMAL);
	v1 = vec4(CUSTOM1.rgb, CUSTOM0.a);
	UV *= skala;
}
void fragment() {
	vec3 t = texture(yta, UV).rgb;
	vec2 l = (t.rg - 0.5) * 2.2;
	vec3 n = normalize(wn), p1 = dFdx(wp), p2 = dFdy(wp);
	vec2 u1 = dFdx(UV), u2 = dFdy(UV);
	vec3 a = cross(p2, n), b = cross(n, p1);
	vec3 tx = a * u1.x + b * u2.x, ty = a * u1.y + b * u2.y;
	float s = inversesqrt(max(max(dot(tx, tx), dot(ty, ty)), 1e-12));
	n = normalize(n + (tx * l.x - ty * l.y) * s);
	vec3 v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz), h = normalize(v + sol_rikt);
	vec3 c = lin(texture(farg, UV).rgb) * nyans * v1.rgb;
	float sk = klotskugga(wp, sol_rikt, 0.55), sol = max(dot(n, sol_rikt), 0.0) * smoothstep(0.35, 0.75, v1.a), i = inne(wp);
	sol *= 1.0 - 0.85 * i;
	vec3 him = ljuset(n, i);
	vec3 lj = max(him, vec3(minst)) * v1.a + sol_farg * sol + flamljus(wp, n);
	float matt = t.b, bl = pow(max(dot(n, h), 0.0), mix(90.0, 12.0, matt)) * (1.0 - matt) * 0.9;
	float fr = pow(1.0 - clamp(dot(n, v), 0.0, 1.0), 5.0) * (1.0 - matt * 0.75);
	ALBEDO = ton((c * lj + sol_farg * sol * bl + himlen(reflect(-v, n)) * fr * 0.35 * v1.a) * sk);
}
