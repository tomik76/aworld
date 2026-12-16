#version 450

layout (location = 0) in vec2 inUV;

layout (set = 0, binding = 0) uniform sampler2D hdrScene;
layout (set = 0, binding = 1) uniform sampler2D bloomTex;

layout (push_constant) uniform CompositePush {
	float bloomStrength;
	float exposure;
	float flash;
	float isSrgbSwapchain;
} pc;

layout (location = 0) out vec4 outColor;

vec3 acesFilm(vec3 x) {
	return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}

void main() {
	vec3 hdr = texture(hdrScene, inUV).rgb;
	vec3 bloom = texture(bloomTex, inUV).rgb;
	vec3 color = hdr + bloom * pc.bloomStrength;

	// Subtle dramatic vignette
	vec2 centered = inUV * 2.0 - 1.0;
	float vignette = 1.0 - dot(centered, centered) * 0.16;
	color *= clamp(vignette, 0.55, 1.0);

	// Screen flash (lightning, portal overload, mega-blast)
	color += vec3(0.75, 0.88, 1.0) * pc.flash;

	color *= pc.exposure;
	color = acesFilm(color);

	if (pc.isSrgbSwapchain < 0.5) {
		color = pow(color, vec3(1.0 / 2.2));
	}
	outColor = vec4(color, 1.0);
}
