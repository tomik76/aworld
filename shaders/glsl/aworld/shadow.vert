#version 450

layout (location = 0) in vec3 inPos;

layout (set = 0, binding = 0) uniform SceneUBO {
	mat4 viewProj;
	mat4 lightViewProj;
} ubo;

layout (push_constant) uniform Push {
	mat4 model;
	vec4 tintAndAlpha;
	vec4 matOverride;
} pc;

void main() {
	gl_Position = ubo.lightViewProj * pc.model * vec4(inPos, 1.0);
}
