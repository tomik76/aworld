#include "vulkanexamplebase.h"
#include "app/input_state.hpp"
#include "app/renderer.hpp"
#include "core/math_types.hpp"
#include "core/mesh_builder.hpp"
#include "core/script_vm.hpp"
#include "core/skeleton.hpp"

#include <array>
#include <cmath>

class VulkanExample : public VulkanExampleBase
{
public:
	aworld::AWorldRenderer renderer_;
	aworld::InputState input_;
	aworld::ScriptVM vm_;
	aworld::RenderEnvironment env_;

	// Mesh handles
	uint32_t meshGround_{ 0 };
	uint32_t meshMonolith_{ 0 };
	uint32_t meshArch_{ 0 };
	uint32_t meshRock_{ 0 };
	uint32_t meshCrystal_{ 0 };
	uint32_t meshShield_{ 0 };
	uint32_t meshBolt_{ 0 };
	uint32_t meshTorso_{ 0 };
	uint32_t meshHead_{ 0 };
	uint32_t meshUpperLimb_{ 0 };
	uint32_t meshLowerLimb_{ 0 };
	uint32_t meshWeapon_{ 0 };

	bool freeFlyCamera_{ false };
	float animTime_{ 0.0f };
	aworld::AnimClipId activeClip_{ aworld::AnimClipId::Run };

	VulkanExample() : VulkanExampleBase()
	{
		title = "SHATTERED HORIZON (aworld)";
		name = "aworld";
		apiVersion = VK_API_VERSION_1_2;
		settings.overlay = true;

		camera.type = Camera::CameraType::firstperson;
		camera.movementSpeed = 9.0f;
		camera.rotationSpeed = 0.35f;
		camera.setPosition(glm::vec3(0.0f, 3.2f, 15.5f));
		camera.setRotation(glm::vec3(8.0f, 0.0f, 0.0f));
		camera.setPerspective(52.0f, static_cast<float>(width) / static_cast<float>(height), 0.1f, 220.0f);
	}

	~VulkanExample() override
	{
		renderer_.destroy();
	}

	void getEnabledFeatures() override
	{
		if (deviceFeatures.fillModeNonSolid) {
			enabledFeatures.fillModeNonSolid = VK_TRUE;
		}
	}

