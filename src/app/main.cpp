#include "vulkanexamplebase.h"
#include "core/math_types.hpp"

#include <array>

class VulkanExample : public VulkanExampleBase
{
public:
	VulkanExample() : VulkanExampleBase()
	{
		title = "SHATTERED HORIZON (aworld)";
		name = "aworld";
		apiVersion = VK_API_VERSION_1_2;
		settings.overlay = true;
		defaultClearColor = { { 0.03f, 0.05f, 0.11f, 1.0f } };

		camera.type = Camera::CameraType::lookat;
		camera.setPosition(glm::vec3(0.0f, 1.5f, -12.0f));
		camera.setRotation(glm::vec3(0.0f));
		camera.setPerspective(50.0f, static_cast<float>(width) / static_cast<float>(height), 0.1f, 256.0f);
	}

	~VulkanExample() override = default;

	void prepare() override
	{
		VulkanExampleBase::prepare();
		prepared = true;
	}

	void render() override
	{
		if (!prepared) {
			return;
		}

		VulkanExampleBase::prepareFrame();

		const VkCommandBuffer cmdBuffer = drawCmdBuffers[currentBuffer];
		VkCommandBufferBeginInfo cmdBufInfo = vks::initializers::commandBufferBeginInfo();
		VK_CHECK_RESULT(vkBeginCommandBuffer(cmdBuffer, &cmdBufInfo));

		std::array<VkClearValue, 2> clearValues{};
		clearValues[0].color = defaultClearColor;
		clearValues[1].depthStencil = { 1.0f, 0 };

		VkRenderPassBeginInfo rpBegin = vks::initializers::renderPassBeginInfo();
		rpBegin.renderPass = renderPass;
		rpBegin.renderArea.extent.width = width;
		rpBegin.renderArea.extent.height = height;
		rpBegin.clearValueCount = static_cast<uint32_t>(clearValues.size());
		rpBegin.pClearValues = clearValues.data();
		rpBegin.framebuffer = frameBuffers[currentImageIndex];

		vkCmdBeginRenderPass(cmdBuffer, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

		VkViewport viewport = vks::initializers::viewport(static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f);
		vkCmdSetViewport(cmdBuffer, 0, 1, &viewport);
		VkRect2D scissor = vks::initializers::rect2D(width, height, 0, 0);
		vkCmdSetScissor(cmdBuffer, 0, 1, &scissor);

		drawUI(cmdBuffer);

		vkCmdEndRenderPass(cmdBuffer);
		VK_CHECK_RESULT(vkEndCommandBuffer(cmdBuffer));

		VulkanExampleBase::submitFrame();
	}

	void OnUpdateUIOverlay(vks::UIOverlay* overlay) override
	{
		if (overlay->header("SHATTERED HORIZON")) {
			overlay->text("Milestone 1 Baseline Active");
		}
	}
};

VULKAN_EXAMPLE_MAIN()
