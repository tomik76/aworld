#pragma once

#include "core/audio.hpp"
#include "core/math_types.hpp"
#include "core/script_vm.hpp"
#include "core/skeleton.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aworld {

enum class ZoneId : uint8_t {
	PrologueLab = 0,
	SubmergedAbyss = 1,
	RuinedOutpost = 2,
	ShatteredChasm = 3,
	SpireFinale = 4
};

enum class PropVisualKind : uint8_t {
	Stone = 0,
	Metal,
	GlowPanel,
	Arch,
	Rock,
	Crystal,
	Monolith,
	LightShaft
};

struct GameInput {
	bool left{ false };
	bool right{ false };
	bool up{ false };
	bool down{ false };
	bool jump{ false };
	bool jumpPressed{ false };
	bool sprint{ false };
	bool action{ false };
	bool actionJustPressed{ false };
	bool actionJustReleased{ false };
	bool kickPressed{ false };
	bool interactPressed{ false };
	float actionHoldTime{ 0.0f };
	float lastReleasedHoldTime{ 0.0f };
};

enum class PlayerState : uint8_t {
	Idle = 0,
	Walk,
	Run,
	Jump,
	Fall,
	Crouch,
	Kick,
	Swim,
	Climb,
	Aim,
	Dead,
	CutsceneLocked
};

struct PlayerActor {
	glm::vec3 pos{ 0.0f };
	glm::vec3 vel{ 0.0f };
	float facing{ 1.0f };
	PlayerState state{ PlayerState::Idle };
	AnimClipId animClip{ AnimClipId::Idle };
	float animTime{ 0.0f };

	bool grounded{ false };
	bool swimming{ false };
	bool hasWeapon{ false };
	bool alive{ true };

	float coyoteTimer{ 0.0f };
	float kickTimer{ 0.0f };
	float climbTimer{ 0.0f };
	float shootPoseTimer{ 0.0f };
	float deathTimer{ 0.0f };
	float oxygen{ 10.0f };
	float maxOxygen{ 10.0f };
	float chargeRatio{ 0.0f };
};

enum class OwnerSide : uint8_t {
	Player = 0,
	Enemy
};

enum class ProjectileKind : uint8_t {
	Bolt = 0,
	MegaBlast,
	EnemyBolt
};

struct Projectile {
	ProjectileKind kind{ ProjectileKind::Bolt };
	OwnerSide owner{ OwnerSide::Player };
	glm::vec3 pos{ 0.0f };
	glm::vec3 vel{ 0.0f };
	float radius{ 0.22f };
	int damage{ 1 };
	float life{ 2.5f };
	bool alive{ true };
};

struct ShieldBarrier {
	OwnerSide owner{ OwnerSide::Player };
	glm::vec3 pos{ 0.0f };
	glm::vec3 size{ 0.22f, 2.15f, 1.50f };
	int hp{ 3 };
	float timer{ 4.5f };
	bool alive{ true };
};

enum class EnemyKind : uint8_t {
	Crawler = 0,
	Sentinel
};

struct EnemyActor {
	uint32_t id{ 0 };
	EnemyKind kind{ EnemyKind::Crawler };
	glm::vec3 pos{ 0.0f };
	glm::vec3 vel{ 0.0f };
	float facing{ -1.0f };
	float patrolMinX{ -5.0f };
	float patrolMaxX{ 5.0f };
	int hp{ 2 };
	bool alive{ true };
	AnimClipId animClip{ AnimClipId::CreatureCrawl };
	float animTime{ 0.0f };
	float actionTimer{ 0.0f };
	float shieldCooldown{ 0.0f };
	float hitCooldown{ 0.0f };
	float deathTimer{ 0.0f };
};

struct AllyActor {
	bool present{ false };
	bool freed{ false };
	bool reachedConsole{ false };
	glm::vec3 pos{ 0.0f };
	float targetX{ 0.0f };
	float facing{ 1.0f };
	AnimClipId animClip{ AnimClipId::Crouch };
	float animTime{ 0.0f };
};

struct SolidBlock {
	AABB bounds{};
	PropVisualKind visual{ PropVisualKind::Stone };
	glm::vec3 color{ 0.25f };
	bool castsShadow{ true };
	bool collapsible{ false };
	bool collapsed{ false };
	float collapseTimer{ -1.0f };
	float collapseDelay{ 0.42f };
	float shakePhase{ 0.0f };
};

