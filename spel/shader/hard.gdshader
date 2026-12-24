shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;
// Tomhylsor, skärvor och lerduvor.
#include "ljus.gdshaderinc"
uniform sampler2D ring : filter_linear, repeat_enable;
uniform vec3 nyans = vec3(1.0);
uniform float instans = 1.0; // 1 = färgen kommer från instansen
varying vec3 wp;
varying vec3 wn;
varying vec3 c;
varying float ao;
varying vec4 dim;

void vertex() {
	wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
	wn = mat3(MODEL_MATRIX) * NORMAL;
	c = CUSTOM1.rgb * CUSTOM1.rgb * nyans * mix(vec3(1.0), COLOR.rgb, instans);
	ao = CUSTOM0.a;
	vec3 d = wp - CAMERA_POSITION_WORLD;
	dim = vec4(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb, dimmigt(CAMERA_POSITION_WORLD, wp));
}
void fragment() {
	vec3 n = normalize(wn), v = normalize((INV_VIEW_MATRIX * vec4(VIEW, 0.0)).xyz), h = normalize(v + sol_rikt);
	vec3 ut = c * (ljuset(n, inne(wp)) * ao + sol_farg * max(dot(n, sol_rikt), 0.0) * (1.0 - 0.8 * inne(wp)) + flamljus(wp, n)) + sol_farg * pow(max(dot(n, h), 0.0), 40.0) * 0.35;
	ALBEDO = ton(mix(ut, dim.rgb, dim.a));
}
