// Vingslag – ljuset i våtmarken. Alla ytor räknas på samma sätt som himlen och skogen är bakade, så att allt hör ihop.
//
// Motorns läge för headset räknar inte om färgrymden: en bild läses som den är sparad (sRGB) och ALBEDO visas som det är.
// Därför: lin() på bilder som ska belysas, och ton() ger det färdiga värdet för skärmen.
//
// Himlens ljus är sex färger (ett håll var), solen en riktning och en färg. Alla värden är redan exponerade: scenljus in i
// ton() ger bilden. Ytorna ritas utan motorns egna lampor.
global uniform vec3 sol_rikt; // mot solen
global uniform vec3 sol_farg;
global uniform vec3 him_0; // +x
global uniform vec3 him_1; // -x
global uniform vec3 him_2; // +y
global uniform vec3 him_3; // -y
global uniform vec3 him_4; // +z
global uniform vec3 him_5; // -z
global uniform vec4 dimman; // luftens dis, markdimman, dess höjd, styrka
global uniform vec4 vinden; // riktning (x, z), styrka, tid
global uniform vec4 blixten; // mynningsflamman: var och hur stark
global uniform vec4 rummet; // genomsikt: 1 = på, väggens z, öppningens halva bredd, golvets höjd

const float VATTEN_Y = -0.52;
const float OGA_Y = 1.58;

vec3 lin(vec3 c) { // sRGB till linjärt, fel under 0,002
	return c * (c * (c * 0.305306011 + 0.682171111) + 0.012522878);
}
vec3 ton(vec3 x) { // samma kurva som landskapet är bakat med (ACES och sRGB) i ett steg, fel under 0,004
	vec3 s = sqrt(max(x, vec3(0.0)));
	return clamp((5.9426 * x - 0.1037 * s) / (5.9593 * x - 0.5305 * s + 1.0), 0.0, 1.0);
}
vec3 ton_bak(vec3 y) { // från bild tillbaka till scenljus
	y = min(lin(y), vec3(0.985));
	vec3 a = 2.51 - 2.43 * y, b = 0.03 - 0.59 * y;
	return (sqrt(b * b + 0.56 * a * y) - b) / (2.0 * a);
}
vec3 himlen(vec3 n) { // ljuset från himlen och marken mot en yta som vetter åt n
	vec3 q = n * n;
	return q.x * (n.x > 0.0 ? him_0 : him_1) + q.y * (n.y > 0.0 ? him_2 : him_3) + q.z * (n.z > 0.0 ? him_4 : him_5);
}
float inne(vec3 p) { // genomsikt: 1 = i det riktiga rummet, 0 = ute i våtmarken
	return rummet.x * smoothstep(rummet.y - 0.5, rummet.y + 0.3, p.z);
}
vec3 rumsljus(vec3 n) { // ett vanligt upplyst rum, med lite av våtmarkens färg från öppningen
	vec3 ute = (him_0 + him_1 + him_2 + him_4 + him_5) * 0.2;
	return (vec3(0.40, 0.385, 0.365) + 0.22 * ute) * (0.72 + 0.34 * n.y) + 0.16 * ute * max(-n.z, 0.0);
}
vec3 ljuset(vec3 n, float i) { // himlen ute, rummet inne
	return mix(himlen(n), rumsljus(n), i);
}
float dimmigt(vec3 oga, vec3 p) { // hur mycket av dimman som ligger mellan ögat och punkten
	float a = oga.y - VATTEN_Y, b = max(0.0, p.y - VATTEN_Y), h = dimman.z;
	float d = max(abs(a - b), 0.02), lo = min(a, b);
	float m = h * (exp(-lo / h) - exp(-(lo + d) / h)) / d;
	return dimman.w * (1.0 - exp(-distance(oga, p) * (dimman.x + dimman.y * m)));
}
float riktning(vec3 d) { // 0..1 runt horisonten, 0.5 = rakt fram
	return atan(d.x, -d.z) * 0.15915494 + 0.5;
}
vec3 flamljus(vec3 p, vec3 n) {
	vec3 d = blixten.xyz - p;
	float a = dot(d, d);
	return vec3(1.0, 0.70, 0.40) * (blixten.w * max(0.0, dot(n, d) * inversesqrt(a + 1e-5) * 0.8 + 0.2) / (a + 0.03));
}
vec3 vind_vid(vec3 p, float fas) { // hur ett strå böjs just nu, meter per meter höjd
	float t = vinden.w, l = dot(p.xz, vinden.xy);
	float by = 0.5 + 0.5 * sin(l * 0.23 - t * 0.85 + 1.7 * sin(p.x * 0.11 + p.z * 0.07));
	float s = 0.30 + by * 0.75 + 0.22 * sin(t * 2.3 + fas * 6.28 + l * 0.5) + 0.10 * sin(t * 5.1 + fas * 17.0);
	vec2 tv = vec2(-vinden.y, vinden.x) * 0.25 * sin(t * 1.7 + fas * 9.0);
	return vec3(vinden.x + tv.x, 0.0, vinden.y + tv.y).xyz * (s * vinden.z);
}
bool bakom_vaggen(vec3 p, vec3 oga) { // genomsikt: syns punkten bara genom väggen?
	if (rummet.x < 0.5 || p.z > rummet.y) {
		return false;
	}
	vec3 k = mix(oga, p, (oga.z - rummet.y) / max(oga.z - p.z, 1e-4));
	float h = k.y - rummet.w;
	return abs(k.x) > rummet.z || h < 0.35 || h > 2.40;
}