	void initMeshes()
	{
		using namespace aworld;
		meshGround_ = renderer_.uploadMesh(mesh_builder::makeBox(
			glm::vec3(36.0f, 1.0f, 16.0f),
			glm::vec3(0.14f, 0.16f, 0.22f),
			glm::vec4(0.82f, 0.20f, 0.0f, 0.45f)));

		meshMonolith_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(2.4f, 6.5f, 1.8f),
			0.22f,
			glm::vec3(0.20f, 0.25f, 0.36f),
			glm::vec4(0.35f, 0.85f, 0.0f, 1.0f)));

		meshArch_ = renderer_.uploadMesh(mesh_builder::makeArch(
			9.5f, 6.2f, 1.35f, 2.2f, 12,
			glm::vec3(0.18f, 0.20f, 0.28f),
			glm::vec4(0.72f, 0.32f, 0.0f, 0.90f)));

		meshRock_ = renderer_.uploadMesh(mesh_builder::makeFacetedRock(
			1.45f, 42u, 0.32f,
			glm::vec3(0.24f, 0.22f, 0.28f),
			glm::vec4(0.85f, 0.22f, 0.0f, 0.85f)));

		meshCrystal_ = renderer_.uploadMesh(mesh_builder::makeCrystalCluster(
			2.6f, 0.85f, 7u,
			glm::vec3(0.22f, 0.85f, 1.0f),
			glm::vec4(0.18f, 1.1f, 3.2f, 1.2f)));

		meshShield_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(0.18f, 2.2f, 1.6f),
			0.05f,
			glm::vec3(0.25f, 0.88f, 1.0f),
			glm::vec4(0.15f, 0.9f, 2.4f, 1.2f)));

		meshBolt_ = renderer_.uploadMesh(mesh_builder::makeBox(
			glm::vec3(0.95f, 0.14f, 0.14f),
			glm::vec3(1.0f, 0.35f, 0.20f),
			glm::vec4(0.10f, 0.5f, 6.0f, 0.4f)));

		// Articulated 3D protagonist parts
		meshTorso_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(0.34f, 0.50f, 0.24f),
			0.06f,
			glm::vec3(0.22f, 0.55f, 0.82f),
			glm::vec4(0.42f, 0.65f, 0.0f, 1.15f)));
		meshHead_ = renderer_.uploadMesh(mesh_builder::makeFacetedRock(
			0.16f, 3u, 0.12f,
			glm::vec3(0.85f, 0.72f, 0.62f),
			glm::vec4(0.55f, 0.35f, 0.0f, 1.05f)));
		meshUpperLimb_ = renderer_.uploadMesh(mesh_builder::makeCapsuleLimb(
			0.075f, 0.34f, 8,
			glm::vec3(0.24f, 0.50f, 0.74f),
			glm::vec4(0.45f, 0.60f, 0.0f, 1.10f)));
		meshLowerLimb_ = renderer_.uploadMesh(mesh_builder::makeCapsuleLimb(
			0.065f, 0.38f, 8,
			glm::vec3(0.16f, 0.22f, 0.30f),
			glm::vec4(0.50f, 0.55f, 0.0f, 1.05f)));
		meshWeapon_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(0.36f, 0.12f, 0.09f),
			0.02f,
			glm::vec3(0.35f, 0.90f, 1.0f),
			glm::vec4(0.20f, 0.90f, 2.2f, 1.0f)));
	}

	void initDemoVM()
	{
		using namespace aworld;
		vm_.clear();
		ScriptProgram ambientPulse;
		ambientPulse.name = "ambient_cycle";
		ambientPulse.code = {
			Instruction{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::SetBanner, "ZONE PREVIEW: SHATTERED HORIZON" } },
			Instruction{ OpCode::WaitSeconds, 3.0f, "", true, 0, {} },
			Instruction{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::Flash, "", {}, {}, 0.45f } },
			Instruction{ OpCode::WaitSeconds, 2.5f, "", true, 0, {} },
			Instruction{ OpCode::Jump, 0.0f, "", true, 1, {} },
		};
		vm_.registerScript(std::move(ambientPulse));
		vm_.spawnTask("ambient_cycle");
	}

	void prepare() override
	{
		VulkanExampleBase::prepare();

		renderer_.init(
			vulkanDevice,
			queue,
			renderPass,
			swapChain.colorFormat,
			depthFormat,
			pipelineCache,
			width,
			height,
			getShadersPath(),
			[this](const std::string& path, VkShaderStageFlagBits stage) {
				return loadShader(path, stage);
			});

		initMeshes();
		initDemoVM();
		prepared = true;
	}

	void windowResized() override
	{
		renderer_.resize(width, height);
	}

	void keyPressed(uint32_t key) override
	{
		if (key == KEY_F2) {
			freeFlyCamera_ = !freeFlyCamera_;
		}
	}

	void render() override
	{
		if (!prepared) {
			return;
		}

		const float dt = std::min(frameTimer, 0.05f);
		animTime_ += dt;
		input_.updateFromKeyTable(keyDown, dt);

		vm_.step(dt);
		for (const auto& ev : vm_.consumeEvents()) {
			if (ev.type == aworld::VmEventType::Flash) {
				env_.flashAmount = std::max(env_.flashAmount, ev.scalarA);
			}
		}
		env_.flashAmount = std::max(0.0f, env_.flashAmount - dt * 1.4f);
		env_.time = animTime_;

		// Camera setup
		glm::mat4 viewMat(1.0f);
		glm::mat4 projMat = glm::perspective(glm::radians(50.0f), static_cast<float>(width) / static_cast<float>(height), 0.1f, 220.0f);
		projMat[1][1] *= -1.0f;

		if (freeFlyCamera_) {
			viewMat = camera.matrices.view;
			env_.cameraPos = glm::vec3(glm::inverse(viewMat)[3]);
		} else {
			const float camX = std::sin(animTime_ * 0.35f) * 2.5f;
			env_.cameraPos = glm::vec3(camX, 3.6f, 14.5f);
			viewMat = glm::lookAt(env_.cameraPos, glm::vec3(camX * 0.4f, 2.0f, 0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
		}
		env_.viewProj = projMat * viewMat;
		env_.lightFocus = glm::vec3(0.0f, 1.5f, 0.0f);

		// Dynamic point lights
		env_.pointLights.clear();
		env_.pointLights.push_back({ glm::vec3(-4.5f, 1.8f, 1.2f), 11.0f, glm::vec3(0.15f, 0.85f, 1.0f), 3.4f });
		const float boltX = std::fmod(animTime_ * 12.0f, 18.0f) - 9.0f;
		env_.pointLights.push_back({ glm::vec3(boltX, 1.6f, 0.0f), 7.5f, glm::vec3(1.0f, 0.35f, 0.18f), 4.0f });
		env_.pointLights.push_back({ glm::vec3(4.5f, 3.0f, -1.5f), 12.0f, glm::vec3(0.55f, 0.45f, 1.0f), 2.8f });

		// Build 3D scene draw list
		aworld::FrameDrawLists draws;
		draws.opaque.push_back({ meshGround_, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.5f, 0.0f)) });
		draws.opaque.push_back({ meshArch_, glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -3.2f)) });
		draws.opaque.push_back({ meshMonolith_, glm::translate(glm::mat4(1.0f), glm::vec3(5.8f, 3.25f, -1.8f)) });
		draws.opaque.push_back({ meshRock_, glm::translate(glm::mat4(1.0f), glm::vec3(-6.8f, 0.7f, -2.0f)) });
		draws.opaque.push_back({ meshRock_, glm::translate(glm::mat4(1.0f), glm::vec3(8.5f, 0.8f, 1.5f)) * glm::scale(glm::mat4(1.0f), glm::vec3(1.2f)) });
		draws.opaque.push_back({ meshCrystal_, glm::translate(glm::mat4(1.0f), glm::vec3(-4.5f, 0.0f, 1.2f)) });

		// Articulated 3D character pose
		const auto pose = aworld::evaluateClip(activeClip_, animTime_);
		const glm::mat4 charRoot = glm::translate(glm::mat4(1.0f), glm::vec3(-0.8f, 0.0f, 0.0f));
		const auto bones = aworld::computeBoneWorldMatrices(pose, charRoot);
		const auto emitBone = [&](aworld::BoneId b, uint32_t meshId) {
			draws.opaque.push_back({ meshId, bones[static_cast<size_t>(b)] });
		};
		emitBone(aworld::BoneId::Torso, meshTorso_);
		emitBone(aworld::BoneId::Head, meshHead_);
		emitBone(aworld::BoneId::UpperArmL, meshUpperLimb_);
		emitBone(aworld::BoneId::LowerArmL, meshLowerLimb_);
		emitBone(aworld::BoneId::UpperArmR, meshUpperLimb_);
		emitBone(aworld::BoneId::LowerArmR, meshLowerLimb_);
		emitBone(aworld::BoneId::ThighL, meshUpperLimb_);
		emitBone(aworld::BoneId::ShinL, meshLowerLimb_);
		emitBone(aworld::BoneId::ThighR, meshUpperLimb_);
		emitBone(aworld::BoneId::ShinR, meshLowerLimb_);
		emitBone(aworld::BoneId::Weapon, meshWeapon_);

		// Translucent 3D shield & additive laser bolt
		draws.alpha.push_back({
			meshShield_,
			glm::translate(glm::mat4(1.0f), glm::vec3(1.8f, 1.15f, 0.0f)),
			glm::vec3(0.30f, 0.90f, 1.0f),
			0.45f,
			1.5f,
			0.6f,
			false
		});
		draws.additive.push_back({
			meshBolt_,
			glm::translate(glm::mat4(1.0f), glm::vec3(boltX, 1.55f, 0.0f)),
			glm::vec3(1.0f, 0.45f, 0.20f),
			0.95f,
			4.0f,
			0.2f,
			false
		});

		VulkanExampleBase::prepareFrame();

		const VkCommandBuffer cmdBuffer = drawCmdBuffers[currentBuffer];
		VkCommandBufferBeginInfo cmdBufInfo = vks::initializers::commandBufferBeginInfo();
		VK_CHECK_RESULT(vkBeginCommandBuffer(cmdBuffer, &cmdBufInfo));

		renderer_.recordFrame(
			cmdBuffer,
			currentBuffer,
			frameBuffers[currentImageIndex],
			env_,
			draws,
			[this](VkCommandBuffer cb) { drawUI(cb); });

		VK_CHECK_RESULT(vkEndCommandBuffer(cmdBuffer));
		VulkanExampleBase::submitFrame();
	}

	void OnUpdateUIOverlay(vks::UIOverlay* overlay) override
	{
		if (overlay->header("SHATTERED HORIZON")) {
			overlay->text("Renderer: HDR + PCF Shadows + Bloom");
			overlay->checkBox("Shadows", &env_.enableShadows);
			overlay->checkBox("Bloom", &env_.enableBloom);
			overlay->checkBox("Atmospheric Fog", &env_.enableFog);
			overlay->checkBox("Wireframe", &env_.wireframe);
			overlay->checkBox("Free-Fly Camera (F2)", &freeFlyCamera_);
			overlay->text("Active VM Tasks: %u", static_cast<uint32_t>(vm_.activeTaskCount()));
			if (overlay->button("Trigger Flash")) {
				env_.flashAmount = 0.7f;
			}
		}
	}
};

VULKAN_EXAMPLE_MAIN()
