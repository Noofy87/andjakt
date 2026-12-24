shader_type spatial;
render_mode unshaded, cull_disabled, shadows_disabled, fog_disabled;
// Himlen och skogsbrynet. Kupolen är 88 meter stor och står stilla i världen, så att skogen rör sig rätt när man lutar sig.
uniform sampler2D bild : source_color, filter_linear, repeat_enable;

void vertex() {
	vec4 c = PROJECTION_MATRIX * MODELVIEW_MATRIX * vec4(VERTEX, 1.0);
	c.z = CLIP_SPACE_FAR * c.w * 0.999995; // alltid längst bort
	POSITION = c;
}
void fragment() {
	ALBEDO = texture(bild, UV).rgb;
}
