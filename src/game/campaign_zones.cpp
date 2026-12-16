#include "game/game_world.hpp"

namespace aworld {

void GameWorld::buildPrologueLab() {
	atmosphere_.keyLightDir = glm::normalize(glm::vec3(0.25f, 0.85f, 0.45f));
	atmosphere_.keyLightColor = glm::vec3(0.75f, 0.88f, 1.15f);
	atmosphere_.keyLightIntensity = 1.25f;
	atmosphere_.ambientStrength = 0.22f;
	atmosphere_.skyZenith = glm::vec3(0.02f, 0.04f, 0.10f);
	atmosphere_.skyHorizon = glm::vec3(0.10f, 0.18f, 0.34f);
	atmosphere_.skyGround = glm::vec3(0.02f, 0.03f, 0.05f);
	atmosphere_.fogDensity = 0.014f;
	atmosphere_.fogStart = 12.0f;

	player_.pos = glm::vec3(-4.0f, 0.0f, 0.0f);
	player_.hasWeapon = false;

	// Floor & walls
	solids_.push_back({ { { -14.0f, -1.0f, -6.0f }, { 18.0f, 0.0f, 6.0f } }, PropVisualKind::Metal, { 0.15f, 0.18f, 0.24f }, true });
	solids_.push_back({ { { -12.0f, 0.0f, -4.0f }, { -9.5f, 7.0f, 4.0f } }, PropVisualKind::Metal, { 0.18f, 0.22f, 0.30f }, true });
	solids_.push_back({ { { 12.0f, 0.0f, -4.0f }, { 14.5f, 7.0f, 4.0f } }, PropVisualKind::Metal, { 0.18f, 0.22f, 0.30f }, true });

	// Lab pillars & reactor frame
	props_.push_back({ PropVisualKind::Arch, { 0.0f, 0.0f, -3.5f }, { 1.1f, 1.1f, 1.0f }, 0.0f, { 0.22f, 0.28f, 0.40f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Monolith, { 6.0f, 3.2f, -2.2f }, { 0.8f, 1.0f, 0.8f }, 0.0f, { 0.18f, 0.35f, 0.55f }, 1.0f, 0.4f, false });
	props_.push_back({ PropVisualKind::Crystal, { 6.0f, 1.2f, 0.0f }, { 0.9f, 1.2f, 0.9f }, 0.0f, { 0.22f, 0.90f, 1.0f }, 1.0f, 3.2f, false });
	props_.push_back({ PropVisualKind::LightShaft, { -2.0f, 3.8f, -3.0f }, { 1.6f, 7.5f, 0.2f }, 0.0f, { 0.35f, 0.60f, 1.0f }, 0.18f, 0.8f, false });
	props_.push_back({ PropVisualKind::LightShaft, { 4.0f, 3.8f, -3.0f }, { 1.6f, 7.5f, 0.2f }, 0.0f, { 0.35f, 0.60f, 1.0f }, 0.18f, 0.8f, false });

	consoles_.push_back({ "lab_console", { 3.5f, 0.0f, 0.0f }, "", "start_overload", false });

	// Lightning loop
	ScriptProgram lightning;
	lightning.name = "lab_lightning";
	lightning.code = {
		{ OpCode::WaitSeconds, 2.2f, "", true, 0, {} },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::Flash, "", {}, {}, 0.70f } },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::Shake, "", {}, {}, 0.10f, 0.25f } },
		{ OpCode::WaitSeconds, 3.0f, "", true, 0, {} },
		{ OpCode::Jump, 0.0f, "", true, 0, {} },
	};

	// Auto trigger fallback after 5.5s so watching the intro also pulls into Abyss
	ScriptProgram autoTrigger;
	autoTrigger.name = "lab_auto";
	autoTrigger.code = {
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::SetBanner, "LAB: WALK TO CONSOLE (E) OR STAND BY...", {}, {}, 3.6f } },
		{ OpCode::WaitSeconds, 5.5f, "", true, 0, {} },
		{ OpCode::SetFlag, 0.0f, "start_overload", true, 0, {} },
		{ OpCode::Halt, 0.0f, "", true, 0, {} },
	};

	ScriptProgram overload;
	overload.name = "lab_overload";
	overload.code = {
		{ OpCode::WaitFlag, 0.0f, "start_overload", true, 0, {} },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::SetBanner, "PARTICLE BEAM OVERLOAD!", {}, {}, 2.5f } },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::CamCut, "", { 4.2f, 2.8f, 10.5f }, { 5.2f, 1.8f, 0.0f } } },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::Shake, "", {}, {}, 0.28f, 2.0f } },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::Flash, "", {}, {}, 0.80f } },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::SpawnBurst, "", { 6.0f, 1.6f, 0.0f }, { 0.3f, 0.95f, 1.0f } } },
		{ OpCode::WaitSeconds, 1.2f, "", true, 0, {} },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::SetBanner, "DIMENSIONAL RIFT OPENED!", {}, {}, 2.0f } },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::Flash, "", {}, {}, 1.0f } },
		{ OpCode::WaitSeconds, 1.0f, "", true, 0, {} },
		{ OpCode::EmitEvent, 0.0f, "", true, 0, VmEvent{ VmEventType::ZoneTransition, "ABYS" } },
		{ OpCode::Halt, 0.0f, "", true, 0, {} },
	};

	vm_.registerScript(std::move(lightning));
	vm_.registerScript(std::move(autoTrigger));
	vm_.registerScript(std::move(overload));
	vm_.spawnTask("lab_lightning");
	vm_.spawnTask("lab_auto");
	vm_.spawnTask("lab_overload");
}

