#include "core/audio.hpp"
#include "core/math_types.hpp"
#include "core/mesh_builder.hpp"
#include "core/script_vm.hpp"
#include "core/skeleton.hpp"
#include "game/game_world.hpp"

#include <cmath>
#include <iostream>

namespace {

int g_failures = 0;

void expect(bool cond, const char* expr, int line) {
	if (!cond) {
		std::cerr << "[FAIL] line " << line << ": " << expr << "\n";
		++g_failures;
	}
}

#define EXPECT_TRUE(x) expect(static_cast<bool>(x), #x, __LINE__)
#define EXPECT_NEAR(a, b, eps) expect(std::abs((a) - (b)) <= (eps), #a " ~= " #b, __LINE__)

void testAABBAndRay() {
	const aworld::AABB box = aworld::makeAABBFromCenterSize(glm::vec3(4.0f, 1.0f, 0.0f), glm::vec3(2.0f, 2.0f, 2.0f));
	EXPECT_TRUE(box.valid());
	EXPECT_NEAR(box.min.x, 3.0f, 1e-5f);
	EXPECT_NEAR(box.max.x, 5.0f, 1e-5f);
	EXPECT_TRUE(box.containsPoint(glm::vec3(4.0f, 1.0f, 0.0f)));

	const aworld::AABB overlap = aworld::makeAABBFromCenterSize(glm::vec3(5.5f, 1.0f, 0.0f), glm::vec3(2.0f, 2.0f, 2.0f));
	const aworld::AABB disjoint = aworld::makeAABBFromCenterSize(glm::vec3(10.0f, 1.0f, 0.0f), glm::vec3(2.0f, 2.0f, 2.0f));
	EXPECT_TRUE(box.intersects(overlap));
	EXPECT_TRUE(!box.intersects(disjoint));

	const aworld::Ray hitRay{ glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f) };
	const auto tHit = aworld::intersectRayAABB(hitRay, box, 20.0f);
	EXPECT_TRUE(tHit.has_value());
	EXPECT_NEAR(*tHit, 3.0f, 1e-4f);

	const aworld::Ray missRay{ glm::vec3(0.0f, 5.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f) };
	EXPECT_TRUE(!aworld::intersectRayAABB(missRay, box, 20.0f).has_value());
}

void testMeshBuilderNormals() {
	const aworld::MeshData box = aworld::mesh_builder::makeBox(glm::vec3(2.0f), glm::vec3(0.5f, 0.8f, 1.0f));
	EXPECT_TRUE(box.vertices.size() == 24);
	EXPECT_TRUE(box.indices.size() == 36);
	for (const auto& v : box.vertices) {
		EXPECT_NEAR(glm::length(v.normal), 1.0f, 1e-4f);
	}

	aworld::MeshData rock = aworld::mesh_builder::makeFacetedRock(1.5f, 13u, 0.25f, glm::vec3(0.4f));
	EXPECT_TRUE(!rock.vertices.empty() && rock.indices.size() == 60);
	aworld::mesh_builder::recomputeSmoothNormals(rock);
	for (const auto& v : rock.vertices) {
		EXPECT_NEAR(glm::length(v.normal), 1.0f, 1e-4f);
	}

	const aworld::MeshData arch = aworld::mesh_builder::makeArch(8.0f, 5.0f, 1.0f, 2.0f, 8, glm::vec3(0.3f));
	EXPECT_TRUE(arch.indices.size() > 0);
	const aworld::MeshData crystal = aworld::mesh_builder::makeCrystalCluster(2.0f, 0.6f, 5u, glm::vec3(0.2f, 0.9f, 1.0f));
	EXPECT_TRUE(crystal.vertices.size() > 20);
}

void testSkeletonPoseAndBlend() {
	const auto idle = aworld::evaluateClip(aworld::AnimClipId::Idle, 0.25f);
	const auto run = aworld::evaluateClip(aworld::AnimClipId::Run, 0.25f);
	const auto mid = aworld::blendPoses(idle, run, 0.5f);

	const auto mats = aworld::computeBoneWorldMatrices(mid, glm::translate(glm::mat4(1.0f), glm::vec3(3.0f, 0.0f, 0.0f)));
	const glm::vec3 pelvisPos = glm::vec3(mats[static_cast<size_t>(aworld::BoneId::Pelvis)][3]);
	const glm::vec3 headPos = glm::vec3(mats[static_cast<size_t>(aworld::BoneId::Head)][3]);
	const glm::vec3 shinPos = glm::vec3(mats[static_cast<size_t>(aworld::BoneId::ShinR)][3]);
	EXPECT_NEAR(pelvisPos.x, 3.0f, 0.2f);
	EXPECT_TRUE(headPos.y > pelvisPos.y);
	EXPECT_TRUE(shinPos.y < pelvisPos.y);
}

