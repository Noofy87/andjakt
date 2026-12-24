shader_type spatial;
render_mode unshaded, blend_mix, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;
// Vassens spegelbild. Korten står upp och ner under vattnet och läggs på vattenytans djup, var för sig för varje öga.
#include "vaxt.gdshaderinc"
uniform sampler2D vagor : filter_linear_mipmap, repeat_enable;
varying vec3 yta;
varying flat vec4 rut;

void vertex() {
	vec4 r;
	vec2 uv;
	vec3 p = vaxt_plats(VERTEX, INSTANCE_CUSTOM, MODEL_MATRIX, uv, r);
	UV = uv;
	rut = r;
	vec3 n = normalize(vec3(-MODEL_MATRIX[3].x, 0.3, -MODEL_MATRIX[3].z));
	vec3 v = (VIEW_MATRIX * vec4(p, 1.0)).xyz, up = VIEW_MATRIX[1].xyz, p0 = (VIEW_MATRIX * vec4(0.0, VATTEN_Y, 0.0, 1.0)).xyz;
	float s = dot(p0 - EYE_OFFSET, up) / min(dot(v - EYE_OFFSET, up), -0.01);
	vec3 q = EYE_OFFSET + s * (v - EYE_OFFSET);
	yta = (INV_VIEW_MATRIX * vec4(q, 1.0)).xyz;
	vec3 d = yta - CAMERA_POSITION_WORLD;
	float sn = clamp(-d.y / length(d), 0.02, 1.0);
	float f = 0.02 + 0.92 * pow(1.0 - sn, 5.0);
	vec3 lj = pow(kortljus(n) / kortljus(normalize(vec3(0.0, 0.05, 1.0))), vec3(0.36));
	vf = sqrt(COLOR.rgb) * clamp(lj, vec3(0.62), vec3(1.4)) * pow(clamp(f * 1.25, 0.0, 0.9), 0.45);
	dim = vec4(ton(textureLod(ring, vec2(riktning(d), 0.5), 0.0).rgb), dimmigt(CAMERA_POSITION_WORLD, yta));
	vec4 c = PROJECTION_MATRIX * vec4(v, 1.0), cq = PROJECTION_MATRIX * vec4(q, 1.0);
	c.z = (cq.z / cq.w + 0.00004) * c.w;
	POSITION = c;
	VERTEX = v;
}
void fragment() {
	vec2 l = texture(vagor, yta.xz * 0.37 + vinden.xy * vinden.w * 0.045).xy - 0.5;
	l += texture(vagor, yta.zx * 0.13 + vinden.yx * vinden.w * 0.02).zw - 0.5;
	vec2 uv = clamp(UV + l * vec2(0.16, 0.30) * rut.zw, rut.xy + 0.002, rut.xy + rut.zw - 0.002);
	vec4 t = texture(atlas, uv);
	ALBEDO = mix(t.rgb * vf + 0.010, dim.rgb, dim.a);
	ALPHA = t.a * 0.86;
}
