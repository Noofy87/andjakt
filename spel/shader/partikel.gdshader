shader_type spatial;
render_mode unshaded, blend_premul_alpha, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;
// Fjädrar, rök, plask och mynningsflamma. INSTANCE_CUSTOM: storlek, vridning, bild i kartan, 1 = lyser av sig självt.
#include "ljus.gdshaderinc"
uniform sampler2D karta : source_color, filter_linear_mipmap, repeat_disable;
varying vec3 wp;
varying vec4 f;
varying float lyser;

void vertex() {
	vec3 o = MODEL_MATRIX[3].xyz;
	float c = cos(INSTANCE_CUSTOM.y), s = sin(INSTANCE_CUSTOM.y), r = floor(INSTANCE_CUSTOM.z + 0.5);
	vec2 k = mat2(vec2(c, s), vec2(-s, c)) * VERTEX.xy * INSTANCE_CUSTOM.x * 2.0;
	vec3 z = normalize(CAMERA_POSITION_WORLD - o), x = normalize(cross(vec3(0.0, 1.0, 0.001), z)), y = cross(z, x);
	wp = o + x * k.x + y * k.y;
	UV = (vec2(mod(r, 4.0), floor(r / 4.0)) + clamp(UV, 0.004, 0.996)) * 0.25;
	lyser = INSTANCE_CUSTOM.w;
	float i = inne(o);
	vec3 l = ljuset(vec3(0.0, 0.8, 0.6), i) * 1.1 + sol_farg * 0.42 * (1.0 - 0.8 * i) + flamljus(o, z) * 0.35;
	f = vec4(COLOR.rgb * mix(l, vec3(3.2), lyser), COLOR.a);
	VERTEX = (VIEW_MATRIX * vec4(wp, 1.0)).xyz;
}
void fragment() {
	if (bakom_vaggen(wp, CAMERA_POSITION_WORLD)) {
		discard;
	}
	vec4 t = texture(karta, UV);
	float a = t.a * f.a;
	ALBEDO = ton(lin(t.rgb) * f.rgb) * a;
	ALPHA = a * (1.0 - lyser);
}
