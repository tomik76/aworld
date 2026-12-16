#include "vulkanexamplebase.h"
#include "app/input_state.hpp"
#include "app/renderer.hpp"
#include "core/math_types.hpp"
#include "core/mesh_builder.hpp"
#include "core/skeleton.hpp"
#include "game/game_world.hpp"

#include <algorithm>
#include <cmath>

class VulkanExample : public VulkanExampleBase
{
public:
	aworld::AWorldRenderer renderer_;
	aworld::InputState input_;
	aworld::GameWorld world_;
	aworld::RenderEnvironment env_;

	// Reusable procedural 3D meshes
	uint32_t meshUnitStone_{ 0 };
	uint32_t meshUnitMetal_{ 0 };
	uint32_t meshUnitGlow_{ 0 };
	uint32_t meshArch_{ 0 };
	uint32_t meshRock_{ 0 };
	uint32_t meshCrystal_{ 0 };
	uint32_t meshMonolith_{ 0 };
	uint32_t meshLightShaft_{ 0 };
	uint32_t meshShield_{ 0 };
	uint32_t meshBolt_{ 0 };
	uint32_t meshWater_{ 0 };

	// Articulated humanoid / creature limbs
	uint32_t meshTorso_{ 0 };
	uint32_t meshHead_{ 0 };
	uint32_t meshUpperLimb_{ 0 };
	uint32_t meshLowerLimb_{ 0 };
	uint32_t meshWeapon_{ 0 };

	bool freeFlyCamera_{ false };

