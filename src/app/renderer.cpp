#include "app/renderer.hpp"

#include "VulkanInitializers.hpp"
#include "VulkanTools.h"

#include <algorithm>
#include <cstddef>
#include <cstring>

namespace aworld {

namespace {

VkFormat selectShadowFormat(VkPhysicalDevice physicalDevice) {
	const std::array<VkFormat, 2> candidates = { VK_FORMAT_D32_SFLOAT, VK_FORMAT_D16_UNORM };
	for (VkFormat fmt : candidates) {
		VkFormatProperties props{};
		vkGetPhysicalDeviceFormatProperties(physicalDevice, fmt, &props);
		const VkFormatFeatureFlags req =
			VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
		if ((props.optimalTilingFeatures & req) == req) {
			return fmt;
		}
	}
	return VK_FORMAT_D16_UNORM;
}

} // namespace

void AWorldRenderer::init(
	vks::VulkanDevice* vulkanDevice,
	VkQueue queue,
	VkRenderPass swapchainRenderPass,
	VkFormat swapchainColorFormat,
	VkFormat depthFormat,
	VkPipelineCache pipelineCache,
	uint32_t width,
	uint32_t height,
	const std::string& shaderBasePath,
	const ShaderLoaderFn& loadShaderFn) {
	vulkanDevice_ = vulkanDevice;
	device_ = vulkanDevice->logicalDevice;
	queue_ = queue;
	swapchainRenderPass_ = swapchainRenderPass;
	swapchainColorFormat_ = swapchainColorFormat;
	depthFormat_ = depthFormat;
	shadowFormat_ = selectShadowFormat(vulkanDevice->physicalDevice);
	pipelineCache_ = pipelineCache;
	width_ = std::max(1u, width);
	height_ = std::max(1u, height);
	shaderBasePath_ = shaderBasePath;
	loadShader_ = loadShaderFn;

	createSamplers();
	createRenderPasses();
	createShadowTarget();
	createSizeDependentTargets();
	createUniformBuffers();
	createDescriptors();
	updateImageDescriptors();
	createPipelines();
}

void AWorldRenderer::destroy() {
	if (!device_) {
		return;
	}
	vkDeviceWaitIdle(device_);

	for (auto& m : meshes_) {
		m.vertexBuffer.destroy();
		m.indexBuffer.destroy();
	}
	meshes_.clear();

	auto destroyPipe = [&](VkPipeline& p) {
		if (p != VK_NULL_HANDLE) {
			vkDestroyPipeline(device_, p, nullptr);
			p = VK_NULL_HANDLE;
		}
	};
	destroyPipe(shadowPipeline_);
	destroyPipe(skyPipeline_);
	destroyPipe(opaquePipeline_);
	destroyPipe(wireframePipeline_);
	destroyPipe(alphaPipeline_);
	destroyPipe(additivePipeline_);
	destroyPipe(bloomExtractPipeline_);
	destroyPipe(bloomBlurPipeline_);
	destroyPipe(compositePipeline_);

	auto destroyLayout = [&](VkPipelineLayout& l) {
		if (l != VK_NULL_HANDLE) {
			vkDestroyPipelineLayout(device_, l, nullptr);
			l = VK_NULL_HANDLE;
		}
	};
	destroyLayout(shadowPipelineLayout_);
	destroyLayout(scenePipelineLayout_);
	destroyLayout(postSingleLayout_);
	destroyLayout(compositePipelineLayout_);

	if (descriptorPool_ != VK_NULL_HANDLE) {
		vkDestroyDescriptorPool(device_, descriptorPool_, nullptr);
		descriptorPool_ = VK_NULL_HANDLE;
	}

	auto destroySetLayout = [&](VkDescriptorSetLayout& l) {
		if (l != VK_NULL_HANDLE) {
			vkDestroyDescriptorSetLayout(device_, l, nullptr);
			l = VK_NULL_HANDLE;
		}
	};
	destroySetLayout(sceneUboSetLayout_);
	destroySetLayout(singleSamplerSetLayout_);
	destroySetLayout(compositeSetLayout_);

	for (auto& buf : sceneUboBuffers_) {
		buf.unmap();
		buf.destroy();
	}

	destroySizeDependentTargets();
	destroyImageTarget(shadowTarget_);

	auto destroyRP = [&](VkRenderPass& rp) {
		if (rp != VK_NULL_HANDLE) {
			vkDestroyRenderPass(device_, rp, nullptr);
			rp = VK_NULL_HANDLE;
		}
	};
	destroyRP(shadowRenderPass_);
	destroyRP(hdrRenderPass_);
	destroyRP(bloomRenderPass_);

	if (shadowSampler_ != VK_NULL_HANDLE) {
		vkDestroySampler(device_, shadowSampler_, nullptr);
		shadowSampler_ = VK_NULL_HANDLE;
	}
	if (linearSampler_ != VK_NULL_HANDLE) {
		vkDestroySampler(device_, linearSampler_, nullptr);
		linearSampler_ = VK_NULL_HANDLE;
	}

	device_ = VK_NULL_HANDLE;
}

void AWorldRenderer::resize(uint32_t newWidth, uint32_t newHeight) {
	if (!device_ || newWidth == 0 || newHeight == 0) {
		return;
	}
	width_ = newWidth;
	height_ = newHeight;
	destroySizeDependentTargets();
	createSizeDependentTargets();
	updateImageDescriptors();
}

uint32_t AWorldRenderer::uploadMesh(const MeshData& mesh) {
	GPUMesh gpu{};
	gpu.indexCount = static_cast<uint32_t>(mesh.indices.size());

	const VkDeviceSize vbSize = mesh.vertices.size() * sizeof(Vertex3D);
	const VkDeviceSize ibSize = mesh.indices.size() * sizeof(uint32_t);

	vks::Buffer vStaging{};
	vks::Buffer iStaging{};

	VK_CHECK_RESULT(vulkanDevice_->createBuffer(
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		&vStaging, vbSize, const_cast<Vertex3D*>(mesh.vertices.data())));
	VK_CHECK_RESULT(vulkanDevice_->createBuffer(
		VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		&gpu.vertexBuffer, vbSize));
	vulkanDevice_->copyBuffer(&vStaging, &gpu.vertexBuffer, queue_);
	vStaging.destroy();

	VK_CHECK_RESULT(vulkanDevice_->createBuffer(
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
		&iStaging, ibSize, const_cast<uint32_t*>(mesh.indices.data())));
	VK_CHECK_RESULT(vulkanDevice_->createBuffer(
		VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,
		&gpu.indexBuffer, ibSize));
	vulkanDevice_->copyBuffer(&iStaging, &gpu.indexBuffer, queue_);
	iStaging.destroy();

	meshes_.push_back(gpu);
	return static_cast<uint32_t>(meshes_.size() - 1);
}

void AWorldRenderer::createSamplers() {
	VkSamplerCreateInfo shadowSamp = vks::initializers::samplerCreateInfo();
	shadowSamp.magFilter = VK_FILTER_NEAREST;
	shadowSamp.minFilter = VK_FILTER_NEAREST;
	shadowSamp.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
	shadowSamp.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	shadowSamp.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	shadowSamp.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_BORDER;
	shadowSamp.borderColor = VK_BORDER_COLOR_FLOAT_OPAQUE_WHITE;
	shadowSamp.maxAnisotropy = 1.0f;
	VK_CHECK_RESULT(vkCreateSampler(device_, &shadowSamp, nullptr, &shadowSampler_));

	VkSamplerCreateInfo linSamp = vks::initializers::samplerCreateInfo();
	linSamp.magFilter = VK_FILTER_LINEAR;
	linSamp.minFilter = VK_FILTER_LINEAR;
	linSamp.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
	linSamp.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	linSamp.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	linSamp.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
	linSamp.maxAnisotropy = 1.0f;
	VK_CHECK_RESULT(vkCreateSampler(device_, &linSamp, nullptr, &linearSampler_));
}

void AWorldRenderer::createRenderPasses() {
	// 1. Shadow depth-only render pass
	{
		VkAttachmentDescription depthAtt{};
		depthAtt.format = shadowFormat_;
		depthAtt.samples = VK_SAMPLE_COUNT_1_BIT;
		depthAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		depthAtt.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		depthAtt.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		depthAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		depthAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		depthAtt.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL;

		VkAttachmentReference depthRef{ 0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };

		VkSubpassDescription subpass{};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.pDepthStencilAttachment = &depthRef;

		std::array<VkSubpassDependency, 2> deps{};
		deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		deps[0].dstSubpass = 0;
		deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		deps[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
		deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
		deps[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

		deps[1].srcSubpass = 0;
		deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
		deps[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
		deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		deps[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
		deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

		VkRenderPassCreateInfo rpCI = vks::initializers::renderPassCreateInfo();
		rpCI.attachmentCount = 1;
		rpCI.pAttachments = &depthAtt;
		rpCI.subpassCount = 1;
		rpCI.pSubpasses = &subpass;
		rpCI.dependencyCount = static_cast<uint32_t>(deps.size());
		rpCI.pDependencies = deps.data();
		VK_CHECK_RESULT(vkCreateRenderPass(device_, &rpCI, nullptr, &shadowRenderPass_));
	}

	// 2. Native-resolution HDR color + depth render pass
	{
		std::array<VkAttachmentDescription, 2> atts{};
		atts[0].format = VK_FORMAT_R16G16B16A16_SFLOAT;
		atts[0].samples = VK_SAMPLE_COUNT_1_BIT;
		atts[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		atts[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		atts[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		atts[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		atts[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		atts[0].finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		atts[1].format = depthFormat_;
		atts[1].samples = VK_SAMPLE_COUNT_1_BIT;
		atts[1].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		atts[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		atts[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		atts[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		atts[1].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		atts[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

		VkAttachmentReference colorRef{ 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
		VkAttachmentReference depthRef{ 1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL };

		VkSubpassDescription subpass{};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &colorRef;
		subpass.pDepthStencilAttachment = &depthRef;

		std::array<VkSubpassDependency, 2> deps{};
		deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		deps[0].dstSubpass = 0;
		deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
		deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
		deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

		deps[1].srcSubpass = 0;
		deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
		deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

		VkRenderPassCreateInfo rpCI = vks::initializers::renderPassCreateInfo();
		rpCI.attachmentCount = static_cast<uint32_t>(atts.size());
		rpCI.pAttachments = atts.data();
		rpCI.subpassCount = 1;
		rpCI.pSubpasses = &subpass;
		rpCI.dependencyCount = static_cast<uint32_t>(deps.size());
		rpCI.pDependencies = deps.data();
		VK_CHECK_RESULT(vkCreateRenderPass(device_, &rpCI, nullptr, &hdrRenderPass_));
	}

	// 3. Bloom color-only render pass
	{
		VkAttachmentDescription colorAtt{};
		colorAtt.format = VK_FORMAT_R16G16B16A16_SFLOAT;
		colorAtt.samples = VK_SAMPLE_COUNT_1_BIT;
		colorAtt.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
		colorAtt.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
		colorAtt.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
		colorAtt.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
		colorAtt.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
		colorAtt.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

		VkAttachmentReference colorRef{ 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };

		VkSubpassDescription subpass{};
		subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
		subpass.colorAttachmentCount = 1;
		subpass.pColorAttachments = &colorRef;

		std::array<VkSubpassDependency, 2> deps{};
		deps[0].srcSubpass = VK_SUBPASS_EXTERNAL;
		deps[0].dstSubpass = 0;
		deps[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		deps[0].dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		deps[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
		deps[0].dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

		deps[1].srcSubpass = 0;
		deps[1].dstSubpass = VK_SUBPASS_EXTERNAL;
		deps[1].srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
		deps[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
		deps[1].srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
		deps[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

		VkRenderPassCreateInfo rpCI = vks::initializers::renderPassCreateInfo();
		rpCI.attachmentCount = 1;
		rpCI.pAttachments = &colorAtt;
		rpCI.subpassCount = 1;
		rpCI.pSubpasses = &subpass;
		rpCI.dependencyCount = static_cast<uint32_t>(deps.size());
		rpCI.pDependencies = deps.data();
		VK_CHECK_RESULT(vkCreateRenderPass(device_, &rpCI, nullptr, &bloomRenderPass_));
	}
}

void AWorldRenderer::createImage2D(
	uint32_t w,
	uint32_t h,
	VkFormat format,
	VkImageUsageFlags usage,
	VkImageAspectFlags aspect,
	ImageTarget& out) {
	out.width = w;
	out.height = h;

	VkImageCreateInfo imgCI = vks::initializers::imageCreateInfo();
	imgCI.imageType = VK_IMAGE_TYPE_2D;
	imgCI.format = format;
	imgCI.extent = { w, h, 1 };
	imgCI.mipLevels = 1;
	imgCI.arrayLayers = 1;
	imgCI.samples = VK_SAMPLE_COUNT_1_BIT;
	imgCI.tiling = VK_IMAGE_TILING_OPTIMAL;
	imgCI.usage = usage;
	VK_CHECK_RESULT(vkCreateImage(device_, &imgCI, nullptr, &out.image));

	VkMemoryRequirements memReqs{};
	vkGetImageMemoryRequirements(device_, out.image, &memReqs);
	VkMemoryAllocateInfo memAlloc = vks::initializers::memoryAllocateInfo();
	memAlloc.allocationSize = memReqs.size;
	memAlloc.memoryTypeIndex = vulkanDevice_->getMemoryType(memReqs.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
	VK_CHECK_RESULT(vkAllocateMemory(device_, &memAlloc, nullptr, &out.memory));
	VK_CHECK_RESULT(vkBindImageMemory(device_, out.image, out.memory, 0));

	VkImageViewCreateInfo viewCI = vks::initializers::imageViewCreateInfo();
	viewCI.viewType = VK_IMAGE_VIEW_TYPE_2D;
	viewCI.format = format;
	viewCI.image = out.image;
	viewCI.subresourceRange.aspectMask = aspect;
	viewCI.subresourceRange.levelCount = 1;
	viewCI.subresourceRange.layerCount = 1;
	VK_CHECK_RESULT(vkCreateImageView(device_, &viewCI, nullptr, &out.view));
}

void AWorldRenderer::destroyImageTarget(ImageTarget& target) {
	if (target.framebuffer != VK_NULL_HANDLE) {
		vkDestroyFramebuffer(device_, target.framebuffer, nullptr);
		target.framebuffer = VK_NULL_HANDLE;
	}
	if (target.view != VK_NULL_HANDLE) {
		vkDestroyImageView(device_, target.view, nullptr);
		target.view = VK_NULL_HANDLE;
	}
	if (target.image != VK_NULL_HANDLE) {
		vkDestroyImage(device_, target.image, nullptr);
		target.image = VK_NULL_HANDLE;
	}
	if (target.memory != VK_NULL_HANDLE) {
		vkFreeMemory(device_, target.memory, nullptr);
		target.memory = VK_NULL_HANDLE;
	}
}

void AWorldRenderer::createShadowTarget() {
	createImage2D(
		kShadowMapSize,
		kShadowMapSize,
		shadowFormat_,
		VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_IMAGE_ASPECT_DEPTH_BIT,
		shadowTarget_);

	VkFramebufferCreateInfo fbCI = vks::initializers::framebufferCreateInfo();
	fbCI.renderPass = shadowRenderPass_;
	fbCI.attachmentCount = 1;
	fbCI.pAttachments = &shadowTarget_.view;
	fbCI.width = kShadowMapSize;
	fbCI.height = kShadowMapSize;
	fbCI.layers = 1;
	VK_CHECK_RESULT(vkCreateFramebuffer(device_, &fbCI, nullptr, &shadowTarget_.framebuffer));
}

void AWorldRenderer::createSizeDependentTargets() {
	createImage2D(
		width_,
		height_,
		VK_FORMAT_R16G16B16A16_SFLOAT,
		VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_IMAGE_ASPECT_COLOR_BIT,
		hdrColorTarget_);

	VkImageAspectFlags depthAspect = VK_IMAGE_ASPECT_DEPTH_BIT;
	if (vks::tools::formatHasStencil(depthFormat_)) {
		depthAspect |= VK_IMAGE_ASPECT_STENCIL_BIT;
	}
	createImage2D(
		width_,
		height_,
		depthFormat_,
		VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT,
		depthAspect,
		hdrDepthTarget_);

	std::array<VkImageView, 2> hdrAtts = { hdrColorTarget_.view, hdrDepthTarget_.view };
	VkFramebufferCreateInfo hdrFbCI = vks::initializers::framebufferCreateInfo();
	hdrFbCI.renderPass = hdrRenderPass_;
	hdrFbCI.attachmentCount = static_cast<uint32_t>(hdrAtts.size());
	hdrFbCI.pAttachments = hdrAtts.data();
	hdrFbCI.width = width_;
	hdrFbCI.height = height_;
	hdrFbCI.layers = 1;
	VK_CHECK_RESULT(vkCreateFramebuffer(device_, &hdrFbCI, nullptr, &hdrFramebuffer_));

	const uint32_t bw = std::max(1u, width_ / 2);
	const uint32_t bh = std::max(1u, height_ / 2);
	createImage2D(
		bw,
		bh,
		VK_FORMAT_R16G16B16A16_SFLOAT,
		VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_IMAGE_ASPECT_COLOR_BIT,
		bloomTargetA_);
	createImage2D(
		bw,
		bh,
		VK_FORMAT_R16G16B16A16_SFLOAT,
		VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
		VK_IMAGE_ASPECT_COLOR_BIT,
		bloomTargetB_);

	for (auto* target : { &bloomTargetA_, &bloomTargetB_ }) {
		VkFramebufferCreateInfo fbCI = vks::initializers::framebufferCreateInfo();
		fbCI.renderPass = bloomRenderPass_;
		fbCI.attachmentCount = 1;
		fbCI.pAttachments = &target->view;
		fbCI.width = bw;
		fbCI.height = bh;
		fbCI.layers = 1;
		VK_CHECK_RESULT(vkCreateFramebuffer(device_, &fbCI, nullptr, &target->framebuffer));
	}
}

void AWorldRenderer::destroySizeDependentTargets() {
	if (hdrFramebuffer_ != VK_NULL_HANDLE) {
		vkDestroyFramebuffer(device_, hdrFramebuffer_, nullptr);
		hdrFramebuffer_ = VK_NULL_HANDLE;
	}
	destroyImageTarget(hdrColorTarget_);
	destroyImageTarget(hdrDepthTarget_);
	destroyImageTarget(bloomTargetA_);
	destroyImageTarget(bloomTargetB_);
}

void AWorldRenderer::createUniformBuffers() {
	for (auto& buf : sceneUboBuffers_) {
		VK_CHECK_RESULT(vulkanDevice_->createBuffer(
			VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
			&buf,
			sizeof(SceneUBOData)));
		VK_CHECK_RESULT(buf.map());
	}
}

void AWorldRenderer::createDescriptors() {
	// Descriptor set layouts
	{
		VkDescriptorSetLayoutBinding uboBinding = vks::initializers::descriptorSetLayoutBinding(
			VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
			VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
			0);
		VkDescriptorSetLayoutCreateInfo ci = vks::initializers::descriptorSetLayoutCreateInfo(&uboBinding, 1);
		VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device_, &ci, nullptr, &sceneUboSetLayout_));
	}
	{
		VkDescriptorSetLayoutBinding sampBinding = vks::initializers::descriptorSetLayoutBinding(
			VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
			VK_SHADER_STAGE_FRAGMENT_BIT,
			0);
		VkDescriptorSetLayoutCreateInfo ci = vks::initializers::descriptorSetLayoutCreateInfo(&sampBinding, 1);
		VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device_, &ci, nullptr, &singleSamplerSetLayout_));
	}
	{
		std::array<VkDescriptorSetLayoutBinding, 2> bindings = {
			vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, 0),
			vks::initializers::descriptorSetLayoutBinding(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, 1),
		};
		VkDescriptorSetLayoutCreateInfo ci = vks::initializers::descriptorSetLayoutCreateInfo(bindings.data(), static_cast<uint32_t>(bindings.size()));
		VK_CHECK_RESULT(vkCreateDescriptorSetLayout(device_, &ci, nullptr, &compositeSetLayout_));
	}

	// Pool
	std::array<VkDescriptorPoolSize, 2> poolSizes = {
		vks::initializers::descriptorPoolSize(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, kMaxConcurrentFrames),
		vks::initializers::descriptorPoolSize(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 8),
	};
	VkDescriptorPoolCreateInfo poolCI = vks::initializers::descriptorPoolCreateInfo(static_cast<uint32_t>(poolSizes.size()), poolSizes.data(), 10);
	VK_CHECK_RESULT(vkCreateDescriptorPool(device_, &poolCI, nullptr, &descriptorPool_));

	// Allocate sets
	for (uint32_t i = 0; i < kMaxConcurrentFrames; ++i) {
		VkDescriptorSetAllocateInfo alloc = vks::initializers::descriptorSetAllocateInfo(descriptorPool_, &sceneUboSetLayout_, 1);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &alloc, &sceneUboSets_[i]));
		VkWriteDescriptorSet write = vks::initializers::writeDescriptorSet(
			sceneUboSets_[i], VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 0, &sceneUboBuffers_[i].descriptor);
		vkUpdateDescriptorSets(device_, 1, &write, 0, nullptr);
	}

	auto allocSingle = [&](VkDescriptorSet& dst) {
		VkDescriptorSetAllocateInfo alloc = vks::initializers::descriptorSetAllocateInfo(descriptorPool_, &singleSamplerSetLayout_, 1);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &alloc, &dst));
	};
	allocSingle(shadowSamplerSet_);
	allocSingle(hdrSamplerSet_);
	allocSingle(bloomASamplerSet_);
	allocSingle(bloomBSamplerSet_);

	{
		VkDescriptorSetAllocateInfo alloc = vks::initializers::descriptorSetAllocateInfo(descriptorPool_, &compositeSetLayout_, 1);
		VK_CHECK_RESULT(vkAllocateDescriptorSets(device_, &alloc, &compositeSet_));
	}
}

void AWorldRenderer::updateImageDescriptors() {
	VkDescriptorImageInfo shadowInfo{ shadowSampler_, shadowTarget_.view, VK_IMAGE_LAYOUT_DEPTH_STENCIL_READ_ONLY_OPTIMAL };
	VkDescriptorImageInfo hdrInfo{ linearSampler_, hdrColorTarget_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
	VkDescriptorImageInfo bloomAInfo{ linearSampler_, bloomTargetA_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
	VkDescriptorImageInfo bloomBInfo{ linearSampler_, bloomTargetB_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };

	std::array<VkWriteDescriptorSet, 6> writes = {
		vks::initializers::writeDescriptorSet(shadowSamplerSet_, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 0, &shadowInfo),
		vks::initializers::writeDescriptorSet(hdrSamplerSet_, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 0, &hdrInfo),
		vks::initializers::writeDescriptorSet(bloomASamplerSet_, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 0, &bloomAInfo),
		vks::initializers::writeDescriptorSet(bloomBSamplerSet_, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 0, &bloomBInfo),
		vks::initializers::writeDescriptorSet(compositeSet_, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 0, &hdrInfo),
		vks::initializers::writeDescriptorSet(compositeSet_, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, &bloomAInfo),
	};
	vkUpdateDescriptorSets(device_, static_cast<uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

void AWorldRenderer::createPipelines() {
	// Pipeline layouts
	{
		VkPushConstantRange pcRange = vks::initializers::pushConstantRange(
			VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PushScene), 0);

		VkPipelineLayoutCreateInfo shadowPL = vks::initializers::pipelineLayoutCreateInfo(&sceneUboSetLayout_, 1);
		shadowPL.pushConstantRangeCount = 1;
		shadowPL.pPushConstantRanges = &pcRange;
		VK_CHECK_RESULT(vkCreatePipelineLayout(device_, &shadowPL, nullptr, &shadowPipelineLayout_));

		std::array<VkDescriptorSetLayout, 2> sceneSets = { sceneUboSetLayout_, singleSamplerSetLayout_ };
		VkPipelineLayoutCreateInfo scenePL = vks::initializers::pipelineLayoutCreateInfo(sceneSets.data(), static_cast<uint32_t>(sceneSets.size()));
		scenePL.pushConstantRangeCount = 1;
		scenePL.pPushConstantRanges = &pcRange;
		VK_CHECK_RESULT(vkCreatePipelineLayout(device_, &scenePL, nullptr, &scenePipelineLayout_));
	}
	{
		VkPushConstantRange blurPC = vks::initializers::pushConstantRange(VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PushBlur), 0);
		VkPipelineLayoutCreateInfo postPL = vks::initializers::pipelineLayoutCreateInfo(&singleSamplerSetLayout_, 1);
		postPL.pushConstantRangeCount = 1;
		postPL.pPushConstantRanges = &blurPC;
		VK_CHECK_RESULT(vkCreatePipelineLayout(device_, &postPL, nullptr, &postSingleLayout_));
	}
	{
		VkPushConstantRange compPC = vks::initializers::pushConstantRange(VK_SHADER_STAGE_FRAGMENT_BIT, sizeof(PushComposite), 0);
		VkPipelineLayoutCreateInfo compPL = vks::initializers::pipelineLayoutCreateInfo(&compositeSetLayout_, 1);
		compPL.pushConstantRangeCount = 1;
		compPL.pPushConstantRanges = &compPC;
		VK_CHECK_RESULT(vkCreatePipelineLayout(device_, &compPL, nullptr, &compositePipelineLayout_));
	}

	auto inputAssembly = vks::initializers::pipelineInputAssemblyStateCreateInfo(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, 0, VK_FALSE);
	auto viewportState = vks::initializers::pipelineViewportStateCreateInfo(1, 1, 0);
	auto multisample = vks::initializers::pipelineMultisampleStateCreateInfo(VK_SAMPLE_COUNT_1_BIT, 0);
	std::vector<VkDynamicState> dynStates = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	auto dynamicState = vks::initializers::pipelineDynamicStateCreateInfo(dynStates);

	// 1. Shadow pipeline
	{
		std::vector<VkVertexInputBindingDescription> bindings = {
			vks::initializers::vertexInputBindingDescription(0, sizeof(Vertex3D), VK_VERTEX_INPUT_RATE_VERTEX)
		};
		std::vector<VkVertexInputAttributeDescription> attrs = {
			vks::initializers::vertexInputAttributeDescription(0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex3D, pos))
		};
		VkPipelineVertexInputStateCreateInfo vi = vks::initializers::pipelineVertexInputStateCreateInfo(bindings, attrs);

		auto raster = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
		raster.depthBiasEnable = VK_TRUE;
		auto depthStencil = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS_OR_EQUAL);
		VkPipelineColorBlendStateCreateInfo colorBlend = vks::initializers::pipelineColorBlendStateCreateInfo(0, nullptr);

		std::vector<VkDynamicState> shadowDyn = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_DEPTH_BIAS };
		auto shadowDynState = vks::initializers::pipelineDynamicStateCreateInfo(shadowDyn);

		VkPipelineShaderStageCreateInfo vertStage = loadShader_(shaderBasePath_ + "aworld/shadow.vert.spv", VK_SHADER_STAGE_VERTEX_BIT);

		VkGraphicsPipelineCreateInfo pci = vks::initializers::pipelineCreateInfo(shadowPipelineLayout_, shadowRenderPass_, 0);
		pci.stageCount = 1;
		pci.pStages = &vertStage;
		pci.pVertexInputState = &vi;
		pci.pInputAssemblyState = &inputAssembly;
		pci.pRasterizationState = &raster;
		pci.pColorBlendState = &colorBlend;
		pci.pMultisampleState = &multisample;
		pci.pViewportState = &viewportState;
		pci.pDepthStencilState = &depthStencil;
		pci.pDynamicState = &shadowDynState;
		VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &shadowPipeline_));
	}

	// Empty vertex input for fullscreen passes
	VkPipelineVertexInputStateCreateInfo emptyVI = vks::initializers::pipelineVertexInputStateCreateInfo();

	// 2. Sky pipeline (in HDR pass)
	{
		auto raster = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
		auto depthStencil = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS);
		auto blendAtt = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
		auto colorBlend = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAtt);

		std::array<VkPipelineShaderStageCreateInfo, 2> stages = {
			loadShader_(shaderBasePath_ + "aworld/fullscreen.vert.spv", VK_SHADER_STAGE_VERTEX_BIT),
			loadShader_(shaderBasePath_ + "aworld/sky.frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT),
		};
		VkGraphicsPipelineCreateInfo pci = vks::initializers::pipelineCreateInfo(shadowPipelineLayout_, hdrRenderPass_, 0);
		pci.stageCount = 2;
		pci.pStages = stages.data();
		pci.pVertexInputState = &emptyVI;
		pci.pInputAssemblyState = &inputAssembly;
		pci.pRasterizationState = &raster;
		pci.pColorBlendState = &colorBlend;
		pci.pMultisampleState = &multisample;
		pci.pViewportState = &viewportState;
		pci.pDepthStencilState = &depthStencil;
		pci.pDynamicState = &dynamicState;
		VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &skyPipeline_));
	}

	// 3. Scene pipelines (Opaque, Wireframe, Alpha, Additive)
	{
		std::vector<VkVertexInputBindingDescription> bindings = {
			vks::initializers::vertexInputBindingDescription(0, sizeof(Vertex3D), VK_VERTEX_INPUT_RATE_VERTEX)
		};
		std::vector<VkVertexInputAttributeDescription> attrs = {
			vks::initializers::vertexInputAttributeDescription(0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex3D, pos)),
			vks::initializers::vertexInputAttributeDescription(0, 1, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex3D, normal)),
			vks::initializers::vertexInputAttributeDescription(0, 2, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex3D, color)),
			vks::initializers::vertexInputAttributeDescription(0, 3, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(Vertex3D, material)),
		};
		VkPipelineVertexInputStateCreateInfo vi = vks::initializers::pipelineVertexInputStateCreateInfo(bindings, attrs);

		std::array<VkPipelineShaderStageCreateInfo, 2> stages = {
			loadShader_(shaderBasePath_ + "aworld/scene.vert.spv", VK_SHADER_STAGE_VERTEX_BIT),
			loadShader_(shaderBasePath_ + "aworld/scene.frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT),
		};

		// Opaque
		{
			auto raster = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_BACK_BIT, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
			auto depthStencil = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_TRUE, VK_TRUE, VK_COMPARE_OP_LESS_OR_EQUAL);
			auto blendAtt = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
			auto colorBlend = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAtt);

			VkGraphicsPipelineCreateInfo pci = vks::initializers::pipelineCreateInfo(scenePipelineLayout_, hdrRenderPass_, 0);
			pci.stageCount = 2;
			pci.pStages = stages.data();
			pci.pVertexInputState = &vi;
			pci.pInputAssemblyState = &inputAssembly;
			pci.pRasterizationState = &raster;
			pci.pColorBlendState = &colorBlend;
			pci.pMultisampleState = &multisample;
			pci.pViewportState = &viewportState;
			pci.pDepthStencilState = &depthStencil;
			pci.pDynamicState = &dynamicState;
			VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &opaquePipeline_));

			if (vulkanDevice_->enabledFeatures.fillModeNonSolid) {
				raster.polygonMode = VK_POLYGON_MODE_LINE;
				raster.cullMode = VK_CULL_MODE_NONE;
				VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &wireframePipeline_));
			}
		}

		// Alpha-blended (energy shields, light shafts, water, glass)
		{
			auto raster = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
			auto depthStencil = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL);
			VkPipelineColorBlendAttachmentState blendAtt{};
			blendAtt.colorWriteMask = 0xf;
			blendAtt.blendEnable = VK_TRUE;
			blendAtt.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
			blendAtt.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
			blendAtt.colorBlendOp = VK_BLEND_OP_ADD;
			blendAtt.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
			blendAtt.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
			blendAtt.alphaBlendOp = VK_BLEND_OP_ADD;
			auto colorBlend = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAtt);

			VkGraphicsPipelineCreateInfo pci = vks::initializers::pipelineCreateInfo(scenePipelineLayout_, hdrRenderPass_, 0);
			pci.stageCount = 2;
			pci.pStages = stages.data();
			pci.pVertexInputState = &vi;
			pci.pInputAssemblyState = &inputAssembly;
			pci.pRasterizationState = &raster;
			pci.pColorBlendState = &colorBlend;
			pci.pMultisampleState = &multisample;
			pci.pViewportState = &viewportState;
			pci.pDepthStencilState = &depthStencil;
			pci.pDynamicState = &dynamicState;
			VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &alphaPipeline_));
		}

		// Additive (lasers, plasma bolts, sparks, portals)
		{
			auto raster = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
			auto depthStencil = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_TRUE, VK_FALSE, VK_COMPARE_OP_LESS_OR_EQUAL);
			VkPipelineColorBlendAttachmentState blendAtt{};
			blendAtt.colorWriteMask = 0xf;
			blendAtt.blendEnable = VK_TRUE;
			blendAtt.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
			blendAtt.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
			blendAtt.colorBlendOp = VK_BLEND_OP_ADD;
			blendAtt.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
			blendAtt.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
			blendAtt.alphaBlendOp = VK_BLEND_OP_ADD;
			auto colorBlend = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAtt);

			VkGraphicsPipelineCreateInfo pci = vks::initializers::pipelineCreateInfo(scenePipelineLayout_, hdrRenderPass_, 0);
			pci.stageCount = 2;
			pci.pStages = stages.data();
			pci.pVertexInputState = &vi;
			pci.pInputAssemblyState = &inputAssembly;
			pci.pRasterizationState = &raster;
			pci.pColorBlendState = &colorBlend;
			pci.pMultisampleState = &multisample;
			pci.pViewportState = &viewportState;
			pci.pDepthStencilState = &depthStencil;
			pci.pDynamicState = &dynamicState;
			VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &additivePipeline_));
		}
	}

	// 4. Bloom Extract & Blur pipelines
	{
		auto raster = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
		auto depthStencil = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS);
		auto blendAtt = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
		auto colorBlend = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAtt);

		VkPipelineShaderStageCreateInfo vertStage = loadShader_(shaderBasePath_ + "aworld/fullscreen.vert.spv", VK_SHADER_STAGE_VERTEX_BIT);

		std::array<VkPipelineShaderStageCreateInfo, 2> extractStages = {
			vertStage,
			loadShader_(shaderBasePath_ + "aworld/bloom_extract.frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT),
		};
		VkGraphicsPipelineCreateInfo pci = vks::initializers::pipelineCreateInfo(postSingleLayout_, bloomRenderPass_, 0);
		pci.stageCount = 2;
		pci.pStages = extractStages.data();
		pci.pVertexInputState = &emptyVI;
		pci.pInputAssemblyState = &inputAssembly;
		pci.pRasterizationState = &raster;
		pci.pColorBlendState = &colorBlend;
		pci.pMultisampleState = &multisample;
		pci.pViewportState = &viewportState;
		pci.pDepthStencilState = &depthStencil;
		pci.pDynamicState = &dynamicState;
		VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &bloomExtractPipeline_));

		std::array<VkPipelineShaderStageCreateInfo, 2> blurStages = {
			vertStage,
			loadShader_(shaderBasePath_ + "aworld/bloom_blur.frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT),
		};
		pci.pStages = blurStages.data();
		VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &bloomBlurPipeline_));
	}

	// 5. Composite pipeline (Swapchain render pass)
	{
		auto raster = vks::initializers::pipelineRasterizationStateCreateInfo(VK_POLYGON_MODE_FILL, VK_CULL_MODE_NONE, VK_FRONT_FACE_COUNTER_CLOCKWISE, 0);
		auto depthStencil = vks::initializers::pipelineDepthStencilStateCreateInfo(VK_FALSE, VK_FALSE, VK_COMPARE_OP_ALWAYS);
		auto blendAtt = vks::initializers::pipelineColorBlendAttachmentState(0xf, VK_FALSE);
		auto colorBlend = vks::initializers::pipelineColorBlendStateCreateInfo(1, &blendAtt);

		std::array<VkPipelineShaderStageCreateInfo, 2> stages = {
			loadShader_(shaderBasePath_ + "aworld/fullscreen.vert.spv", VK_SHADER_STAGE_VERTEX_BIT),
			loadShader_(shaderBasePath_ + "aworld/composite.frag.spv", VK_SHADER_STAGE_FRAGMENT_BIT),
		};
		VkGraphicsPipelineCreateInfo pci = vks::initializers::pipelineCreateInfo(compositePipelineLayout_, swapchainRenderPass_, 0);
		pci.stageCount = 2;
		pci.pStages = stages.data();
		pci.pVertexInputState = &emptyVI;
		pci.pInputAssemblyState = &inputAssembly;
		pci.pRasterizationState = &raster;
		pci.pColorBlendState = &colorBlend;
		pci.pMultisampleState = &multisample;
		pci.pViewportState = &viewportState;
		pci.pDepthStencilState = &depthStencil;
		pci.pDynamicState = &dynamicState;
		VK_CHECK_RESULT(vkCreateGraphicsPipelines(device_, pipelineCache_, 1, &pci, nullptr, &compositePipeline_));
	}
}

