shader_type spatial;
render_mode unshaded, blend_premul_alpha, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled, skip_vertex_transform;
// Laserpricken och träffmarkeringen: en ring eller prick som alltid vetter mot ögat.
uniform vec4 farg = vec4(1.0, 0.12, 0.06, 1.0);
uniform float ihalig = 0.0;
uniform float lyser = 1.0;
void vertex() {
	vec3 o = MODEL_MATRIX[3].xyz, z = normalize(CAMERA_POSITION_WORLD - o), x = normalize(cross(vec3(0.0, 1.0, 0.001), z)), y = cross(z, x);
	VERTEX = (VIEW_MATRIX * vec4(o + (x * VERTEX.x + y * VERTEX.y) * length(MODEL_MATRIX[0].xyz), 1.0)).xyz;
}
void fragment() {
	float r = length(UV * 2.0 - 1.0), w = fwidth(r);
	float a = mix(smoothstep(1.0, 0.0, r), smoothstep(1.0, 1.0 - w * 1.5, r) * smoothstep(0.74 - w * 1.5, 0.74, r), ihalig) * farg.a;
	ALBEDO = farg.rgb * a;
	ALPHA = a * (1.0 - lyser);
}