	VulkanExample() : VulkanExampleBase()
	{
		title = "SHATTERED HORIZON (aworld)";
		name = "aworld";
		apiVersion = VK_API_VERSION_1_2;
		settings.overlay = true;

		camera.type = Camera::CameraType::firstperson;
		camera.movementSpeed = 9.0f;
		camera.rotationSpeed = 0.35f;
		camera.setPosition(glm::vec3(0.0f, 3.2f, 14.5f));
		camera.setRotation(glm::vec3(6.0f, 0.0f, 0.0f));
		camera.setPerspective(52.0f, static_cast<float>(width) / static_cast<float>(std::max(1u, height)), 0.1f, 220.0f);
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
		meshUnitStone_ = renderer_.uploadMesh(mesh_builder::makeBox(
			glm::vec3(1.0f), glm::vec3(1.0f), glm::vec4(0.82f, 0.22f, 0.0f, 0.55f)));
		meshUnitMetal_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(1.0f), 0.04f, glm::vec3(1.0f), glm::vec4(0.35f, 0.80f, 0.0f, 0.85f)));
		meshUnitGlow_ = renderer_.uploadMesh(mesh_builder::makeBox(
			glm::vec3(1.0f), glm::vec3(1.0f), glm::vec4(0.15f, 0.85f, 3.2f, 0.65f)));

		meshArch_ = renderer_.uploadMesh(mesh_builder::makeArch(
			9.5f, 6.2f, 1.35f, 2.2f, 12, glm::vec3(1.0f), glm::vec4(0.72f, 0.32f, 0.0f, 0.90f)));
		meshRock_ = renderer_.uploadMesh(mesh_builder::makeFacetedRock(
			1.45f, 42u, 0.32f, glm::vec3(1.0f), glm::vec4(0.85f, 0.22f, 0.0f, 0.85f)));
		meshCrystal_ = renderer_.uploadMesh(mesh_builder::makeCrystalCluster(
			2.0f, 0.72f, 7u, glm::vec3(1.0f), glm::vec4(0.18f, 1.1f, 3.0f, 1.2f)));
		meshMonolith_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(2.4f, 6.5f, 1.8f), 0.22f, glm::vec3(1.0f), glm::vec4(0.35f, 0.85f, 0.0f, 1.0f)));
		meshLightShaft_ = renderer_.uploadMesh(mesh_builder::makeQuad(
			1.0f, 1.0f, glm::vec3(1.0f), glm::vec4(0.20f, 0.10f, 2.0f, 0.20f)));

		meshShield_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(0.22f, 2.15f, 1.50f), 0.04f, glm::vec3(1.0f), glm::vec4(0.15f, 0.9f, 2.4f, 1.2f)));
		meshBolt_ = renderer_.uploadMesh(mesh_builder::makeBox(
			glm::vec3(1.0f, 0.16f, 0.16f), glm::vec3(1.0f), glm::vec4(0.10f, 0.5f, 6.0f, 0.4f)));
		meshWater_ = renderer_.uploadMesh(mesh_builder::makeBox(
			glm::vec3(1.0f), glm::vec3(1.0f), glm::vec4(0.15f, 0.8f, 0.2f, 0.8f)));

		meshTorso_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(0.34f, 0.50f, 0.24f), 0.06f, glm::vec3(0.22f, 0.55f, 0.82f), glm::vec4(0.42f, 0.65f, 0.0f, 1.15f)));
		meshHead_ = renderer_.uploadMesh(mesh_builder::makeFacetedRock(
			0.16f, 3u, 0.12f, glm::vec3(0.85f, 0.72f, 0.62f), glm::vec4(0.55f, 0.35f, 0.0f, 1.05f)));
		meshUpperLimb_ = renderer_.uploadMesh(mesh_builder::makeCapsuleLimb(
			0.075f, 0.34f, 8, glm::vec3(0.24f, 0.50f, 0.74f), glm::vec4(0.45f, 0.60f, 0.0f, 1.10f)));
		meshLowerLimb_ = renderer_.uploadMesh(mesh_builder::makeCapsuleLimb(
			0.065f, 0.38f, 8, glm::vec3(0.16f, 0.22f, 0.30f), glm::vec4(0.50f, 0.55f, 0.0f, 1.05f)));
		meshWeapon_ = renderer_.uploadMesh(mesh_builder::makeBeveledPanel(
			glm::vec3(0.36f, 0.12f, 0.09f), 0.02f, glm::vec3(0.35f, 0.90f, 1.0f), glm::vec4(0.20f, 0.90f, 2.2f, 1.0f)));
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
		world_.loadZone(aworld::ZoneId::PrologueLab);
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
		} else if (key == KEY_R) {
			world_.respawnCheckpoint();
		} else if (key == KEY_F5) {
			world_.loadZone(world_.currentZone());
		}
	}

	void emitArticulatedActor(
		aworld::FrameDrawLists& draws,
		const glm::vec3& pos,
		float facing,
		aworld::AnimClipId clip,
		float animTime,
		const glm::vec3& tint,
		bool showWeapon,
		const glm::vec3& scale = glm::vec3(1.0f)) const
	{
		const auto pose = aworld::evaluateClip(clip, animTime);
		glm::mat4 root = glm::translate(glm::mat4(1.0f), pos);
		if (facing < 0.0f) {
			root = glm::rotate(root, glm::radians(180.0f), glm::vec3(0.0f, 1.0f, 0.0f));
		}
		root = glm::scale(root, scale);
		const auto bones = aworld::computeBoneWorldMatrices(pose, root);
		const auto emitBone = [&](aworld::BoneId b, uint32_t meshId) {
			draws.opaque.push_back({ meshId, bones[static_cast<size_t>(b)], tint });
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
		if (showWeapon) {
			emitBone(aworld::BoneId::Weapon, meshWeapon_);
		}
	}

	void render() override
	{
		if (!prepared) {
			return;
		}

		const float dt = std::min(frameTimer, 0.05f);
		input_.updateFromKeyTable(keyDown, dt);

		aworld::GameInput gInput{};
		gInput.left = input_.left;
		gInput.right = input_.right;
		gInput.up = input_.up;
		gInput.down = input_.down;
		gInput.jump = input_.jump;
		gInput.jumpPressed = input_.jumpPressed;
		gInput.sprint = input_.sprint;
		gInput.action = input_.action;
		gInput.actionJustPressed = input_.actionJustPressed;
		gInput.actionJustReleased = input_.actionJustReleased;
		gInput.kickPressed = input_.kickPressed;
		gInput.interactPressed = input_.interactPressed;
		gInput.actionHoldTime = input_.actionHoldTime;
		gInput.lastReleasedHoldTime = input_.lastReleasedHoldTime;

		world_.update(dt, gInput);
		(void)world_.consumeAudioCues();

		// Sync RenderEnvironment with active zone
		const auto& atmo = world_.atmosphere();
		env_.time += dt;
		env_.keyLightDir = atmo.keyLightDir;
		env_.keyLightColor = atmo.keyLightColor;
		env_.keyLightIntensity = atmo.keyLightIntensity;
		env_.ambientStrength = atmo.ambientStrength;
		env_.skyZenith = atmo.skyZenith;
		env_.skyHorizon = atmo.skyHorizon;
		env_.skyGround = atmo.skyGround;
		env_.fogDensity = atmo.fogDensity;
		env_.fogHeightFalloff = atmo.fogHeightFalloff;
		env_.fogStart = atmo.fogStart;
		env_.flashAmount = world_.flashAmount();
		env_.underwaterMode = world_.underwaterFactor();

		const float aspect = static_cast<float>(width) / static_cast<float>(std::max(1u, height));
		glm::mat4 projMat = glm::perspective(glm::radians(50.0f), aspect, 0.1f, 220.0f);
		projMat[1][1] *= -1.0f;

		glm::mat4 viewMat(1.0f);
		if (freeFlyCamera_) {
			viewMat = camera.matrices.view;
			env_.cameraPos = glm::vec3(glm::inverse(viewMat)[3]);
			env_.lightFocus = world_.player().pos;
		} else {
			env_.cameraPos = world_.cameraPos();
			viewMat = glm::lookAt(env_.cameraPos, world_.cameraTarget(), glm::vec3(0.0f, 1.0f, 0.0f));
			env_.lightFocus = world_.cameraTarget();
		}
		env_.viewProj = projMat * viewMat;

		// Dynamic point lights (projectiles, shields, pickups, consoles, crystals)
		env_.pointLights.clear();
		const auto addLight = [&](const glm::vec3& pos, float radius, const glm::vec3& col, float intensity) {
			if (env_.pointLights.size() < 16) {
				env_.pointLights.push_back({ pos, radius, col, intensity });
			}
		};

		for (const auto& p : world_.projectiles()) {
			const bool isMega = (p.kind == aworld::ProjectileKind::MegaBlast);
			const glm::vec3 col = (p.owner == aworld::OwnerSide::Player)
				? (isMega ? glm::vec3(0.35f, 0.95f, 1.0f) : glm::vec3(1.0f, 0.55f, 0.22f))
				: glm::vec3(1.0f, 0.22f, 0.20f);
			addLight(p.pos, isMega ? 11.0f : 7.0f, col, isMega ? 5.5f : 3.6f);
		}
		for (const auto& s : world_.shields()) {
			const glm::vec3 col = (s.owner == aworld::OwnerSide::Player)
				? glm::vec3(0.25f, 0.88f, 1.0f)
				: glm::vec3(1.0f, 0.30f, 0.28f);
			addLight(s.pos, 7.5f, col, 2.8f);
		}
		for (const auto& pk : world_.pickups()) {
			if (!pk.collected) {
				addLight(pk.pos, 6.5f, glm::vec3(0.25f, 0.95f, 1.0f), 3.0f);
			}
		}
		for (const auto& c : world_.consoles()) {
			addLight(c.pos + glm::vec3(0.0f, 1.0f, 0.0f), 6.0f,
				c.activated ? glm::vec3(0.3f, 1.0f, 0.5f) : glm::vec3(1.0f, 0.72f, 0.25f), 2.4f);
		}
		for (const auto& prop : world_.props()) {
			if (prop.visual == aworld::PropVisualKind::Crystal) {
				addLight(prop.pos + glm::vec3(0.0f, 1.2f, 0.0f), 10.0f, prop.color, 2.8f);
			}
		}

		// Build 3D scene draw lists
		aworld::FrameDrawLists draws;

		// Solid blocks
		for (const auto& s : world_.solids()) {
			if (s.collapsed) {
				continue;
			}
			glm::vec3 c = s.bounds.center();
			if (s.collapsible && s.collapseTimer >= 0.0f) {
				c.x += std::sin(s.shakePhase) * 0.09f;
			}
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), s.bounds.size());
			const uint32_t meshId = (s.visual == aworld::PropVisualKind::Metal) ? meshUnitMetal_ : meshUnitStone_;
			draws.opaque.push_back({ meshId, m, s.color, 1.0f, 0.0f, 0.0f, s.castsShadow });
		}

		// Blast doors
		for (const auto& d : world_.doors()) {
			if (d.broken || d.openAmount >= 0.98f) {
				continue;
			}
			const glm::vec3 sz = d.bounds.size();
			const float lift = d.openAmount * sz.y;
			const glm::vec3 center = d.bounds.center() + glm::vec3(0.0f, lift * 0.5f, 0.0f);
			const glm::vec3 drawSz(sz.x, sz.y * (1.0f - d.openAmount), sz.z);
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), center) * glm::scale(glm::mat4(1.0f), drawSz);
			draws.opaque.push_back({ meshUnitMetal_, m, d.color, 1.0f, d.reinforced ? 0.5f : 0.0f, 0.3f, true });
		}

		// Consoles
		for (const auto& c : world_.consoles()) {
			const glm::mat4 stand = glm::translate(glm::mat4(1.0f), c.pos + glm::vec3(0.0f, 0.55f, 0.0f)) *
				glm::scale(glm::mat4(1.0f), glm::vec3(0.55f, 1.1f, 0.45f));
			draws.opaque.push_back({ meshUnitMetal_, stand, glm::vec3(0.24f, 0.28f, 0.36f) });

			const glm::mat4 screen = glm::translate(glm::mat4(1.0f), c.pos + glm::vec3(0.0f, 1.15f, 0.16f)) *
				glm::scale(glm::mat4(1.0f), glm::vec3(0.42f, 0.26f, 0.18f));
			const glm::vec3 screenCol = c.activated ? glm::vec3(0.25f, 1.0f, 0.55f) : glm::vec3(1.0f, 0.72f, 0.22f);
			draws.opaque.push_back({ meshUnitGlow_, screen, screenCol, 1.0f, 1.5f, 0.0f, false });
		}

		// Pickups
		for (const auto& pk : world_.pickups()) {
			if (pk.collected) {
				continue;
			}
			const float bob = std::sin(env_.time * 3.5f) * 0.12f;
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), pk.pos + glm::vec3(0.0f, bob, 0.0f)) *
				glm::rotate(glm::mat4(1.0f), env_.time * 1.8f, glm::vec3(0.0f, 1.0f, 0.0f));
			if (pk.kind == aworld::PickupKind::EnergySidearm) {
				draws.opaque.push_back({ meshWeapon_, glm::scale(m, glm::vec3(1.6f)), glm::vec3(0.35f, 0.95f, 1.0f), 1.0f, 2.2f, 0.5f, false });
			} else {
				draws.opaque.push_back({ meshCrystal_, glm::scale(m, glm::vec3(0.35f)), glm::vec3(0.25f, 0.95f, 1.0f), 1.0f, 2.5f, 0.4f, false });
			}
		}

		// Decorative props & light shafts
		for (const auto& prop : world_.props()) {
			glm::mat4 m = glm::translate(glm::mat4(1.0f), prop.pos);
			if (std::abs(prop.rotYDeg) > 0.01f) {
				m = glm::rotate(m, glm::radians(prop.rotYDeg), glm::vec3(0.0f, 1.0f, 0.0f));
			}
			m = glm::scale(m, prop.scale);

			if (prop.visual == aworld::PropVisualKind::LightShaft) {
				draws.alpha.push_back({ meshLightShaft_, m, prop.color, prop.alpha, prop.emissive, 0.0f, false });
			} else {
				uint32_t meshId = meshRock_;
				switch (prop.visual) {
				case aworld::PropVisualKind::Arch:     meshId = meshArch_; break;
				case aworld::PropVisualKind::Crystal:  meshId = meshCrystal_; break;
				case aworld::PropVisualKind::Monolith: meshId = meshMonolith_; break;
				default:                               meshId = meshRock_; break;
				}
				draws.opaque.push_back({ meshId, m, prop.color, 1.0f, prop.emissive, 0.2f, prop.castsShadow });
			}
		}

		// Water surfaces
		for (const auto& w : world_.waterVolumes()) {
			const glm::vec3 c = w.bounds.center();
			const glm::vec3 sz = w.bounds.size();
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), c) * glm::scale(glm::mat4(1.0f), sz);
			draws.alpha.push_back({ meshWater_, m, glm::vec3(0.10f, 0.45f, 0.62f), 0.30f, 0.2f, 0.4f, false });
		}

		// Protagonist
		const auto& pl = world_.player();
		emitArticulatedActor(draws, pl.pos, pl.facing, pl.animClip, pl.animTime, glm::vec3(1.0f), pl.hasWeapon);

		// Ally (Zone 3)
		const auto& ally = world_.ally();
		if (ally.present) {
			emitArticulatedActor(draws, ally.pos, ally.facing, ally.animClip, ally.animTime, glm::vec3(0.45f, 1.25f, 0.72f), false);
		}

		// Enemies
		for (const auto& e : world_.enemies()) {
			const bool isCrawler = (e.kind == aworld::EnemyKind::Crawler);
			const glm::vec3 tint = isCrawler ? glm::vec3(1.05f, 0.38f, 1.15f) : glm::vec3(1.25f, 0.35f, 0.35f);
			const glm::vec3 scale = isCrawler ? glm::vec3(0.95f, 0.72f, 1.05f) : glm::vec3(1.08f, 1.08f, 1.08f);
			emitArticulatedActor(draws, e.pos, e.facing, e.animClip, e.animTime, tint, !isCrawler, scale);
		}

		// Shields
		for (const auto& sh : world_.shields()) {
			const glm::vec3 col = (sh.owner == aworld::OwnerSide::Player)
				? glm::vec3(0.30f, 0.92f, 1.0f)
				: glm::vec3(1.0f, 0.32f, 0.28f);
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), sh.pos);
			draws.alpha.push_back({ meshShield_, m, col, 0.48f, 1.6f, 0.7f, false });
		}

		// Projectiles
		for (const auto& p : world_.projectiles()) {
			const bool isMega = (p.kind == aworld::ProjectileKind::MegaBlast);
			const glm::vec3 col = (p.owner == aworld::OwnerSide::Player)
				? (isMega ? glm::vec3(0.35f, 0.98f, 1.0f) : glm::vec3(1.0f, 0.50f, 0.20f))
				: glm::vec3(1.0f, 0.22f, 0.20f);
			const glm::vec3 sc = isMega ? glm::vec3(2.2f, 3.2f, 3.2f) : glm::vec3(1.0f);
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), p.pos) * glm::scale(glm::mat4(1.0f), sc);
			draws.additive.push_back({ meshBolt_, m, col, 0.95f, isMega ? 6.0f : 4.2f, 0.3f, false });
		}

		// 3D Particles
		for (const auto& pt : world_.particles()) {
			const float lifeFrac = std::max(0.0f, pt.life / std::max(0.01f, pt.maxLife));
			const glm::mat4 m = glm::translate(glm::mat4(1.0f), pt.pos) *
				glm::scale(glm::mat4(1.0f), glm::vec3(pt.size * (0.5f + 0.5f * lifeFrac)));
			if (pt.additive) {
				draws.additive.push_back({ meshUnitGlow_, m, pt.color, lifeFrac, 2.5f, 0.0f, false });
			} else {
				draws.opaque.push_back({ meshUnitStone_, m, pt.color, 1.0f, 0.0f, 0.0f, false });
			}
		}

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
			const auto z = world_.currentZone();
			const auto& pl = world_.player();
			overlay->text("%s [%s]", aworld::GameWorld::zoneTitle(z), aworld::GameWorld::zonePassword(z));
			if (!world_.bannerText().empty() && world_.bannerTimer() > 0.0f) {
				overlay->text(">> %s", world_.bannerText().c_str());
			}
			overlay->text("Status: %s | Weapon: %s",
				pl.alive ? (world_.victory() ? "ESCAPED" : "ALIVE") : "DEAD",
				pl.hasWeapon ? "Energy Sidearm" : "Unarmed");
			if (pl.hasWeapon) {
				overlay->text("Charge: %.0f%% (Tap:Bolt / Hold:Shield / Full:Mega)", pl.chargeRatio * 100.0f);
			}
			if (pl.swimming || pl.oxygen < pl.maxOxygen) {
				overlay->text("Oxygen: %.0f%%", (pl.oxygen / pl.maxOxygen) * 100.0f);
			}
			overlay->text("Controls: A/D Move | Shift Run | Space/W Jump | S Crouch");
			overlay->text("K/X Kick | E Use Console | J/Z/Ctrl Weapon | R Respawn");
		}

		if (overlay->header("Zones (Passwords)")) {
			if (overlay->button("LAB0: Prologue")) { world_.loadZone(aworld::ZoneId::PrologueLab); }
			if (overlay->button("ABYS: Submerged Abyss")) { world_.loadZone(aworld::ZoneId::SubmergedAbyss); }
			if (overlay->button("OUTP: Ruined Outpost")) { world_.loadZone(aworld::ZoneId::RuinedOutpost); }
			if (overlay->button("CHSM: Shattered Chasm")) { world_.loadZone(aworld::ZoneId::ShatteredChasm); }
			if (overlay->button("SPIR: Spire Finale")) { world_.loadZone(aworld::ZoneId::SpireFinale); }
		}

		if (overlay->header("Renderer & Debug")) {
			overlay->checkBox("Shadows", &env_.enableShadows);
			overlay->checkBox("Bloom", &env_.enableBloom);
			overlay->checkBox("Atmospheric Fog", &env_.enableFog);
			overlay->checkBox("Wireframe", &env_.wireframe);
			overlay->checkBox("Free-Fly Camera (F2)", &freeFlyCamera_);
			overlay->text("Active VM Tasks: %u", static_cast<uint32_t>(world_.vm().activeTaskCount()));
		}
	}
};

VULKAN_EXAMPLE_MAIN()
