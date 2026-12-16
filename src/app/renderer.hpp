#pragma once

#include "VulkanBuffer.h"
#include "VulkanDevice.h"
#include "core/mesh_builder.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace aworld {

struct PointLightData {
	glm::vec3 position{ 0.0f };
	float radius{ 8.0f };
	glm::vec3 color{ 1.0f };
	float intensity{ 1.0f };
};

struct RenderEnvironment {
	glm::vec3 cameraPos{ 0.0f, 2.0f, -12.0f };
	glm::mat4 viewProj{ 1.0f };
	glm::vec3 lightFocus{ 0.0f, 1.0f, 0.0f };

	glm::vec3 keyLightDir{ glm::normalize(glm::vec3(0.45f, 0.85f, -0.35f)) };
	glm::vec3 keyLightColor{ 0.90f, 0.95f, 1.05f };
	float keyLightIntensity{ 1.4f };
	float ambientStrength{ 0.24f };
	float shadowStrength{ 0.85f };

	glm::vec3 skyZenith{ 0.03f, 0.06f, 0.14f };
	glm::vec3 skyHorizon{ 0.15f, 0.28f, 0.45f };
	glm::vec3 skyGround{ 0.02f, 0.03f, 0.06f };

	float fogDensity{ 0.018f };
	float fogHeightFalloff{ 0.22f };
	float fogStart{ 10.0f };

	float time{ 0.0f };
	float flashAmount{ 0.0f };
	float exposure{ 1.15f };
	float bloomStrength{ 0.85f };
	float underwaterMode{ 0.0f };

	bool enableShadows{ true };
	bool enableBloom{ true };
	bool enableFog{ true };
	bool wireframe{ false };

	std::vector<PointLightData> pointLights;
};

struct DrawItem {
	uint32_t meshId{ 0 };
	glm::mat4 model{ 1.0f };
	glm::vec3 tint{ 1.0f };
	float alpha{ 1.0f };
	float emissiveBoost{ 0.0f };
	float rimBoost{ 0.0f };
	bool castsShadow{ true };
};

struct FrameDrawLists {
	std::vector<DrawItem> opaque;
	std::vector<DrawItem> alpha;
	std::vector<DrawItem> additive;
};

class AWorldRenderer {
public:
	static constexpr uint32_t kMaxConcurrentFrames = 2;
	static constexpr uint32_t kShadowMapSize = 2048;

	using ShaderLoaderFn = std::function<VkPipelineShaderStageCreateInfo(const std::string&, VkShaderStageFlagBits)>;

	void init(
		vks::VulkanDevice* vulkanDevice,
		VkQueue queue,
		VkRenderPass swapchainRenderPass,
		VkFormat swapchainColorFormat,
		VkFormat depthFormat,
		VkPipelineCache pipelineCache,
		uint32_t width,
		uint32_t height,
		const std::string& shaderBasePath,
		const ShaderLoaderFn& loadShaderFn);

	void destroy();
	void resize(uint32_t newWidth, uint32_t newHeight);

	uint32_t uploadMesh(const MeshData& mesh);

	void recordFrame(
		VkCommandBuffer cmdBuffer,
		uint32_t frameIndex,
		VkFramebuffer swapchainFramebuffer,
		const RenderEnvironment& env,
		const FrameDrawLists& draws,
		const std::function<void(VkCommandBuffer)>& uiDrawCallback);

private:
	struct GPUMesh {
		vks::Buffer vertexBuffer;
		vks::Buffer indexBuffer;
		uint32_t indexCount{ 0 };
	};

	struct ImageTarget {
		VkImage image{ VK_NULL_HANDLE };
		VkDeviceMemory memory{ VK_NULL_HANDLE };
		VkImageView view{ VK_NULL_HANDLE };
		VkFramebuffer framebuffer{ VK_NULL_HANDLE };
		uint32_t width{ 0 };
		uint32_t height{ 0 };
	};

	struct SceneUBOData {
		glm::mat4 viewProj;
		glm::mat4 lightViewProj;
		glm::vec4 cameraPos;     // xyz, w = time
		glm::vec4 keyLightDir;   // xyz, w = shadowStrength
		glm::vec4 keyLightColor; // rgb * intensity, w = ambientStrength
		glm::vec4 skyZenith;     // rgb, w = fogDensity
		glm::vec4 skyHorizon;    // rgb, w = fogHeightFalloff
		glm::vec4 skyGround;     // rgb, w = fogStart
		glm::vec4 flags;         // x=shadows, y=fog, z=flash, w=underwater
		glm::vec4 counts;        // x=numPointLights
		struct GPUBoxLight {
			glm::vec4 posRadius;
			glm::vec4 colorIntensity;
		} pointLights[16];
	};

