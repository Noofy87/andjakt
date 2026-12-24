// Hundens 32 leder. Varje hörn följer högst två av dem.
uniform vec4 ben[96];
void led(vec4 c0, vec3 p, vec3 n, out vec3 ut_p, out vec3 ut_n) {
	int a = int(c0.r * 255.0 + 0.5) * 3, b = int(c0.g * 255.0 + 0.5) * 3;
	if (a == 12 && b >= 90) { // huden över ett helt stängt öga ligger gömd inne i ögat tills locket är nere
		float s = dot(vec3(ben[b].y, ben[b + 1].y, ben[b + 2].y), vec3(ben[12].y, ben[13].y, ben[14].y));
		p = mix(vec3(p.x < 0.0 ? -0.0315 : 0.0315, 0.6520, -0.4055), p, smoothstep(0.55, 0.38, s));
	}
	vec4 r0 = mix(ben[b], ben[a], c0.b), r1 = mix(ben[b + 1], ben[a + 1], c0.b), r2 = mix(ben[b + 2], ben[a + 2], c0.b), q = vec4(p, 1.0);
	ut_p = vec3(dot(r0, q), dot(r1, q), dot(r2, q));
	ut_n = vec3(dot(r0.xyz, n), dot(r1.xyz, n), dot(r2.xyz, n));
}