void GameWorld::buildSubmergedAbyss() {
	atmosphere_.keyLightDir = glm::normalize(glm::vec3(0.35f, 0.90f, -0.25f));
	atmosphere_.keyLightColor = glm::vec3(0.65f, 0.92f, 1.05f);
	atmosphere_.keyLightIntensity = 1.35f;
	atmosphere_.ambientStrength = 0.26f;
	atmosphere_.skyZenith = glm::vec3(0.02f, 0.08f, 0.16f);
	atmosphere_.skyHorizon = glm::vec3(0.10f, 0.34f, 0.48f);
	atmosphere_.skyGround = glm::vec3(0.01f, 0.04f, 0.08f);
	atmosphere_.fogDensity = 0.022f;
	atmosphere_.fogStart = 8.0f;

	// Starts submerged deep in the alien pool; swim up!
	player_.pos = glm::vec3(-4.0f, -6.5f, 0.0f);
	player_.hasWeapon = false;

	// Underwater pool walls & floor
	solids_.push_back({ { { -10.0f, -9.0f, -5.0f }, { 8.0f, -7.8f, 5.0f } }, PropVisualKind::Stone, { 0.12f, 0.18f, 0.24f }, true });
	solids_.push_back({ { { -10.0f, -8.0f, -5.0f }, { -7.5f, 6.0f, 5.0f } }, PropVisualKind::Stone, { 0.14f, 0.18f, 0.24f }, true });
	// Shoreline platform rising out of pool on right
	solids_.push_back({ { { 3.5f, -8.0f, -5.0f }, { 34.0f, 0.0f, 5.0f } }, PropVisualKind::Stone, { 0.18f, 0.20f, 0.26f }, true });
	// Stepping ledge on right shore
	solids_.push_back({ { { 18.0f, 0.0f, -3.5f }, { 21.5f, 1.2f, 3.5f } }, PropVisualKind::Stone, { 0.22f, 0.24f, 0.30f }, true });

	waterVolumes_.push_back({ { { -8.0f, -8.0f, -4.5f }, { 3.5f, 0.1f, 4.5f } } });
	pickups_.push_back({ PickupKind::OxygenPod, { -1.5f, -3.2f, 0.0f }, false });

	// Alien cavern scenery
	props_.push_back({ PropVisualKind::LightShaft, { -2.0f, -2.5f, -1.5f }, { 2.2f, 8.0f, 0.2f }, 0.0f, { 0.25f, 0.85f, 1.0f }, 0.22f, 1.2f, false });
	props_.push_back({ PropVisualKind::Crystal, { -5.0f, -7.8f, 1.2f }, { 1.0f, 1.4f, 1.0f }, 0.0f, { 0.20f, 0.90f, 1.0f }, 1.0f, 2.8f, false });
	props_.push_back({ PropVisualKind::Arch, { 11.0f, 0.0f, -3.4f }, { 1.2f, 1.1f, 1.0f }, 0.0f, { 0.20f, 0.22f, 0.30f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Rock, { 8.0f, 0.8f, -2.4f }, { 1.4f, 1.2f, 1.4f }, 20.0f, { 0.24f, 0.22f, 0.28f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Crystal, { 26.0f, 0.0f, -1.5f }, { 1.1f, 1.5f, 1.1f }, 0.0f, { 0.45f, 0.85f, 1.0f }, 1.0f, 2.5f, false });

	// Crawlers on the shore (kick with K/X or sprint-jump over!)
	spawnEnemyForTest(EnemyKind::Crawler, { 13.5f, 0.0f, 0.0f }, -1.0f);
	spawnEnemyForTest(EnemyKind::Crawler, { 25.0f, 0.0f, 0.0f }, -1.0f);

	exits_.push_back({ { { 31.0f, 0.0f, -2.0f }, { 33.5f, 4.0f, 2.0f } }, ZoneId::RuinedOutpost, false });
}

void GameWorld::buildRuinedOutpost() {
	atmosphere_.keyLightDir = glm::normalize(glm::vec3(0.45f, 0.82f, -0.35f));
	atmosphere_.keyLightColor = glm::vec3(0.92f, 0.95f, 1.08f);
	atmosphere_.keyLightIntensity = 1.45f;
	atmosphere_.ambientStrength = 0.24f;
	atmosphere_.skyZenith = glm::vec3(0.03f, 0.05f, 0.13f);
	atmosphere_.skyHorizon = glm::vec3(0.16f, 0.24f, 0.42f);
	atmosphere_.skyGround = glm::vec3(0.02f, 0.03f, 0.06f);
	atmosphere_.fogDensity = 0.016f;
	atmosphere_.fogStart = 10.0f;

	player_.pos = glm::vec3(-4.0f, 0.0f, 0.0f);
	player_.hasWeapon = false;

	// Floor & upper bridge
	solids_.push_back({ { { -10.0f, -1.0f, -5.0f }, { 38.0f, 0.0f, 5.0f } }, PropVisualKind::Metal, { 0.16f, 0.18f, 0.25f }, true });
	solids_.push_back({ { { -10.0f, 0.0f, -4.0f }, { -7.5f, 8.0f, 4.0f } }, PropVisualKind::Metal, { 0.18f, 0.22f, 0.30f }, true });
	solids_.push_back({ { { 4.5f, 1.6f, -2.2f }, { 9.5f, 2.2f, 2.2f } }, PropVisualKind::Metal, { 0.24f, 0.28f, 0.36f }, true });

	// Energy Sidearm pickup right before the first door
	pickups_.push_back({ PickupKind::EnergySidearm, { 1.5f, 0.8f, 0.0f }, false });

	// Console + standard BlastDoor
	consoles_.push_back({ "outpost_console", { 7.2f, 2.2f, 0.0f }, "entry_gate", "", false });
	doors_.push_back({ "entry_gate", { { 11.5f, 0.0f, -1.6f }, { 12.2f, 4.2f, 1.6f } }, { 0.30f, 0.65f, 0.90f }, false, false, false, 0.0f });

	// Sentinel duel in corridor
	spawnEnemyForTest(EnemyKind::Sentinel, { 22.0f, 0.0f, 0.0f }, -1.0f);

	// Reinforced blast door at exit (requires charged MegaBlast >= 0.70s!)
	doors_.push_back({ "reinforced_exit", { { 31.0f, 0.0f, -1.8f }, { 32.0f, 4.5f, 1.8f } }, { 0.95f, 0.42f, 0.22f }, false, true, false, 0.0f });
	exits_.push_back({ { { 34.5f, 0.0f, -2.0f }, { 37.5f, 4.0f, 2.0f } }, ZoneId::ShatteredChasm, false });

	props_.push_back({ PropVisualKind::Arch, { 16.0f, 0.0f, -3.5f }, { 1.0f, 1.0f, 1.0f }, 0.0f, { 0.20f, 0.24f, 0.34f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Monolith, { 26.0f, 3.2f, -2.5f }, { 1.0f, 1.0f, 1.0f }, 0.0f, { 0.22f, 0.28f, 0.40f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Crystal, { 30.2f, 0.0f, 1.8f }, { 0.9f, 1.1f, 0.9f }, 0.0f, { 1.0f, 0.42f, 0.20f }, 1.0f, 2.5f, false });
}

void GameWorld::buildShatteredChasm() {
	atmosphere_.keyLightDir = glm::normalize(glm::vec3(0.55f, 0.78f, -0.35f));
	atmosphere_.keyLightColor = glm::vec3(0.95f, 0.85f, 1.05f);
	atmosphere_.keyLightIntensity = 1.40f;
	atmosphere_.ambientStrength = 0.24f;
	atmosphere_.skyZenith = glm::vec3(0.06f, 0.04f, 0.14f);
	atmosphere_.skyHorizon = glm::vec3(0.28f, 0.18f, 0.42f);
	atmosphere_.skyGround = glm::vec3(0.03f, 0.02f, 0.06f);
	atmosphere_.fogDensity = 0.016f;
	atmosphere_.fogStart = 12.0f;

	player_.pos = glm::vec3(-4.0f, 0.0f, 0.0f);
	player_.hasWeapon = true;

	// Starting ledge
	solids_.push_back({ { { -9.0f, -1.0f, -5.0f }, { 2.5f, 0.0f, 5.0f } }, PropVisualKind::Stone, { 0.20f, 0.18f, 0.28f }, true });
	// Collapsing stone bridges over the chasm
	solids_.push_back({ { { 4.2f, -0.8f, -2.0f }, { 7.6f, 0.0f, 2.0f } }, PropVisualKind::Stone, { 0.40f, 0.30f, 0.44f }, true, true, false, -1.0f, 0.44f, 0.0f });
	solids_.push_back({ { { 9.5f, -0.6f, -2.0f }, { 12.8f, 0.2f, 2.0f } }, PropVisualKind::Stone, { 0.40f, 0.30f, 0.44f }, true, true, false, -1.0f, 0.44f, 0.0f });
	// Main cliff & ally chamber
	solids_.push_back({ { { 14.5f, -1.0f, -5.0f }, { 42.0f, 0.0f, 5.0f } }, PropVisualKind::Stone, { 0.18f, 0.18f, 0.26f }, true });

	// Sentinel guarding the cell
	spawnEnemyForTest(EnemyKind::Sentinel, { 22.0f, 0.0f, 0.0f }, -1.0f);

	// Imprisoned alien companion + cell console -> companion unlocks conduit_gate
	ally_.present = true;
	ally_.freed = false;
	ally_.pos = glm::vec3(18.0f, 0.0f, 0.0f);
	ally_.targetX = 28.5f;
	consoles_.push_back({ "cell_console", { 16.5f, 0.0f, 0.0f }, "", "free_ally", false });
	doors_.push_back({ "conduit_gate", { { 32.0f, 0.0f, -1.8f }, { 33.0f, 4.6f, 1.8f } }, { 0.30f, 0.90f, 0.65f }, false, false, false, 0.0f });

	exits_.push_back({ { { 38.0f, 0.0f, -2.0f }, { 41.0f, 4.0f, 2.0f } }, ZoneId::SpireFinale, false });

	props_.push_back({ PropVisualKind::Rock, { 5.8f, -4.0f, -4.5f }, { 2.2f, 3.0f, 2.2f }, 35.0f, { 0.20f, 0.16f, 0.28f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Arch, { 24.0f, 0.0f, -3.5f }, { 1.1f, 1.1f, 1.0f }, 0.0f, { 0.24f, 0.20f, 0.36f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Crystal, { 28.8f, 0.0f, -1.2f }, { 0.9f, 1.4f, 0.9f }, 0.0f, { 0.35f, 1.0f, 0.65f }, 1.0f, 2.6f, false });
}

void GameWorld::buildSpireFinale() {
	atmosphere_.keyLightDir = glm::normalize(glm::vec3(-0.45f, 0.75f, -0.45f));
	atmosphere_.keyLightColor = glm::vec3(1.10f, 0.78f, 0.68f);
	atmosphere_.keyLightIntensity = 1.55f;
	atmosphere_.ambientStrength = 0.26f;
	atmosphere_.skyZenith = glm::vec3(0.08f, 0.04f, 0.16f);
	atmosphere_.skyHorizon = glm::vec3(0.55f, 0.26f, 0.32f);
	atmosphere_.skyGround = glm::vec3(0.04f, 0.02f, 0.06f);
	atmosphere_.fogDensity = 0.013f;
	atmosphere_.fogStart = 14.0f;

	player_.pos = glm::vec3(-4.0f, 0.0f, 0.0f);
	player_.hasWeapon = true;

	solids_.push_back({ { { -9.0f, -1.0f, -5.0f }, { 16.0f, 0.0f, 5.0f } }, PropVisualKind::Metal, { 0.22f, 0.20f, 0.28f }, true });
	solids_.push_back({ { { 17.5f, -0.6f, -2.0f }, { 21.5f, 0.2f, 2.0f } }, PropVisualKind::Stone, { 0.45f, 0.28f, 0.35f }, true, true, false, -1.0f, 0.45f, 0.0f });
	solids_.push_back({ { { 23.0f, -1.0f, -5.0f }, { 42.0f, 0.0f, 5.0f } }, PropVisualKind::Metal, { 0.22f, 0.20f, 0.28f }, true });

	spawnEnemyForTest(EnemyKind::Sentinel, { 9.5f, 0.0f, 0.0f }, -1.0f);
	spawnEnemyForTest(EnemyKind::Sentinel, { 29.0f, 0.0f, 0.0f }, -1.0f);

	// Final reinforced gate before Escape Beacon
	doors_.push_back({ "spire_gate", { { 33.5f, 0.0f, -1.8f }, { 34.4f, 4.6f, 1.8f } }, { 1.0f, 0.45f, 0.22f }, false, true, false, 0.0f });
	exits_.push_back({ { { 37.5f, 0.0f, -2.0f }, { 40.5f, 4.5f, 2.0f } }, ZoneId::SpireFinale, true });

	props_.push_back({ PropVisualKind::Monolith, { 6.0f, 4.2f, -4.5f }, { 1.4f, 1.4f, 1.4f }, 0.0f, { 0.26f, 0.22f, 0.34f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Monolith, { 26.0f, 4.2f, -4.5f }, { 1.4f, 1.4f, 1.4f }, 0.0f, { 0.26f, 0.22f, 0.34f }, 1.0f, 0.0f, false });
	props_.push_back({ PropVisualKind::Crystal, { 39.0f, 0.2f, 0.0f }, { 1.5f, 2.2f, 1.5f }, 0.0f, { 0.35f, 0.95f, 1.0f }, 1.0f, 4.0f, false });
	props_.push_back({ PropVisualKind::LightShaft, { 39.0f, 5.0f, 0.0f }, { 2.4f, 10.0f, 0.4f }, 0.0f, { 0.35f, 0.95f, 1.0f }, 0.25f, 1.8f, false });
}

} // namespace aworld
