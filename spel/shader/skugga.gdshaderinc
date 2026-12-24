// Mjuka skuggor från hunden: kroppen är några klot som skymmer himlen och solen.
uniform vec4 klot[12]; // var och hur stort
uniform int klot_antal = 0;
uniform vec4 klot_mitt; // alla kloten ryms här

float klotskugga(vec3 p, vec3 s, float solens_del) {
	if (klot_antal == 0 || distance(p.xz, klot_mitt.xz) > klot_mitt.w) {
		return 1.0;
	}
	float himmel = 1.0, sol = 1.0;
	for (int i = 0; i < klot_antal; i++) {
		vec3 d = klot[i].xyz - p;
		float a = dot(d, d), r = klot[i].w, l = sqrt(a);
		himmel *= 1.0 - clamp(d.y / l, 0.0, 1.0) * min(1.0, r * r / a) * 0.85;
		float b = dot(d, s), h = length(d - s * b) - r; // solstrålens avstånd till klotet
		sol = min(sol, b > 0.0 ? smoothstep(-0.10, 1.0, h / max(b * 0.18, 0.02) * 0.5 + 0.15) : 1.0);
	}
	return mix(himmel, himmel * mix(1.0, sol, 0.85), solens_del);
}
