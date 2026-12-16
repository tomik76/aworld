#version 450

layout (location = 0) in vec3 inPos;
layout (location = 1) in vec3 inNormal;
layout (location = 2) in vec3 inColor;
layout (location = 3) in vec4 inMaterial;

struct PointLight {
	vec4 posRadius;
	vec4 colorIntensity;
};

layout (set = 0, binding = 0) uniform SceneUBO {
	mat4 viewProj;
	mat4 lightViewProj;
	vec4 cameraPos;
	vec4 keyLightDir;
	vec4 keyLightColor;
	vec4 skyZenith;
	vec4 skyHorizon;
	vec4 skyGround;
	vec4 flags;
	vec4 counts;
	PointLight pointLights[16];
} ubo;

layout (push_constant) uniform Push {
	mat4 model;
	vec4 tintAndAlpha;
	vec4 matOverride;
} pc;

layout (location = 0) out vec3 outWorldPos;
layout (location = 1) out vec3 outWorldNormal;
layout (location = 2) out vec3 outColor;
layout (location = 3) out vec4 outMaterial;
layout (location = 4) out vec4 outLightClipPos;

void main() {
	vec4 worldPos = pc.model * vec4(inPos, 1.0);
	mat3 normalMat = transpose(inverse(mat3(pc.model)));
	outWorldPos = worldPos.xyz;
	outWorldNormal = normalize(normalMat * inNormal);
	outColor = inColor * pc.tintAndAlpha.rgb;
	outMaterial = inMaterial;
	outLightClipPos = ubo.lightViewProj * worldPos;
	gl_Position = ubo.viewProj * worldPos;
}
