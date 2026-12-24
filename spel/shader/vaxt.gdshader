shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;
#include "vaxt.gdshaderinc"

varying float fot; // 0 vid marken: gräset tonar ner i ängen

void vertex() {
	vec4 r;
	vec2 uv;
	vec3 p = vaxt_plats(VERTEX, INSTANCE_CUSTOM, MODEL_MATRIX, uv, r);
	UV = uv;
	vec3 d = p - CAMERA_POSITION_WORLD, n = normalize(vec3(-MODEL_MATRIX[3].x, 0.3, -MODEL_MATRIX[3].z));
	// bilderna är ljussatta för den som tittar rakt fram. Träden är redan gjorda för sitt håll
	vec3 f = INSTANCE_CUSTOM.z > 0.2 ? pow(kortljus(n) / kortljus(normalize(vec3(0.0, 0.05, 1.0))), vec3(0.36)) : vec3(1.0);
	vf = sqrt(COLOR.rgb) * clamp(f, vec3(0.62), vec3(1.4)) + flamljus(p, n) * 0.35;
	fot = INSTANCE_CUSTOM.z > 0.4 && INSTANCE_CUSTOM.z < 0.5 ? VERTEX.y * 3.2 + 0.02 : 1.0;
	dim = vec4(ton(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb), dimmigt(CAMERA_POSITION_WORLD, p));
	VERTEX = (VIEW_MATRIX * vec4(p, 1.0)).xyz;
}
void fragment() {
	vec4 t = texture(atlas, UV);
	ALBEDO = mix(t.rgb * vf, dim.rgb, dim.a);
	ALPHA = t.a * min(fot, 1.0);
}
