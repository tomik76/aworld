#version 450

layout (location = 0) in vec2 inUV;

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

layout (location = 0) out vec4 outColor;

void main() {
	// UV.y = 0 is top in Vulkan clip space (-1..1), UV.y = 1 is bottom
	float v = clamp(1.0 - inUV.y, 0.0, 1.0);
	vec3 sky = mix(ubo.skyGround.rgb, ubo.skyHorizon.rgb, smoothstep(0.0, 0.42, v));
	sky = mix(sky, ubo.skyZenith.rgb, smoothstep(0.38, 0.95, v));

	// Subtle dramatic horizon band & distant moon/rift glow
	float horizonGlow = exp(-pow((v - 0.42) * 7.5, 2.0));
	sky += ubo.skyHorizon.rgb * horizonGlow * 0.35;

	// Underwater subtle vertical caustic shimmer when underwaterMode > 0.5
	if (ubo.flags.w > 0.5) {
		float wave = sin(inUV.x * 24.0 + ubo.cameraPos.w * 1.6) * 0.5 + 0.5;
		sky += vec3(0.02, 0.14, 0.20) * wave * smoothstep(0.35, 1.0, v);
	}

	// Lightning sky flash
	sky += vec3(0.45, 0.60, 0.85) * ubo.flags.z;

	outColor = vec4(sky, 1.0);
}
