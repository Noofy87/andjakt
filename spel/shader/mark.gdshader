shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;
// Ängen, stigen ner till vattnet och den blöta kanten.
#include "ljus.gdshaderinc"
#include "skugga.gdshaderinc"
uniform sampler2D gras : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D lera : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform sampler2D ring : filter_linear, repeat_enable;
uniform vec3 grasfarg = vec3(1.0);
varying vec3 wp;
varying vec3 ljus;
varying vec4 yta;
varying vec4 dim;

void vertex() {
	wp = VERTEX;
	if (rummet.x > 0.5) {
		wp.z = min(wp.z, rummet.y - 0.15);
		VERTEX = wp;
	}
	yta = vec4(CUSTOM1.rgb, CUSTOM0.a);
	vec3 d = wp - CAMERA_POSITION_WORLD;
	ljus = himlen(NORMAL) * yta.a + sol_farg * max(dot(NORMAL, sol_rikt), 0.0) * yta.a * 0.9 + flamljus(wp, NORMAL);
	dim = vec4(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb, dimmigt(CAMERA_POSITION_WORLD, wp));
}
void fragment() {
	vec3 a = lin(texture(gras, wp.xz * 0.58).rgb), b = lin(texture(lera, wp.zx * 0.55).rgb);
	float stor = textureLod(gras, wp.xz * 0.047 + 0.3, 5.5).g; // stora fläckar, så att upprepningen inte syns
	a = mix(vec3(dot(a, vec3(0.30, 0.65, 0.05))), a, 0.6) * 3.6 * grasfarg * (0.25 + stor * 2.9);
	a *= mix(vec3(0.86, 0.95, 0.9), vec3(1.16, 1.03, 0.85), yta.g);
	float m = clamp((yta.r - 0.55 + (stor - 0.25) * 2.5 + (b.r - a.g) * 3.0) * 2.4 + 0.5, 0.0, 1.0);
	b = mix(vec3(dot(b, vec3(0.3, 0.55, 0.15))), b, 0.7) * mix(1.75, 0.6, yta.b);
	vec3 c = mix(a, b, m) * ljus * klotskugga(wp, sol_rikt, 0.55);
	ALBEDO = ton(mix(c, dim.rgb, dim.a));
}
