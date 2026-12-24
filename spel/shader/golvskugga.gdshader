shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, shadows_disabled, fog_disabled;
// Skuggor på det riktiga golvet i genomsikt.
#include "ljus.gdshaderinc"
#include "skugga.gdshaderinc"
varying vec3 wp;
void vertex() {
	wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
}
void fragment() {
	float s = klotskugga(wp, normalize(vec3(0.25, 1.0, 0.18)), 0.75);
	ALBEDO = vec3(0.0);
	ALPHA = clamp((1.0 - s) * 0.72, 0.0, 0.8);
}
