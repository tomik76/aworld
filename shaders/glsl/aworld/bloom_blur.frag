#version 450

layout (location = 0) in vec2 inUV;

layout (set = 0, binding = 0) uniform sampler2D inputTex;

layout (push_constant) uniform BlurPush {
	vec2 texelOffset;
} pc;

layout (location = 0) out vec4 outColor;

void main() {
	const float weights[5] = float[5](0.227027, 0.1945946, 0.1216216, 0.054054, 0.016216);
	vec3 result = texture(inputTex, inUV).rgb * weights[0];
	for (int i = 1; i < 5; ++i) {
		vec2 off = pc.texelOffset * float(i);
		result += texture(inputTex, inUV + off).rgb * weights[i];
		result += texture(inputTex, inUV - off).rgb * weights[i];
	}
	outColor = vec4(result, 1.0);
}
