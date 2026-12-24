shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled, skip_vertex_transform;
// Skvätts kropp: varje strå är utlagt i kroppens karta (kod/bygge/skvatt.cpp). Fjärde kanalen är hur högt stråna når.
#include "ljus.gdshaderinc"
#include "hundben.gdshaderinc"
#include "palsljus.gdshaderinc"
uniform sampler2D karta : filter_linear_mipmap;

void vertex() {
	vec3 p, n, t, x;
	led(CUSTOM0, VERTEX, NORMAL, p, n);
	led(CUSTOM0, VERTEX, CUSTOM1.rgb * 2.0 - 1.0, x, t);
	vec3 wp = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
	PALSLJUS(wp, normalize(mat3(MODEL_MATRIX) * n), normalize(mat3(MODEL_MATRIX) * t), mix(0.22, 1.0, CUSTOM0.a) * mix(1.0, 0.86, smoothstep(0.0, 0.3, CUSTOM1.a)));
	VERTEX = (VIEW_MATRIX * vec4(wp, 1.0)).xyz;
}
void fragment() {
	vec4 k = texture(karta, UV);
	ALBEDO = ton(palsfarg(lin(k.rgb), k.a));
}
