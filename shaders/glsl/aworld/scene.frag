#version 450

layout (location = 0) in vec3 inWorldPos;
layout (location = 1) in vec3 inWorldNormal;
layout (location = 2) in vec3 inColor;
layout (location = 3) in vec4 inMaterial;
layout (location = 4) in vec4 inLightClipPos;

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

layout (set = 1, binding = 0) uniform sampler2D shadowMap;

layout (push_constant) uniform Push {
	mat4 model;
	vec4 tintAndAlpha;
	vec4 matOverride;
} pc;

layout (location = 0) out vec4 outColor;

float computeShadow(vec4 lightClipPos, vec3 N, vec3 L) {
	if (ubo.flags.x < 0.5) {
		return 1.0;
	}
	vec3 proj = lightClipPos.xyz / lightClipPos.w;
	vec2 uv = proj.xy * 0.5 + 0.5;
	float currentDepth = proj.z;
	if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0 || currentDepth < 0.0 || currentDepth > 1.0) {
		return 1.0;
	}
	float bias = max(0.0028 * (1.0 - max(dot(N, L), 0.0)), 0.0006);
	vec2 texelSize = 1.0 / vec2(textureSize(shadowMap, 0));
	float lit = 0.0;
	for (int x = -1; x <= 1; ++x) {
		for (int y = -1; y <= 1; ++y) {
			float closest = texture(shadowMap, uv + vec2(x, y) * texelSize).r;
			lit += (currentDepth - bias <= closest) ? 1.0 : 0.0;
		}
	}
	return mix(1.0, lit / 9.0, clamp(ubo.keyLightDir.w, 0.0, 1.0));
}

void main() {
	vec3 N = normalize(inWorldNormal);
	if (!gl_FrontFacing) {
		N = -N;
	}
	vec3 V = normalize(ubo.cameraPos.xyz - inWorldPos);
	vec3 L = normalize(ubo.keyLightDir.xyz);

	float roughness = clamp(inMaterial.x, 0.05, 1.0);
	float specStrength = inMaterial.y;
	float emissiveStrength = max(0.0, inMaterial.z + pc.matOverride.x);
	float rimStrength = max(0.0, inMaterial.w + pc.matOverride.y);

	vec3 albedo = inColor;
	float shininess = mix(96.0, 8.0, roughness);

	// Directional key light + PCF shadow
	float NdotL = max(dot(N, L), 0.0);
	float shadow = computeShadow(inLightClipPos, N, L);
	vec3 H = normalize(L + V);
	float spec = pow(max(dot(N, H), 0.0), shininess) * specStrength * (1.0 - 0.6 * roughness);

	vec3 ambient = albedo * (ubo.skyGround.rgb * 0.35 + ubo.keyLightColor.rgb * ubo.keyLightColor.w);
	vec3 litColor = ambient + (albedo * NdotL + vec3(spec)) * ubo.keyLightColor.rgb * shadow;

	// Dynamic 3D point lights
	int lightCount = clamp(int(ubo.counts.x + 0.5), 0, 16);
	for (int i = 0; i < lightCount; ++i) {
		vec3 toLight = ubo.pointLights[i].posRadius.xyz - inWorldPos;
		float radius = max(ubo.pointLights[i].posRadius.w, 0.1);
		float dist = length(toLight);
		if (dist < radius) {
			vec3 pL = toLight / max(dist, 1e-4);
			float att = pow(clamp(1.0 - dist / radius, 0.0, 1.0), 1.8);
			float pNdotL = max(dot(N, pL), 0.0);
			vec3 pH = normalize(pL + V);
			float pSpec = pow(max(dot(N, pH), 0.0), shininess) * specStrength * 0.7;
			vec3 pCol = ubo.pointLights[i].colorIntensity.rgb * ubo.pointLights[i].colorIntensity.w;
			litColor += (albedo * pNdotL + vec3(pSpec)) * pCol * att;
		}
	}

	// Iconic Another World Fresnel silhouette rim light
	float fresnel = pow(1.0 - max(dot(N, V), 0.0), 3.0);
	vec3 rimColor = mix(ubo.skyHorizon.rgb, ubo.keyLightColor.rgb, 0.45);
	litColor += rimColor * fresnel * rimStrength * 0.75;

	// Emissive HDR glow (feeds bloom)
	litColor += albedo * emissiveStrength;

	// 3D depth & height atmospheric fog
	if (ubo.flags.y > 0.5) {
		float dist = length(ubo.cameraPos.xyz - inWorldPos);
		float fogStart = ubo.skyGround.w;
		float fogDist = max(0.0, dist - fogStart);
		float distFog = 1.0 - exp(-fogDist * ubo.skyZenith.w);
		float heightFog = exp(-max(inWorldPos.y + 2.0, 0.0) * ubo.skyHorizon.w) * 0.45;
		float fogFactor = clamp(distFog + heightFog * distFog, 0.0, 0.92);
		vec3 fogColor = mix(ubo.skyHorizon.rgb, ubo.skyZenith.rgb, clamp(0.25 - V.y * 0.5, 0.0, 1.0));
		litColor = mix(litColor, fogColor, fogFactor);
	}

	outColor = vec4(litColor, pc.tintAndAlpha.a);
}
