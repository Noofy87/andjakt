shader_type spatial;
render_mode unshaded, blend_add, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;
// Lasersiktet och kulans spår: en tunn strimma mellan två punkter, alltid vänd mot ögat.
#include "ljus.gdshaderinc"
uniform vec3 fran;
uniform vec3 till;
uniform vec3 farg = vec3(1.0, 0.10, 0.05);
uniform float bredd = 0.0016;
uniform float styrka = 1.0;
varying vec3 wp;
void vertex() {
	vec3 p = mix(fran, till, UV.y), d = normalize(till - fran), v = CAMERA_POSITION_WORLD - p;
	vec3 s = normalize(cross(d, v));
	wp = p + s * (UV.x - 0.5) * (bredd + 0.0011 * length(v));
	VERTEX = (VIEW_MATRIX * vec4(wp, 1.0)).xyz;
}
void fragment() {
	if (bakom_vaggen(wp, CAMERA_POSITION_WORLD)) {
		discard;
	}
	float a = 1.0 - abs(UV.x * 2.0 - 1.0);
	ALBEDO = farg;
	ALPHA = a * styrka * mix(1.0, 0.25, UV.y);
}
