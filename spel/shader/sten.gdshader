shader_type spatial;
render_mode unshaded, shadows_disabled, fog_disabled;
#include "ljus.gdshaderinc"
uniform sampler2D farg : source_color, filter_linear_mipmap, repeat_enable;
uniform sampler2D ring : filter_linear, repeat_enable;
varying vec3 ljus;
varying vec4 dim;

void vertex() {
	vec3 p = VERTEX;
	if (rummet.x > 0.5) {
		p.z = min(p.z, rummet.y - 0.15);
		VERTEX = p;
	}
	vec3 d = p - CAMERA_POSITION_WORLD;
	float ao = CUSTOM0.a;
	ljus = max(himlen(NORMAL) * 1.25, vec3(0.13, 0.125, 0.12)) * ao + sol_farg * max(dot(NORMAL, sol_rikt), 0.0) * smoothstep(0.2, 0.7, ao) + flamljus(p, NORMAL);
	ljus *= mix(0.55, 1.0, smoothstep(VATTEN_Y, VATTEN_Y + 0.14, p.y)); // blött längst ner
	dim = vec4(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb, dimmigt(CAMERA_POSITION_WORLD, p));
}
void fragment() {
	ALBEDO = ton(mix(lin(texture(farg, UV).rgb) * ljus, dim.rgb, dim.a));
}
