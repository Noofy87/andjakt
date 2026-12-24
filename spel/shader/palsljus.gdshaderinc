// Ljuset i Skvätts päls: det mesta sprids mjukt mellan stråna, och glansen ligger som ett band tvärs mot hårets riktning.
uniform float blot = 0.0; // blöt efter vattnet
varying vec3 diff;
varying vec3 glans;
varying vec3 kantljus;
varying float th;

void palsljuset(vec3 oga, vec3 wp, vec3 n, vec3 t, float ao, out vec3 d, out vec3 g, out vec3 k, out float h) {
	vec3 v = normalize(oga - wp);
	float i = inne(wp), s = dot(n, sol_rikt), nv = clamp(dot(n, v), 0.0, 1.0);
	vec3 him = ljuset(n, i), so = sol_farg * (1.0 - 0.85 * i);
	d = him * ao + so * max(s * 0.86 + 0.14, 0.0) * mix(0.30, 1.0, ao) + flamljus(wp, n);
	h = dot(t, normalize(v + sol_rikt));
	g = so * smoothstep(-0.10, 0.45, s) * ao;
	k = (him * 0.30 + so * 0.45 * max(s + 0.40, 0.0)) * pow(1.0 - nv, 3.0) * ao; // ljuset som lyser igenom topparna
}
#define PALSLJUS(wp_, n_, t_, ao_) { vec3 d_, g_, k_; float h_; palsljuset(CAMERA_POSITION_WORLD, wp_, n_, t_, ao_, d_, g_, k_, h_); diff = d_; glans = g_; kantljus = k_; th = h_; }

vec3 palsfarg(vec3 c, float hojd) { // c = stråets färg, hojd = hur högt över kroppen det ligger
	c *= mix(1.0, 0.46, blot);
	float q = th + (hojd - 0.5) * 0.30, g = 1.0 - q * q, g2 = g * g, g8 = g2 * g2 * g2 * g2, g32 = g8 * g8 * g8 * g8;
	vec3 ut = c * diff + c * glans * g8 * mix(0.30, 0.5, blot) + glans * g32 * g8 * mix(0.022, 0.16, blot);
	return ut + kantljus * (c * 0.8 + 0.02);
}
