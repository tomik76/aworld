#version 450

layout (location = 0) in vec2 inUV;

layout (set = 0, binding = 0) uniform sampler2D hdrScene;

layout (location = 0) out vec4 outColor;

void main() {
	vec3 c = texture(hdrScene, inUV).rgb;
	float brightness = max(c.r, max(c.g, c.b));
	float threshold = 0.95;
	float knee = 0.35;
	float soft = clamp(brightness - threshold + knee, 0.0, 2.0 * knee);
	soft = (soft * soft) / (4.0 * knee + 1e-4);
	float contribution = max(soft, brightness - threshold) / max(brightness, 1e-4);
	outColor = vec4(c * clamp(contribution, 0.0, 4.0), 1.0);
}