struct DecorativeProp {
	PropVisualKind visual{ PropVisualKind::Arch };
	glm::vec3 pos{ 0.0f };
	glm::vec3 scale{ 1.0f };
	float rotYDeg{ 0.0f };
	glm::vec3 color{ 0.3f };
	float alpha{ 1.0f };
	float emissive{ 0.0f };
	bool castsShadow{ false };
};

struct BlastDoor {
	std::string tag;
	AABB bounds{};
	glm::vec3 color{ 0.35f, 0.45f, 0.55f };
	bool open{ false };
	bool reinforced{ false };
	bool broken{ false };
	float openAmount{ 0.0f };
};

struct ConsoleTrigger {
	std::string id;
	glm::vec3 pos{ 0.0f };
	std::string targetDoorTag;
	std::string scriptFlag;
	bool activated{ false };
};

enum class PickupKind : uint8_t {
	EnergySidearm = 0,
	OxygenPod
};

struct PickupItem {
	PickupKind kind{ PickupKind::EnergySidearm };
	glm::vec3 pos{ 0.0f };
	bool collected{ false };
};

struct WaterVolume {
	AABB bounds{};
};

struct HazardZone {
	AABB bounds{};
};

struct ZoneExit {
	AABB bounds{};
	ZoneId nextZone{ ZoneId::RuinedOutpost };
	bool isVictoryBeacon{ false };
};

struct Particle3D {
	glm::vec3 pos{ 0.0f };
	glm::vec3 vel{ 0.0f };
	glm::vec3 color{ 1.0f };
	float size{ 0.14f };
	float life{ 0.6f };
	float maxLife{ 0.6f };
	bool additive{ true };
	bool gravity{ true };
};

struct ZoneAtmosphere {
	glm::vec3 keyLightDir{ glm::normalize(glm::vec3(0.45f, 0.85f, -0.35f)) };
	glm::vec3 keyLightColor{ 0.90f, 0.95f, 1.05f };
	float keyLightIntensity{ 1.35f };
	float ambientStrength{ 0.24f };
	glm::vec3 skyZenith{ 0.03f, 0.06f, 0.14f };
	glm::vec3 skyHorizon{ 0.14f, 0.26f, 0.44f };
	glm::vec3 skyGround{ 0.02f, 0.03f, 0.06f };
	float fogDensity{ 0.018f };
	float fogHeightFalloff{ 0.20f };
	float fogStart{ 10.0f };
};

class GameWorld {
public:
	GameWorld();

	void loadZone(ZoneId zone);
	void respawnCheckpoint();
	void update(float dt, const GameInput& input);

	void grantWeapon();
	void spawnEnemyForTest(EnemyKind kind, const glm::vec3& pos, float facing);
	void spawnProjectileForTest(ProjectileKind kind, OwnerSide owner, const glm::vec3& pos, const glm::vec3& vel);

	[[nodiscard]] static const char* zonePassword(ZoneId zone) noexcept;
	[[nodiscard]] static const char* zoneTitle(ZoneId zone) noexcept;
	[[nodiscard]] static std::optional<ZoneId> zoneFromPassword(const std::string& code);

	[[nodiscard]] ZoneId currentZone() const noexcept { return zone_; }
	[[nodiscard]] const PlayerActor& player() const noexcept { return player_; }
	[[nodiscard]] const AllyActor& ally() const noexcept { return ally_; }
	[[nodiscard]] const std::vector<SolidBlock>& solids() const noexcept { return solids_; }
	[[nodiscard]] const std::vector<DecorativeProp>& props() const noexcept { return props_; }
	[[nodiscard]] const std::vector<BlastDoor>& doors() const noexcept { return doors_; }
	[[nodiscard]] const std::vector<ConsoleTrigger>& consoles() const noexcept { return consoles_; }
	[[nodiscard]] const std::vector<PickupItem>& pickups() const noexcept { return pickups_; }
	[[nodiscard]] const std::vector<WaterVolume>& waterVolumes() const noexcept { return waterVolumes_; }
	[[nodiscard]] const std::vector<EnemyActor>& enemies() const noexcept { return enemies_; }
	[[nodiscard]] const std::vector<Projectile>& projectiles() const noexcept { return projectiles_; }
	[[nodiscard]] const std::vector<ShieldBarrier>& shields() const noexcept { return shields_; }
	[[nodiscard]] const std::vector<Particle3D>& particles() const noexcept { return particles_; }
	[[nodiscard]] const ZoneAtmosphere& atmosphere() const noexcept { return atmosphere_; }
	[[nodiscard]] const ScriptVM& vm() const noexcept { return vm_; }

