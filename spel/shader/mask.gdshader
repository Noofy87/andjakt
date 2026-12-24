shader_type spatial;
render_mode unshaded, blend_mul, depth_draw_never, cull_disabled, shadows_disabled, fog_disabled;
// Genomsikt: väggen. Allt som ligger bakom den blir genomskinligt, så att det riktiga rummet syns.
void fragment() {
	ALBEDO = vec3(0.0);
	ALPHA = 0.0;
}