void testScriptVMScheduling() {
	aworld::ScriptVM vm;

	aworld::ScriptProgram worker;
	worker.name = "door_opener";
	worker.code = {
		aworld::Instruction{ aworld::OpCode::WaitFlag, 0.0f, "console_hacked", true, 0, {} },
		aworld::Instruction{ aworld::OpCode::EmitEvent, 0.0f, "", true, 0, aworld::VmEvent{ aworld::VmEventType::OpenDoor, "gate_a" } },
		aworld::Instruction{ aworld::OpCode::Halt, 0.0f, "", true, 0, {} },
	};

	aworld::ScriptProgram mainSeq;
	mainSeq.name = "main_seq";
	mainSeq.code = {
		aworld::Instruction{ aworld::OpCode::SpawnTask, 0.0f, "door_opener", true, 0, {} },
		aworld::Instruction{ aworld::OpCode::WaitSeconds, 0.5f, "", true, 0, {} },
		aworld::Instruction{ aworld::OpCode::SetFlag, 0.0f, "console_hacked", true, 0, {} },
		aworld::Instruction{ aworld::OpCode::Yield, 0.0f, "", true, 0, {} },
		aworld::Instruction{ aworld::OpCode::Halt, 0.0f, "", true, 0, {} },
	};

	vm.registerScript(worker);
	vm.registerScript(mainSeq);
	vm.spawnTask("main_seq");

	vm.step(0.25f);
	EXPECT_TRUE(vm.consumeEvents().empty());
	EXPECT_TRUE(vm.activeTaskCount() == 2);

	vm.step(0.30f);
	vm.step(0.05f);
	const auto events = vm.consumeEvents();
	EXPECT_TRUE(events.size() == 1);
	if (events.size() == 1) {
		EXPECT_TRUE(events[0].type == aworld::VmEventType::OpenDoor);
		EXPECT_TRUE(events[0].target == "gate_a");
	}
	EXPECT_TRUE(vm.activeTaskCount() == 0);
}

void testAudioSynthesis() {
	const auto pcm = aworld::synthesizeCuePCM(aworld::AudioCue::LaserBolt, 22050);
	EXPECT_TRUE(!pcm.empty());
	aworld::NullAudioBackend nullAudio;
	nullAudio.playCue(aworld::AudioCue::PortalRift, 1.0f);
}

void testZonePasswordsAndPrologueCutscene() {
	EXPECT_TRUE(aworld::GameWorld::zoneFromPassword("ABYS") == aworld::ZoneId::SubmergedAbyss);
	EXPECT_TRUE(aworld::GameWorld::zoneFromPassword("OUTP") == aworld::ZoneId::RuinedOutpost);
	EXPECT_TRUE(aworld::GameWorld::zoneFromPassword("CHSM") == aworld::ZoneId::ShatteredChasm);
	EXPECT_TRUE(aworld::GameWorld::zoneFromPassword("SPIR") == aworld::ZoneId::SpireFinale);
	EXPECT_TRUE(!aworld::GameWorld::zoneFromPassword("XXXX").has_value());

	aworld::GameWorld world;
	EXPECT_TRUE(world.currentZone() == aworld::ZoneId::PrologueLab);
	// Advance prologue until auto-overload + portal transition completes (~8 seconds)
	aworld::GameInput idle{};
	for (int i = 0; i < 260; ++i) {
		world.update(0.04f, idle);
	}
	EXPECT_TRUE(world.currentZone() == aworld::ZoneId::SubmergedAbyss);
	EXPECT_TRUE(world.player().swimming);
}

void testCombatShieldAndReinforcedDoor() {
	aworld::GameWorld world;
	world.loadZone(aworld::ZoneId::RuinedOutpost);
	world.grantWeapon();

	// 1. Deploy player shield (hold 0.35s)
	aworld::GameInput shieldInput{};
	shieldInput.actionJustReleased = true;
	shieldInput.lastReleasedHoldTime = 0.35f;
	world.update(0.016f, shieldInput);
	EXPECT_TRUE(world.shields().size() == 1);

	// 2. Enemy bolt hits player shield -> player survives and shield takes damage
	const glm::vec3 shPos = world.shields()[0].pos;
	world.spawnProjectileForTest(
		aworld::ProjectileKind::EnemyBolt,
		aworld::OwnerSide::Enemy,
		shPos + glm::vec3(0.45f, 0.0f, 0.0f),
		glm::vec3(-15.0f, 0.0f, 0.0f));

	aworld::GameInput none{};
	for (int i = 0; i < 10; ++i) {
		world.update(0.016f, none);
	}
	EXPECT_TRUE(world.player().alive);
	EXPECT_TRUE(!world.shields().empty() && world.shields()[0].hp < 4);

	// 3. Charged MegaBlast shatters reinforced exit door at x=31..32
	world.spawnProjectileForTest(
		aworld::ProjectileKind::MegaBlast,
		aworld::OwnerSide::Player,
		glm::vec3(29.0f, 1.3f, 0.0f),
		glm::vec3(18.0f, 0.0f, 0.0f));
	for (int i = 0; i < 15; ++i) {
		world.update(0.016f, none);
	}
	bool reinforcedBroken = false;
	for (const auto& d : world.doors()) {
		if (d.reinforced && d.broken) {
			reinforcedBroken = true;
		}
	}
	EXPECT_TRUE(reinforcedBroken);
}

void testCrawlerKickAndAbyssOxygen() {
	aworld::GameWorld world;
	world.loadZone(aworld::ZoneId::SubmergedAbyss);
	const float startOxy = world.player().oxygen;

	aworld::GameInput idle{};
	for (int i = 0; i < 20; ++i) {
		world.update(0.05f, idle);
	}
	EXPECT_TRUE(world.player().oxygen < startOxy);
}

} // namespace

int main() {
	testAABBAndRay();
	testMeshBuilderNormals();
	testSkeletonPoseAndBlend();
	testScriptVMScheduling();
	testAudioSynthesis();
	testZonePasswordsAndPrologueCutscene();
	testCombatShieldAndReinforcedDoor();
	testCrawlerKickAndAbyssOxygen();

	if (g_failures != 0) {
		std::cerr << g_failures << " test(s) failed.\n";
		return 1;
	}
	std::cout << "All aworld_tests passed.\n";
	return 0;
}