bool AWorldRenderer::isSwapchainSrgb() const noexcept {
	switch (swapchainColorFormat_) {
	case VK_FORMAT_B8G8R8A8_SRGB:
	case VK_FORMAT_R8G8B8A8_SRGB:
	case VK_FORMAT_A8B8G8R8_SRGB_PACK32:
		return true;
	default:
		return false;
	}
}

void AWorldRenderer::recordFrame(
	VkCommandBuffer cmdBuffer,
	uint32_t frameIndex,
	VkFramebuffer swapchainFramebuffer,
	const RenderEnvironment& env,
	const FrameDrawLists& draws,
	const std::function<void(VkCommandBuffer)>& uiDrawCallback) {

	// Update SceneUBO for this frame-in-flight
	const glm::vec3 lightDir = glm::normalize(env.keyLightDir);
	const glm::vec3 lightPos = env.lightFocus + lightDir * 32.0f;
	const glm::vec3 upAxis = (std::abs(lightDir.y) > 0.95f) ? glm::vec3(0.0f, 0.0f, 1.0f) : glm::vec3(0.0f, 1.0f, 0.0f);
	const glm::mat4 lightView = glm::lookAt(lightPos, env.lightFocus, upAxis);
	glm::mat4 lightProj = glm::ortho(-24.0f, 24.0f, -18.0f, 18.0f, 1.0f, 80.0f);
	lightProj[1][1] *= -1.0f; // Vulkan clip Y-down

	SceneUBOData ubo{};
	ubo.viewProj = env.viewProj;
	ubo.lightViewProj = lightProj * lightView;
	ubo.cameraPos = glm::vec4(env.cameraPos, env.time);
	ubo.keyLightDir = glm::vec4(lightDir, env.shadowStrength);
	ubo.keyLightColor = glm::vec4(env.keyLightColor * env.keyLightIntensity, env.ambientStrength);
	ubo.skyZenith = glm::vec4(env.skyZenith, env.fogDensity);
	ubo.skyHorizon = glm::vec4(env.skyHorizon, env.fogHeightFalloff);
	ubo.skyGround = glm::vec4(env.skyGround, env.fogStart);
	ubo.flags = glm::vec4(
		env.enableShadows ? 1.0f : 0.0f,
		env.enableFog ? 1.0f : 0.0f,
		env.flashAmount,
		env.underwaterMode);

	const uint32_t lightCount = std::min<uint32_t>(16u, static_cast<uint32_t>(env.pointLights.size()));
	ubo.counts = glm::vec4(static_cast<float>(lightCount), 0.0f, 0.0f, 0.0f);
	for (uint32_t i = 0; i < lightCount; ++i) {
		ubo.pointLights[i].posRadius = glm::vec4(env.pointLights[i].position, env.pointLights[i].radius);
		ubo.pointLights[i].colorIntensity = glm::vec4(env.pointLights[i].color, env.pointLights[i].intensity);
	}

	std::memcpy(sceneUboBuffers_[frameIndex].mapped, &ubo, sizeof(SceneUBOData));

	const auto drawBatch = [&](const std::vector<DrawItem>& items, VkPipelineLayout layout, bool shadowOnly) {
		for (const auto& item : items) {
			if (shadowOnly && !item.castsShadow) {
				continue;
			}
			if (item.meshId >= meshes_.size()) {
				continue;
			}
			const GPUMesh& m = meshes_[item.meshId];
			if (m.indexCount == 0) {
				continue;
			}
			PushScene pc{};
			pc.model = item.model;
			pc.tintAndAlpha = glm::vec4(item.tint, item.alpha);
			pc.matOverride = glm::vec4(item.emissiveBoost, item.rimBoost, 0.0f, 0.0f);
			vkCmdPushConstants(cmdBuffer, layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushScene), &pc);
			const VkDeviceSize offset = 0;
			vkCmdBindVertexBuffers(cmdBuffer, 0, 1, &m.vertexBuffer.buffer, &offset);
			vkCmdBindIndexBuffer(cmdBuffer, m.indexBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);
			vkCmdDrawIndexed(cmdBuffer, m.indexCount, 1, 0, 0, 0);
		}
	};

	// ---------------- Pass 1: Shadow Map ----------------
	{
		VkClearValue shadowClear{};
		shadowClear.depthStencil = { 1.0f, 0 };
		VkRenderPassBeginInfo rp = vks::initializers::renderPassBeginInfo();
		rp.renderPass = shadowRenderPass_;
		rp.framebuffer = shadowTarget_.framebuffer;
		rp.renderArea.extent = { kShadowMapSize, kShadowMapSize };
		rp.clearValueCount = 1;
		rp.pClearValues = &shadowClear;

		vkCmdBeginRenderPass(cmdBuffer, &rp, VK_SUBPASS_CONTENTS_INLINE);
		VkViewport vp = vks::initializers::viewport(static_cast<float>(kShadowMapSize), static_cast<float>(kShadowMapSize), 0.0f, 1.0f);
		VkRect2D sc = vks::initializers::rect2D(kShadowMapSize, kShadowMapSize, 0, 0);
		vkCmdSetViewport(cmdBuffer, 0, 1, &vp);
		vkCmdSetScissor(cmdBuffer, 0, 1, &sc);
		vkCmdSetDepthBias(cmdBuffer, 1.25f, 0.0f, 1.75f);

		if (env.enableShadows) {
			vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPipeline_);
			vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPipelineLayout_, 0, 1, &sceneUboSets_[frameIndex], 0, nullptr);
			drawBatch(draws.opaque, shadowPipelineLayout_, true);
		}
		vkCmdEndRenderPass(cmdBuffer);
	}

	// ---------------- Pass 2: Native HDR Scene + Sky + VFX ----------------
	{
		std::array<VkClearValue, 2> hdrClear{};
		hdrClear[0].color = { { 0.0f, 0.0f, 0.0f, 1.0f } };
		hdrClear[1].depthStencil = { 1.0f, 0 };

		VkRenderPassBeginInfo rp = vks::initializers::renderPassBeginInfo();
		rp.renderPass = hdrRenderPass_;
		rp.framebuffer = hdrFramebuffer_;
		rp.renderArea.extent = { width_, height_ };
		rp.clearValueCount = static_cast<uint32_t>(hdrClear.size());
		rp.pClearValues = hdrClear.data();

		vkCmdBeginRenderPass(cmdBuffer, &rp, VK_SUBPASS_CONTENTS_INLINE);
		VkViewport vp = vks::initializers::viewport(static_cast<float>(width_), static_cast<float>(height_), 0.0f, 1.0f);
		VkRect2D sc = vks::initializers::rect2D(width_, height_, 0, 0);
		vkCmdSetViewport(cmdBuffer, 0, 1, &vp);
		vkCmdSetScissor(cmdBuffer, 0, 1, &sc);

		// Sky backdrop
		vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, skyPipeline_);
		vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, shadowPipelineLayout_, 0, 1, &sceneUboSets_[frameIndex], 0, nullptr);
		vkCmdDraw(cmdBuffer, 3, 1, 0, 0);

		// Bind scene sets (0 = UBO, 1 = shadowMap)
		std::array<VkDescriptorSet, 2> sets = { sceneUboSets_[frameIndex], shadowSamplerSet_ };
		vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, scenePipelineLayout_, 0, static_cast<uint32_t>(sets.size()), sets.data(), 0, nullptr);

		VkPipeline mainPipe = (env.wireframe && wireframePipeline_ != VK_NULL_HANDLE) ? wireframePipeline_ : opaquePipeline_;
		vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, mainPipe);
		drawBatch(draws.opaque, scenePipelineLayout_, false);

		if (!draws.alpha.empty()) {
			vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, alphaPipeline_);
			drawBatch(draws.alpha, scenePipelineLayout_, false);
		}
		if (!draws.additive.empty()) {
			vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, additivePipeline_);
			drawBatch(draws.additive, scenePipelineLayout_, false);
		}

		vkCmdEndRenderPass(cmdBuffer);
	}

	// ---------------- Pass 3: Bloom Extract + Separable Blur ----------------
	{
		const uint32_t bw = bloomTargetA_.width;
		const uint32_t bh = bloomTargetA_.height;
		VkViewport bvp = vks::initializers::viewport(static_cast<float>(bw), static_cast<float>(bh), 0.0f, 1.0f);
		VkRect2D bsc = vks::initializers::rect2D(bw, bh, 0, 0);
		VkClearValue clearCol{};
		clearCol.color = { { 0.0f, 0.0f, 0.0f, 1.0f } };

		// 3a: Extract bright pass into bloomA
		{
			VkRenderPassBeginInfo rp = vks::initializers::renderPassBeginInfo();
			rp.renderPass = bloomRenderPass_;
			rp.framebuffer = bloomTargetA_.framebuffer;
			rp.renderArea.extent = { bw, bh };
			rp.clearValueCount = 1;
			rp.pClearValues = &clearCol;
			vkCmdBeginRenderPass(cmdBuffer, &rp, VK_SUBPASS_CONTENTS_INLINE);
			vkCmdSetViewport(cmdBuffer, 0, 1, &bvp);
			vkCmdSetScissor(cmdBuffer, 0, 1, &bsc);
			if (env.enableBloom) {
				vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, bloomExtractPipeline_);
				vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, postSingleLayout_, 0, 1, &hdrSamplerSet_, 0, nullptr);
				vkCmdDraw(cmdBuffer, 3, 1, 0, 0);
			}
			vkCmdEndRenderPass(cmdBuffer);
		}

		if (env.enableBloom) {
			// 3b: Horizontal blur bloomA -> bloomB
			{
				VkRenderPassBeginInfo rp = vks::initializers::renderPassBeginInfo();
				rp.renderPass = bloomRenderPass_;
				rp.framebuffer = bloomTargetB_.framebuffer;
				rp.renderArea.extent = { bw, bh };
				rp.clearValueCount = 1;
				rp.pClearValues = &clearCol;
				vkCmdBeginRenderPass(cmdBuffer, &rp, VK_SUBPASS_CONTENTS_INLINE);
				vkCmdSetViewport(cmdBuffer, 0, 1, &bvp);
				vkCmdSetScissor(cmdBuffer, 0, 1, &bsc);
				vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, bloomBlurPipeline_);
				vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, postSingleLayout_, 0, 1, &bloomASamplerSet_, 0, nullptr);
				PushBlur blurPush{ glm::vec2(1.35f / static_cast<float>(bw), 0.0f) };
				vkCmdPushConstants(cmdBuffer, postSingleLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushBlur), &blurPush);
				vkCmdDraw(cmdBuffer, 3, 1, 0, 0);
				vkCmdEndRenderPass(cmdBuffer);
			}
			// 3c: Vertical blur bloomB -> bloomA
			{
				VkRenderPassBeginInfo rp = vks::initializers::renderPassBeginInfo();
				rp.renderPass = bloomRenderPass_;
				rp.framebuffer = bloomTargetA_.framebuffer;
				rp.renderArea.extent = { bw, bh };
				rp.clearValueCount = 1;
				rp.pClearValues = &clearCol;
				vkCmdBeginRenderPass(cmdBuffer, &rp, VK_SUBPASS_CONTENTS_INLINE);
				vkCmdSetViewport(cmdBuffer, 0, 1, &bvp);
				vkCmdSetScissor(cmdBuffer, 0, 1, &bsc);
				vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, bloomBlurPipeline_);
				vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, postSingleLayout_, 0, 1, &bloomBSamplerSet_, 0, nullptr);
				PushBlur blurPush{ glm::vec2(0.0f, 1.35f / static_cast<float>(bh)) };
				vkCmdPushConstants(cmdBuffer, postSingleLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushBlur), &blurPush);
				vkCmdDraw(cmdBuffer, 3, 1, 0, 0);
				vkCmdEndRenderPass(cmdBuffer);
			}
		}
	}

	// ---------------- Pass 4: Tone-Mapping Composite + ImGui Overlay ----------------
	{
		std::array<VkClearValue, 2> finalClear{};
		finalClear[0].color = { { 0.0f, 0.0f, 0.0f, 1.0f } };
		finalClear[1].depthStencil = { 1.0f, 0 };

		VkRenderPassBeginInfo rp = vks::initializers::renderPassBeginInfo();
		rp.renderPass = swapchainRenderPass_;
		rp.framebuffer = swapchainFramebuffer;
		rp.renderArea.extent = { width_, height_ };
		rp.clearValueCount = static_cast<uint32_t>(finalClear.size());
		rp.pClearValues = finalClear.data();

		vkCmdBeginRenderPass(cmdBuffer, &rp, VK_SUBPASS_CONTENTS_INLINE);
		VkViewport vp = vks::initializers::viewport(static_cast<float>(width_), static_cast<float>(height_), 0.0f, 1.0f);
		VkRect2D sc = vks::initializers::rect2D(width_, height_, 0, 0);
		vkCmdSetViewport(cmdBuffer, 0, 1, &vp);
		vkCmdSetScissor(cmdBuffer, 0, 1, &sc);

		vkCmdBindPipeline(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, compositePipeline_);
		vkCmdBindDescriptorSets(cmdBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, compositePipelineLayout_, 0, 1, &compositeSet_, 0, nullptr);

		PushComposite compPC{};
		compPC.bloomStrength = env.enableBloom ? env.bloomStrength : 0.0f;
		compPC.exposure = env.exposure;
		compPC.flash = env.flashAmount;
		compPC.isSrgbSwapchain = isSwapchainSrgb() ? 1.0f : 0.0f;
		vkCmdPushConstants(cmdBuffer, compositePipelineLayout_, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(PushComposite), &compPC);
		vkCmdDraw(cmdBuffer, 3, 1, 0, 0);

		if (uiDrawCallback) {
			uiDrawCallback(cmdBuffer);
		}

		vkCmdEndRenderPass(cmdBuffer);
	}
}

} // namespace aworld