	[[nodiscard]] glm::vec3 cameraPos() const noexcept { return cameraPos_; }
	[[nodiscard]] glm::vec3 cameraTarget() const noexcept { return cameraTarget_; }
	[[nodiscard]] float flashAmount() const noexcept { return flashAmount_; }
	[[nodiscard]] float underwaterFactor() const noexcept { return underwaterFactor_; }
	[[nodiscard]] const std::string& bannerText() const noexcept { return bannerText_; }
	[[nodiscard]] float bannerTimer() const noexcept { return bannerTimer_; }
	[[nodiscard]] bool victory() const noexcept { return victory_; }
	[[nodiscard]] float rainRate() const noexcept { return (zone_ == ZoneId::PrologueLab) ? 70.0f : 0.0f; }

	[[nodiscard]] std::vector<AudioCue> consumeAudioCues();

private:
	ZoneId zone_{ ZoneId::PrologueLab };
	PlayerActor player_{};
	AllyActor ally_{};
	glm::vec3 checkpointPos_{ 0.0f };
	bool checkpointHasWeapon_{ false };

	ScriptVM vm_;
	ZoneAtmosphere atmosphere_{};

	std::vector<SolidBlock> solids_;
	std::vector<DecorativeProp> props_;
	std::vector<BlastDoor> doors_;
	std::vector<ConsoleTrigger> consoles_;
	std::vector<PickupItem> pickups_;
	std::vector<WaterVolume> waterVolumes_;
	std::vector<HazardZone> hazards_;
	std::vector<ZoneExit> exits_;
	std::vector<EnemyActor> enemies_;
	std::vector<Projectile> projectiles_;
	std::vector<ShieldBarrier> shields_;
	std::vector<Particle3D> particles_;
	std::vector<AudioCue> audioQueue_;

	glm::vec3 cameraPos_{ 0.0f, 3.0f, 14.0f };
	glm::vec3 cameraTarget_{ 0.0f, 1.5f, 0.0f };
	bool camOverrideActive_{ false };
	glm::vec3 camOverridePos_{ 0.0f };
	glm::vec3 camOverrideTarget_{ 0.0f };
	float shakeTimer_{ 0.0f };
	float shakeStrength_{ 0.0f };
	float flashAmount_{ 0.0f };
	float underwaterFactor_{ 0.0f };
	float rainAccum_{ 0.0f };
	float elapsed_{ 0.0f };
	std::string bannerText_;
	float bannerTimer_{ 0.0f };
	uint32_t nextEnemyId_{ 1 };
	bool victory_{ false };

	[[nodiscard]] AABB playerAABB(bool crouched) const noexcept;
	[[nodiscard]] AABB doorCurrentAABB(const BlastDoor& door) const noexcept;
	[[nodiscard]] bool collidesSolid(const AABB& box) const noexcept;
	[[nodiscard]] bool isPointInWater(const glm::vec3& p) const noexcept;
	[[nodiscard]] float supportMaxY(const AABB& box) const noexcept;

	void buildPrologueLab();
	void buildSubmergedAbyss();
	void buildRuinedOutpost();
	void buildShatteredChasm();
	void buildSpireFinale();

	void processVmEvents();
	void updatePlayer(float dt, const GameInput& input);
	void updateAlly(float dt);
	void updateEnemies(float dt);
	void updateProjectiles(float dt);
	void updateShields(float dt);
	void updateDoorsAndTriggers(float dt, const GameInput& input);
	void updateParticles(float dt);
	void updateCamera(float dt);

	void killPlayer(const std::string& reason);
	void openDoorByTag(const std::string& tag);
	void spawnBurst(const glm::vec3& origin, const glm::vec3& color, int count, float speed, bool additive);
	void firePlayerWeapon(float holdTime);
};

} // namespace aworld