	struct PushScene {
		glm::mat4 model;
		glm::vec4 tintAndAlpha;
		glm::vec4 matOverride;
	};

	struct PushBlur {
		glm::vec2 texelOffset;
	};

	struct PushComposite {
		float bloomStrength;
		float exposure;
		float flash;
		float isSrgbSwapchain;
	};

	vks::VulkanDevice* vulkanDevice_{ nullptr };
	VkDevice device_{ VK_NULL_HANDLE };
	VkQueue queue_{ VK_NULL_HANDLE };
	VkRenderPass swapchainRenderPass_{ VK_NULL_HANDLE };
	VkFormat swapchainColorFormat_{ VK_FORMAT_B8G8R8A8_UNORM };
	VkFormat depthFormat_{ VK_FORMAT_D32_SFLOAT };
	VkFormat shadowFormat_{ VK_FORMAT_D32_SFLOAT };
	VkPipelineCache pipelineCache_{ VK_NULL_HANDLE };
	std::string shaderBasePath_;
	ShaderLoaderFn loadShader_;

	uint32_t width_{ 1280 };
	uint32_t height_{ 720 };

	std::vector<GPUMesh> meshes_;

	// Render passes
	VkRenderPass shadowRenderPass_{ VK_NULL_HANDLE };
	VkRenderPass hdrRenderPass_{ VK_NULL_HANDLE };
	VkRenderPass bloomRenderPass_{ VK_NULL_HANDLE };

	// Offscreen targets
	ImageTarget shadowTarget_;
	ImageTarget hdrColorTarget_;
	ImageTarget hdrDepthTarget_;
	VkFramebuffer hdrFramebuffer_{ VK_NULL_HANDLE };
	ImageTarget bloomTargetA_;
	ImageTarget bloomTargetB_;

	VkSampler shadowSampler_{ VK_NULL_HANDLE };
	VkSampler linearSampler_{ VK_NULL_HANDLE };

	// Descriptors & buffers
	VkDescriptorPool descriptorPool_{ VK_NULL_HANDLE };
	VkDescriptorSetLayout sceneUboSetLayout_{ VK_NULL_HANDLE };
	VkDescriptorSetLayout singleSamplerSetLayout_{ VK_NULL_HANDLE };
	VkDescriptorSetLayout compositeSetLayout_{ VK_NULL_HANDLE };

	std::array<vks::Buffer, kMaxConcurrentFrames> sceneUboBuffers_{};
	std::array<VkDescriptorSet, kMaxConcurrentFrames> sceneUboSets_{};
	VkDescriptorSet shadowSamplerSet_{ VK_NULL_HANDLE };
	VkDescriptorSet hdrSamplerSet_{ VK_NULL_HANDLE };
	VkDescriptorSet bloomASamplerSet_{ VK_NULL_HANDLE };
	VkDescriptorSet bloomBSamplerSet_{ VK_NULL_HANDLE };
	VkDescriptorSet compositeSet_{ VK_NULL_HANDLE };

	// Pipeline layouts & pipelines
	VkPipelineLayout shadowPipelineLayout_{ VK_NULL_HANDLE };
	VkPipelineLayout scenePipelineLayout_{ VK_NULL_HANDLE };
	VkPipelineLayout postSingleLayout_{ VK_NULL_HANDLE };
	VkPipelineLayout compositePipelineLayout_{ VK_NULL_HANDLE };

	VkPipeline shadowPipeline_{ VK_NULL_HANDLE };
	VkPipeline skyPipeline_{ VK_NULL_HANDLE };
	VkPipeline opaquePipeline_{ VK_NULL_HANDLE };
	VkPipeline wireframePipeline_{ VK_NULL_HANDLE };
	VkPipeline alphaPipeline_{ VK_NULL_HANDLE };
	VkPipeline additivePipeline_{ VK_NULL_HANDLE };
	VkPipeline bloomExtractPipeline_{ VK_NULL_HANDLE };
	VkPipeline bloomBlurPipeline_{ VK_NULL_HANDLE };
	VkPipeline compositePipeline_{ VK_NULL_HANDLE };

	void createSamplers();
	void createRenderPasses();
	void createShadowTarget();
	void createSizeDependentTargets();
	void destroySizeDependentTargets();
	void createUniformBuffers();
	void createDescriptors();
	void updateImageDescriptors();
	void createPipelines();

	void createImage2D(
		uint32_t w,
		uint32_t h,
		VkFormat format,
		VkImageUsageFlags usage,
		VkImageAspectFlags aspect,
		ImageTarget& out);
	void destroyImageTarget(ImageTarget& target);
	[[nodiscard]] bool isSwapchainSrgb() const noexcept;
};

} // namespace aworld
