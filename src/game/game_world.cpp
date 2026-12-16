#include "game/game_world.hpp"

#include <algorithm>
#include <cmath>

namespace aworld {

namespace {

constexpr float kGravity = -22.0f;
constexpr float kJumpSpeed = 9.4f;
constexpr float kWalkSpeed = 4.3f;
constexpr float kRunSpeed = 7.4f;
constexpr float kPlayerWidth = 0.62f;
constexpr float kPlayerStandHeight = 1.78f;
constexpr float kPlayerCrouchHeight = 1.06f;

uint32_t quickHash(uint32_t x) noexcept {
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	return x;
}

float randSigned(uint32_t seed) noexcept {
	const float u = static_cast<float>(quickHash(seed) & 0xFFFFu) / 65535.0f;
	return u * 2.0f - 1.0f;
}

} // namespace

GameWorld::GameWorld() {
	loadZone(ZoneId::PrologueLab);
}

const char* GameWorld::zonePassword(ZoneId zone) noexcept {
	switch (zone) {
	case ZoneId::PrologueLab:    return "LAB0";
	case ZoneId::SubmergedAbyss: return "ABYS";
	case ZoneId::RuinedOutpost:  return "OUTP";
	case ZoneId::ShatteredChasm: return "CHSM";
	case ZoneId::SpireFinale:    return "SPIR";
	}
	return "LAB0";
}

const char* GameWorld::zoneTitle(ZoneId zone) noexcept {
	switch (zone) {
	case ZoneId::PrologueLab:    return "PROLOGUE: THE EXPERIMENT";
	case ZoneId::SubmergedAbyss: return "ZONE 1: SUBMERGED ABYSS";
	case ZoneId::RuinedOutpost:  return "ZONE 2: RUINED OUTPOST";
	case ZoneId::ShatteredChasm: return "ZONE 3: SHATTERED CHASM";
	case ZoneId::SpireFinale:    return "ZONE 4: SPIRE FINALE";
	}
	return "SHATTERED HORIZON";
}

std::optional<ZoneId> GameWorld::zoneFromPassword(const std::string& code) {
	if (code == "LAB0") return ZoneId::PrologueLab;
	if (code == "ABYS") return ZoneId::SubmergedAbyss;
	if (code == "OUTP") return ZoneId::RuinedOutpost;
	if (code == "CHSM") return ZoneId::ShatteredChasm;
	if (code == "SPIR") return ZoneId::SpireFinale;
	return std::nullopt;
}

void GameWorld::grantWeapon() {
	player_.hasWeapon = true;
}

void GameWorld::spawnEnemyForTest(EnemyKind kind, const glm::vec3& pos, float facing) {
	EnemyActor e{};
	e.id = nextEnemyId_++;
	e.kind = kind;
	e.pos = pos;
	e.facing = facing;
	e.patrolMinX = pos.x - 3.0f;
	e.patrolMaxX = pos.x + 3.0f;
	e.hp = (kind == EnemyKind::Sentinel) ? 3 : 2;
	e.animClip = (kind == EnemyKind::Sentinel) ? AnimClipId::SentinelAlert : AnimClipId::CreatureCrawl;
	enemies_.push_back(e);
}

void GameWorld::spawnProjectileForTest(ProjectileKind kind, OwnerSide owner, const glm::vec3& pos, const glm::vec3& vel) {
	Projectile p{};
	p.kind = kind;
	p.owner = owner;
	p.pos = pos;
	p.vel = vel;
	p.radius = (kind == ProjectileKind::MegaBlast) ? 0.45f : 0.22f;
	p.damage = (kind == ProjectileKind::MegaBlast) ? 5 : 1;
	projectiles_.push_back(p);
}

void GameWorld::loadZone(ZoneId zone) {
	zone_ = zone;
	vm_.clear();
	solids_.clear();
	props_.clear();
	doors_.clear();
	consoles_.clear();
	pickups_.clear();
	waterVolumes_.clear();
	hazards_.clear();
	exits_.clear();
	enemies_.clear();
	projectiles_.clear();
	shields_.clear();
	particles_.clear();
	audioQueue_.clear();

	ally_ = AllyActor{};
	camOverrideActive_ = false;
	shakeTimer_ = 0.0f;
	shakeStrength_ = 0.0f;
	flashAmount_ = 0.30f;
	underwaterFactor_ = 0.0f;
	elapsed_ = 0.0f;
	nextEnemyId_ = 1;
	victory_ = false;

	player_ = PlayerActor{};

	switch (zone) {
	case ZoneId::PrologueLab:    buildPrologueLab(); break;
	case ZoneId::SubmergedAbyss: buildSubmergedAbyss(); break;
	case ZoneId::RuinedOutpost:  buildRuinedOutpost(); break;
	case ZoneId::ShatteredChasm: buildShatteredChasm(); break;
	case ZoneId::SpireFinale:    buildSpireFinale(); break;
	}

	checkpointPos_ = player_.pos;
	checkpointHasWeapon_ = player_.hasWeapon;
	cameraTarget_ = player_.pos + glm::vec3(0.0f, 1.5f, 0.0f);
	cameraPos_ = cameraTarget_ + glm::vec3(0.0f, 2.0f, 13.5f);
	bannerText_ = zoneTitle(zone_);
	bannerTimer_ = 3.5f;
}

void GameWorld::respawnCheckpoint() {
	if (victory_) {
		loadZone(ZoneId::PrologueLab);
		return;
	}
	player_.pos = checkpointPos_;
	player_.vel = glm::vec3(0.0f);
	player_.facing = 1.0f;
	player_.state = PlayerState::Idle;
	player_.animClip = AnimClipId::Idle;
	player_.animTime = 0.0f;
	player_.alive = true;
	player_.oxygen = player_.maxOxygen;
	player_.hasWeapon = checkpointHasWeapon_;
	player_.deathTimer = 0.0f;
	player_.kickTimer = 0.0f;
	player_.shootPoseTimer = 0.0f;
	player_.chargeRatio = 0.0f;

	projectiles_.clear();
	shields_.clear();
	for (auto& s : solids_) {
		if (s.collapsible) {
			s.collapsed = false;
			s.collapseTimer = -1.0f;
		}
	}
	flashAmount_ = 0.25f;
	bannerText_ = "CHECKPOINT RESTORED";
	bannerTimer_ = 1.8f;
}

AABB GameWorld::playerAABB(bool crouched) const noexcept {
	const float h = crouched ? kPlayerCrouchHeight : kPlayerStandHeight;
	return AABB{
		glm::vec3(player_.pos.x - 0.5f * kPlayerWidth, player_.pos.y, -0.35f),
		glm::vec3(player_.pos.x + 0.5f * kPlayerWidth, player_.pos.y + h, 0.35f)
	};
}

AABB GameWorld::doorCurrentAABB(const BlastDoor& door) const noexcept {
	if (door.broken || door.openAmount >= 0.90f) {
		return AABB{ glm::vec3(0.0f), glm::vec3(-1.0f) };
	}
	const float h = door.bounds.max.y - door.bounds.min.y;
	const float lift = door.openAmount * h;
	return AABB{
		glm::vec3(door.bounds.min.x, door.bounds.min.y + lift, door.bounds.min.z),
		door.bounds.max
	};
}

bool GameWorld::collidesSolid(const AABB& box) const noexcept {
	for (const auto& s : solids_) {
		if (!s.collapsed && box.intersects(s.bounds)) {
			return true;
		}
	}
	for (const auto& d : doors_) {
		const AABB db = doorCurrentAABB(d);
		if (db.valid() && box.intersects(db)) {
			return true;
		}
	}
	return false;
}

float GameWorld::supportMaxY(const AABB& box) const noexcept {
	float top = -1e9f;
	for (const auto& s : solids_) {
		if (!s.collapsed && box.intersects(s.bounds)) {
			top = std::max(top, s.bounds.max.y);
		}
	}
	for (const auto& d : doors_) {
		const AABB db = doorCurrentAABB(d);
		if (db.valid() && box.intersects(db)) {
			top = std::max(top, db.max.y);
		}
	}
	return top;
}

bool GameWorld::isPointInWater(const glm::vec3& p) const noexcept {
	for (const auto& w : waterVolumes_) {
		if (w.bounds.containsPoint(p)) {
			return true;
		}
	}
	return false;
}

void GameWorld::openDoorByTag(const std::string& tag) {
	for (auto& d : doors_) {
		if (d.tag == tag && !d.open) {
			d.open = true;
			audioQueue_.push_back(AudioCue::DoorShatter);
		}
	}
}

void GameWorld::update(float dt, const GameInput& input) {
	const float stepDt = clampf(dt, 0.0f, 0.05f);
	if (stepDt <= 0.0f) {
		return;
	}
	elapsed_ += stepDt;
	flashAmount_ = std::max(0.0f, flashAmount_ - stepDt * 1.4f);
	bannerTimer_ = std::max(0.0f, bannerTimer_ - stepDt);
	shakeTimer_ = std::max(0.0f, shakeTimer_ - stepDt);

	vm_.step(stepDt);
	processVmEvents();

	// Ambient rain particles in Prologue
	if (rainRate() > 0.0f) {
		rainAccum_ += rainRate() * stepDt;
		while (rainAccum_ >= 1.0f) {
			rainAccum_ -= 1.0f;
			const uint32_t seed = static_cast<uint32_t>(elapsed_ * 1000.0f) + static_cast<uint32_t>(particles_.size() * 17u);
			Particle3D r{};
			r.pos = glm::vec3(player_.pos.x + randSigned(seed) * 11.0f, 8.5f, randSigned(seed + 3u) * 3.5f);
			r.vel = glm::vec3(-1.4f, -15.5f, 0.0f);
			r.color = glm::vec3(0.45f, 0.65f, 0.95f);
			r.size = 0.07f;
			r.life = 0.65f;
			r.maxLife = 0.65f;
			r.additive = true;
			r.gravity = false;
			particles_.push_back(r);
		}
	}

	updatePlayer(stepDt, input);
	updateAlly(stepDt);
	updateEnemies(stepDt);
	updateProjectiles(stepDt);
	updateShields(stepDt);
	updateDoorsAndTriggers(stepDt, input);
	updateParticles(stepDt);
	updateCamera(stepDt);
}

void GameWorld::processVmEvents() {
	for (const auto& ev : vm_.consumeEvents()) {
		switch (ev.type) {
		case VmEventType::CamCut:
			camOverrideActive_ = true;
			camOverridePos_ = ev.vecA;
			camOverrideTarget_ = ev.vecB;
			break;
		case VmEventType::CamTrack:
			camOverrideActive_ = false;
			break;
		case VmEventType::Shake:
			shakeStrength_ = std::max(shakeStrength_, ev.scalarA);
			shakeTimer_ = std::max(shakeTimer_, ev.scalarB > 0.0f ? ev.scalarB : 0.4f);
			break;
		case VmEventType::SetLight:
			atmosphere_.keyLightColor = ev.vecA;
			atmosphere_.keyLightIntensity = ev.scalarA;
			break;
		case VmEventType::SetFog:
			atmosphere_.skyHorizon = ev.vecA;
			atmosphere_.fogDensity = ev.scalarA;
			break;
		case VmEventType::Flash:
			flashAmount_ = std::max(flashAmount_, ev.scalarA);
			audioQueue_.push_back(AudioCue::Lightning);
			break;
		case VmEventType::OpenDoor:
			openDoorByTag(ev.target);
			break;
		case VmEventType::SpawnBurst:
			spawnBurst(ev.vecA, ev.vecB, 18, 5.5f, true);
			break;
		case VmEventType::ZoneTransition:
			if (const auto z = zoneFromPassword(ev.target)) {
				loadZone(*z);
				return;
			}
			break;
		case VmEventType::SetBanner:
			bannerText_ = ev.target;
			bannerTimer_ = (ev.scalarA > 0.0f) ? ev.scalarA : 3.2f;
			break;
		case VmEventType::MoveActor:
		case VmEventType::PlayAnim:
			break;
		}
	}
}

void GameWorld::updatePlayer(float dt, const GameInput& input) {
	if (!player_.alive) {
		player_.animTime += dt;
		player_.deathTimer -= dt;
		if (player_.deathTimer <= 0.0f) {
			respawnCheckpoint();
		}
		return;
	}

	if (victory_) {
		player_.state = PlayerState::CutsceneLocked;
		player_.animClip = AnimClipId::Idle;
		player_.animTime += dt;
		return;
	}

	const bool inWater = isPointInWater(player_.pos + glm::vec3(0.0f, 0.9f, 0.0f));
	player_.swimming = inWater;
	underwaterFactor_ = dampScalar(underwaterFactor_, inWater ? 1.0f : 0.0f, 6.0f, dt);

	if (inWater) {
		player_.oxygen -= dt;
		if (player_.oxygen <= 0.0f) {
			player_.oxygen = 0.0f;
			killPlayer("OXYGEN DEPLETED");
			return;
		}
	} else {
		player_.oxygen = std::min(player_.maxOxygen, player_.oxygen + dt * 4.5f);
	}

	player_.kickTimer = std::max(0.0f, player_.kickTimer - dt);
	player_.climbTimer = std::max(0.0f, player_.climbTimer - dt);
	player_.shootPoseTimer = std::max(0.0f, player_.shootPoseTimer - dt);

	if (player_.grounded) {
		player_.coyoteTimer = 0.12f;
	} else {
		player_.coyoteTimer = std::max(0.0f, player_.coyoteTimer - dt);
	}

	const float moveDir = (input.right ? 1.0f : 0.0f) - (input.left ? 1.0f : 0.0f);
	if (std::abs(moveDir) > 0.1f) {
		player_.facing = (moveDir > 0.0f) ? 1.0f : -1.0f;
	}

	const bool crouched = !inWater && player_.grounded && input.down && std::abs(moveDir) < 0.1f;

	// Kick
	if (input.kickPressed && !inWater && player_.kickTimer <= 0.0f) {
		player_.kickTimer = 0.28f;
		player_.animTime = 0.0f;
		audioQueue_.push_back(AudioCue::HitImpact);

		const AABB kickBox{
			glm::vec3(player_.pos.x + (player_.facing > 0.0f ? 0.1f : -1.05f), player_.pos.y + 0.15f, -0.5f),
			glm::vec3(player_.pos.x + (player_.facing > 0.0f ? 1.05f : -0.1f), player_.pos.y + 1.25f, 0.5f)
		};
		for (auto& e : enemies_) {
			if (!e.alive) {
				continue;
			}
			const AABB eb = makeAABBFromCenterSize(e.pos + glm::vec3(0.0f, 0.7f, 0.0f), glm::vec3(0.9f, 1.4f, 0.8f));
			if (kickBox.intersects(eb)) {
				e.hp -= 1;
				e.vel.x = player_.facing * 6.8f;
				e.vel.y = 3.2f;
				spawnBurst(e.pos + glm::vec3(0.0f, 0.7f, 0.0f), glm::vec3(0.95f, 0.45f, 0.85f), 10, 4.0f, true);
				if (e.hp <= 0) {
					e.alive = false;
					e.deathTimer = 1.2f;
				}
			}
		}
	}

	// Energy Sidearm charge & fire
	if (player_.hasWeapon) {
		if (input.action) {
			player_.chargeRatio = clampf(input.actionHoldTime / 0.72f, 0.0f, 1.0f);
		} else {
			player_.chargeRatio = 0.0f;
		}
		if (input.actionJustReleased) {
			firePlayerWeapon(input.lastReleasedHoldTime);
		}
	} else {
		player_.chargeRatio = 0.0f;
	}

	// Horizontal velocity
	if (inWater) {
		const float targetVx = moveDir * 3.8f;
		const float targetVy = (input.up || input.jump) ? 4.2f : (input.down ? -3.6f : -0.55f);
		player_.vel.x = dampScalar(player_.vel.x, targetVx, 8.0f, dt);
		player_.vel.y = dampScalar(player_.vel.y, targetVy, 6.0f, dt);
	} else {
		const float maxSpd = (crouched || player_.kickTimer > 0.0f) ? 0.0f : (input.sprint ? kRunSpeed : kWalkSpeed);
		const float targetVx = moveDir * maxSpd;
		const float accel = player_.grounded ? 16.0f : 7.5f;
		player_.vel.x = dampScalar(player_.vel.x, targetVx, accel, dt);

		if (input.jumpPressed && player_.coyoteTimer > 0.0f && !crouched) {
			player_.vel.y = kJumpSpeed;
			player_.grounded = false;
			player_.coyoteTimer = 0.0f;
		}
		player_.vel.y += kGravity * dt;
		player_.vel.y = std::max(player_.vel.y, -20.0f);
	}

	// Horizontal move + step-up / ledge-climb
	const float oldX = player_.pos.x;
	player_.pos.x += player_.vel.x * dt;
	AABB box = playerAABB(crouched);
	if (collidesSolid(box)) {
		const float maxTop = supportMaxY(box);
		const float diff = maxTop - player_.pos.y;
		// Auto step-up or ledge-climb if close to top edge
		if (diff > 0.01f && diff <= 0.85f && (player_.grounded || input.up || input.jump || std::abs(moveDir) > 0.1f)) {
			const float savedY = player_.pos.y;
			player_.pos.y = maxTop + 0.01f;
			if (!collidesSolid(playerAABB(false))) {
				player_.vel.y = std::max(0.0f, player_.vel.y);
				player_.grounded = true;
				if (diff > 0.35f) {
					player_.climbTimer = 0.24f;
				}
			} else {
				player_.pos.y = savedY;
				player_.pos.x = oldX;
				player_.vel.x = 0.0f;
			}
		} else {
			player_.pos.x = oldX;
			player_.vel.x = 0.0f;
		}
	}

	// Vertical move
	const float oldY = player_.pos.y;
	player_.pos.y += player_.vel.y * dt;
	player_.grounded = false;
	box = playerAABB(crouched);
	if (collidesSolid(box)) {
		if (player_.vel.y <= 0.0f) {
			const float topY = supportMaxY(box);
			player_.pos.y = topY;
			player_.vel.y = 0.0f;
			player_.grounded = true;
		} else {
			player_.pos.y = oldY;
			player_.vel.y = 0.0f;
		}
	}

	// Collapsing platforms check
	if (player_.grounded) {
		const AABB feetCheck{
			glm::vec3(player_.pos.x - 0.30f, player_.pos.y - 0.08f, -0.35f),
			glm::vec3(player_.pos.x + 0.30f, player_.pos.y + 0.05f, 0.35f)
		};
		for (auto& s : solids_) {
			if (s.collapsible && !s.collapsed && s.collapseTimer < 0.0f && feetCheck.intersects(s.bounds)) {
				s.collapseTimer = s.collapseDelay;
			}
		}
	}

	// Hazards & pit check
	if (player_.pos.y < -12.0f) {
		killPlayer("FELL INTO THE ABYSS");
		return;
	}
	const AABB pBox = playerAABB(crouched);
	for (const auto& h : hazards_) {
		if (pBox.intersects(h.bounds)) {
			killPlayer("VAPORIZED");
			return;
		}
	}

	// Pickups
	for (auto& item : pickups_) {
		if (item.collected) {
			continue;
		}
		const AABB itemBox = makeAABBFromCenterSize(item.pos, glm::vec3(1.1f, 1.4f, 1.0f));
		if (pBox.intersects(itemBox)) {
			item.collected = true;
			if (item.kind == PickupKind::EnergySidearm) {
				player_.hasWeapon = true;
				checkpointPos_ = player_.pos;
				checkpointHasWeapon_ = true;
				bannerText_ = "ENERGY SIDEARM ACQUIRED (TAP: BOLT | HOLD: SHIELD | LONG: MEGA)";
				bannerTimer_ = 4.2f;
				audioQueue_.push_back(AudioCue::MegaCharge);
				spawnBurst(item.pos, glm::vec3(0.25f, 0.90f, 1.0f), 18, 4.5f, true);
			} else if (item.kind == PickupKind::OxygenPod) {
				player_.oxygen = player_.maxOxygen;
				audioQueue_.push_back(AudioCue::Splash);
			}
		}
	}

	// Zone exits
	for (const auto& ex : exits_) {
		if (pBox.intersects(ex.bounds)) {
			if (ex.isVictoryBeacon) {
				victory_ = true;
				bannerText_ = "ESCAPE COMPLETE - SHATTERED HORIZON";
				bannerTimer_ = 8.0f;
				flashAmount_ = 0.85f;
				audioQueue_.push_back(AudioCue::PortalRift);
				spawnBurst(player_.pos + glm::vec3(0.0f, 1.2f, 0.0f), glm::vec3(0.35f, 0.95f, 1.0f), 28, 6.5f, true);
			} else {
				loadZone(ex.nextZone);
			}
			return;
		}
	}

	// Select animation state & clip
	player_.animTime += dt;
	if (player_.climbTimer > 0.0f) {
		player_.state = PlayerState::Climb;
		player_.animClip = AnimClipId::Climb;
	} else if (player_.kickTimer > 0.0f) {
		player_.state = PlayerState::Kick;
		player_.animClip = AnimClipId::Kick;
	} else if (inWater) {
		player_.state = PlayerState::Swim;
		player_.animClip = AnimClipId::Swim;
	} else if (player_.hasWeapon && input.action && input.actionHoldTime >= 0.65f) {
		player_.state = PlayerState::Aim;
		player_.animClip = AnimClipId::ChargeBlast;
	} else if (player_.hasWeapon && input.action && input.actionHoldTime >= 0.20f) {
		player_.state = PlayerState::Aim;
		player_.animClip = AnimClipId::ShieldCast;
	} else if (player_.shootPoseTimer > 0.0f) {
		player_.state = PlayerState::Aim;
		player_.animClip = AnimClipId::Aim;
	} else if (!player_.grounded) {
		player_.state = (player_.vel.y >= 0.0f) ? PlayerState::Jump : PlayerState::Fall;
		player_.animClip = (player_.vel.y >= 0.0f) ? AnimClipId::Jump : AnimClipId::Fall;
	} else if (crouched) {
		player_.state = PlayerState::Crouch;
		player_.animClip = AnimClipId::Crouch;
	} else if (std::abs(player_.vel.x) > 5.2f) {
		player_.state = PlayerState::Run;
		player_.animClip = AnimClipId::Run;
	} else if (std::abs(player_.vel.x) > 0.45f) {
		player_.state = PlayerState::Walk;
		player_.animClip = AnimClipId::Walk;
	} else {
		player_.state = PlayerState::Idle;
		player_.animClip = AnimClipId::Idle;
	}
}

void GameWorld::firePlayerWeapon(float holdTime) {
	player_.shootPoseTimer = 0.24f;
	const float muzzleY = (player_.state == PlayerState::Crouch) ? 0.86f : 1.32f;
	const glm::vec3 muzzle = player_.pos + glm::vec3(player_.facing * 0.72f, muzzleY, 0.0f);

	if (holdTime >= 0.70f) {
		// Charged MegaBlast
		Projectile p{};
		p.kind = ProjectileKind::MegaBlast;
		p.owner = OwnerSide::Player;
		p.pos = muzzle;
		p.vel = glm::vec3(player_.facing * 18.0f, 0.0f, 0.0f);
		p.radius = 0.46f;
		p.damage = 5;
		p.life = 2.0f;
		projectiles_.push_back(p);
		audioQueue_.push_back(AudioCue::MegaBlast);
		shakeStrength_ = std::max(shakeStrength_, 0.22f);
		shakeTimer_ = std::max(shakeTimer_, 0.20f);
		spawnBurst(muzzle, glm::vec3(0.35f, 0.95f, 1.0f), 14, 5.0f, true);
	} else if (holdTime >= 0.20f) {
		// Deploy Energy Shield
		ShieldBarrier sh{};
		sh.owner = OwnerSide::Player;
		sh.pos = player_.pos + glm::vec3(player_.facing * 1.15f, 1.08f, 0.0f);
		sh.hp = 4;
		sh.timer = 4.5f;
		shields_.push_back(sh);
		audioQueue_.push_back(AudioCue::ShieldHum);
	} else {
		// Fast Plasma Bolt
		Projectile p{};
		p.kind = ProjectileKind::Bolt;
		p.owner = OwnerSide::Player;
		p.pos = muzzle;
		p.vel = glm::vec3(player_.facing * 20.0f, 0.0f, 0.0f);
		p.radius = 0.22f;
		p.damage = 1;
		p.life = 1.8f;
		projectiles_.push_back(p);
		audioQueue_.push_back(AudioCue::LaserBolt);
	}
}

void GameWorld::updateAlly(float dt) {
	if (!ally_.present) {
		return;
	}
	ally_.animTime += dt;
	if (!ally_.freed) {
		ally_.animClip = AnimClipId::Crouch;
		return;
	}
	if (!ally_.reachedConsole) {
		const float dx = ally_.targetX - ally_.pos.x;
		if (std::abs(dx) > 0.25f) {
			ally_.facing = (dx > 0.0f) ? 1.0f : -1.0f;
			ally_.pos.x += ally_.facing * 3.8f * dt;
			ally_.animClip = AnimClipId::Run;
		} else {
			ally_.reachedConsole = true;
			ally_.animClip = AnimClipId::Aim;
			openDoorByTag("conduit_gate");
			bannerText_ = "COMPANION OVERRODE THE CONDUIT GATE!";
			bannerTimer_ = 3.2f;
			spawnBurst(ally_.pos + glm::vec3(0.8f, 1.2f, 0.0f), glm::vec3(0.35f, 1.0f, 0.65f), 16, 4.0f, true);
		}
	} else {
		ally_.animClip = AnimClipId::Idle;
	}
}

void GameWorld::updateEnemies(float dt) {
	const AABB pBox = playerAABB(player_.state == PlayerState::Crouch);

	for (auto& e : enemies_) {
		e.animTime += dt;
		if (!e.alive) {
			e.deathTimer = std::max(0.0f, e.deathTimer - dt);
			e.animClip = AnimClipId::DeathCollapse;
			continue;
		}

		e.actionTimer = std::max(0.0f, e.actionTimer - dt);
		e.shieldCooldown = std::max(0.0f, e.shieldCooldown - dt);
		e.hitCooldown = std::max(0.0f, e.hitCooldown - dt);

		const float dx = player_.pos.x - e.pos.x;
		const float dy = player_.pos.y - e.pos.y;
		const float distX = std::abs(dx);

		if (e.kind == EnemyKind::Crawler) {
			e.animClip = AnimClipId::CreatureCrawl;
			if (player_.alive && distX < 8.5f && std::abs(dy) < 2.2f) {
				e.facing = (dx >= 0.0f) ? 1.0f : -1.0f;
				e.vel.x = dampScalar(e.vel.x, e.facing * 3.4f, 6.0f, dt);
			} else {
				if (e.pos.x <= e.patrolMinX) e.facing = 1.0f;
				if (e.pos.x >= e.patrolMaxX) e.facing = -1.0f;
				e.vel.x = dampScalar(e.vel.x, e.facing * 1.8f, 6.0f, dt);
			}
			e.vel.y += kGravity * dt;
			const float oldX = e.pos.x;
			e.pos.x += e.vel.x * dt;
			AABB eb = makeAABBFromCenterSize(e.pos + glm::vec3(0.0f, 0.45f, 0.0f), glm::vec3(0.95f, 0.90f, 0.8f));
			if (collidesSolid(eb)) {
				e.pos.x = oldX;
				e.vel.x = 0.0f;
				e.facing *= -1.0f;
			}
			const float oldY = e.pos.y;
			e.pos.y += e.vel.y * dt;
			eb = makeAABBFromCenterSize(e.pos + glm::vec3(0.0f, 0.45f, 0.0f), glm::vec3(0.95f, 0.90f, 0.8f));
			if (collidesSolid(eb)) {
				if (e.vel.y <= 0.0f) {
					e.pos.y = supportMaxY(eb);
				} else {
					e.pos.y = oldY;
				}
				e.vel.y = 0.0f;
			}

			if (player_.alive && e.hitCooldown <= 0.0f && eb.intersects(pBox)) {
				killPlayer("MAULED BY ALIEN BEAST");
				e.hitCooldown = 1.0f;
			}
		} else {
			// Sentinel AI
			const bool seesPlayer = player_.alive && distX < 13.5f && std::abs(dy) < 3.0f;
			if (seesPlayer) {
				e.facing = (dx >= 0.0f) ? 1.0f : -1.0f;
				e.animClip = AnimClipId::Aim;

				if (e.shieldCooldown <= 0.0f) {
					bool hasOwnShield = false;
					for (const auto& s : shields_) {
						if (s.alive && s.owner == OwnerSide::Enemy && std::abs(s.pos.x - e.pos.x) < 2.5f) {
							hasOwnShield = true;
							break;
						}
					}
					if (!hasOwnShield) {
						ShieldBarrier es{};
						es.owner = OwnerSide::Enemy;
						es.pos = e.pos + glm::vec3(e.facing * 1.1f, 1.08f, 0.0f);
						es.hp = 3;
						es.timer = 3.8f;
						shields_.push_back(es);
						e.shieldCooldown = 6.2f;
						audioQueue_.push_back(AudioCue::ShieldHum);
					}
				}

				if (e.actionTimer <= 0.0f) {
					Projectile p{};
					p.kind = ProjectileKind::EnemyBolt;
					p.owner = OwnerSide::Enemy;
					p.pos = e.pos + glm::vec3(e.facing * 0.80f, 1.32f, 0.0f);
					p.vel = glm::vec3(e.facing * 14.5f, 0.0f, 0.0f);
					p.radius = 0.22f;
					p.damage = 1;
					p.life = 2.2f;
					projectiles_.push_back(p);
					e.actionTimer = 1.45f;
					audioQueue_.push_back(AudioCue::LaserBolt);
				}
			} else {
				e.animClip = AnimClipId::SentinelAlert;
			}
		}
	}
}

void GameWorld::updateProjectiles(float dt) {
	const AABB pBox = playerAABB(player_.state == PlayerState::Crouch);

	for (auto& p : projectiles_) {
		if (!p.alive) {
			continue;
		}
		p.life -= dt;
		if (p.life <= 0.0f) {
			p.alive = false;
			continue;
		}

		p.pos += p.vel * dt;
		const AABB pBounds = makeAABBFromCenterSize(p.pos, glm::vec3(p.radius * 2.0f));

		// Check Shield collisions
		bool hitShield = false;
		for (auto& sh : shields_) {
			if (!sh.alive || sh.owner == p.owner) {
				continue;
			}
			const AABB sb = makeAABBFromCenterSize(sh.pos, sh.size);
			if (pBounds.intersects(sb)) {
				if (p.kind == ProjectileKind::MegaBlast) {
					sh.hp = 0;
					sh.alive = false;
					spawnBurst(sh.pos, glm::vec3(0.3f, 0.95f, 1.0f), 18, 5.5f, true);
					audioQueue_.push_back(AudioCue::DoorShatter);
				} else {
					sh.hp -= p.damage;
					if (sh.hp <= 0) {
						sh.alive = false;
					}
					p.alive = false;
					spawnBurst(p.pos, glm::vec3(0.35f, 0.9f, 1.0f), 8, 3.5f, true);
					audioQueue_.push_back(AudioCue::HitImpact);
				}
				hitShield = true;
				break;
			}
		}
		if (!p.alive || hitShield && p.kind != ProjectileKind::MegaBlast) {
			continue;
		}

		// Check BlastDoor collisions
		bool hitDoor = false;
		for (auto& d : doors_) {
			const AABB db = doorCurrentAABB(d);
			if (db.valid() && pBounds.intersects(db)) {
				if (d.reinforced && p.kind == ProjectileKind::MegaBlast) {
					d.broken = true;
					d.open = true;
					d.openAmount = 1.0f;
					p.alive = false;
					shakeStrength_ = std::max(shakeStrength_, 0.35f);
					shakeTimer_ = std::max(shakeTimer_, 0.35f);
					spawnBurst(db.center(), glm::vec3(1.0f, 0.55f, 0.25f), 26, 7.0f, true);
					audioQueue_.push_back(AudioCue::DoorShatter);
				} else {
					p.alive = false;
					spawnBurst(p.pos, glm::vec3(1.0f, 0.6f, 0.25f), 8, 3.0f, true);
				}
				hitDoor = true;
				break;
			}
		}
		if (hitDoor || !p.alive) {
			continue;
		}

		// Check solid geometry
		for (const auto& s : solids_) {
			if (!s.collapsed && pBounds.intersects(s.bounds)) {
				p.alive = false;
				spawnBurst(p.pos, glm::vec3(1.0f, 0.5f, 0.2f), 8, 3.2f, true);
				break;
			}
		}
		if (!p.alive) {
			continue;
		}

		// Check Actor hits
		if (p.owner == OwnerSide::Player) {
			for (auto& e : enemies_) {
				if (!e.alive) {
					continue;
				}
				const AABB eb = makeAABBFromCenterSize(e.pos + glm::vec3(0.0f, 0.9f, 0.0f), glm::vec3(0.75f, 1.8f, 0.8f));
				if (pBounds.intersects(eb)) {
					e.hp -= p.damage;
					p.alive = false;
					spawnBurst(p.pos, glm::vec3(1.0f, 0.35f, 0.20f), 14, 4.5f, true);
					audioQueue_.push_back(AudioCue::HitImpact);
					if (e.hp <= 0) {
						e.alive = false;
						e.deathTimer = 1.4f;
					}
					break;
				}
			}
		} else if (player_.alive && pBounds.intersects(pBox)) {
			p.alive = false;
			spawnBurst(p.pos, glm::vec3(1.0f, 0.25f, 0.20f), 16, 5.0f, true);
			killPlayer("HIT BY PLASMA FIRE");
		}
	}

	projectiles_.erase(
		std::remove_if(projectiles_.begin(), projectiles_.end(), [](const Projectile& p) { return !p.alive; }),
		projectiles_.end());
}

void GameWorld::updateShields(float dt) {
	for (auto& s : shields_) {
		if (!s.alive) {
			continue;
		}
		s.timer -= dt;
		if (s.timer <= 0.0f || s.hp <= 0) {
			s.alive = false;
		}
	}
	shields_.erase(
		std::remove_if(shields_.begin(), shields_.end(), [](const ShieldBarrier& s) { return !s.alive; }),
		shields_.end());
}

void GameWorld::updateDoorsAndTriggers(float dt, const GameInput& input) {
	for (auto& s : solids_) {
		if (s.collapsible && !s.collapsed && s.collapseTimer >= 0.0f) {
			s.collapseTimer -= dt;
			s.shakePhase += dt * 45.0f;
			if (s.collapseTimer <= 0.0f) {
				s.collapsed = true;
				spawnBurst(s.bounds.center(), s.color, 18, 4.5f, false);
				audioQueue_.push_back(AudioCue::DoorShatter);
			}
		}
	}

	for (auto& d : doors_) {
		if (d.open && !d.broken) {
			d.openAmount = std::min(1.0f, d.openAmount + dt * 1.8f);
		}
	}

	if (input.interactPressed && player_.alive) {
		for (auto& c : consoles_) {
			if (c.activated) {
				continue;
			}
			if (glm::length(player_.pos - c.pos) <= 1.9f) {
				c.activated = true;
				audioQueue_.push_back(AudioCue::MegaCharge);
				spawnBurst(c.pos + glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(0.3f, 1.0f, 0.6f), 12, 3.5f, true);
				if (!c.targetDoorTag.empty()) {
					openDoorByTag(c.targetDoorTag);
				}
				if (!c.scriptFlag.empty()) {
					vm_.setFlag(c.scriptFlag, true);
					if (c.scriptFlag == "free_ally" && ally_.present) {
						ally_.freed = true;
						bannerText_ = "ALLY FREED!";
						bannerTimer_ = 2.6f;
					}
				}
			}
		}
	}
}

void GameWorld::updateParticles(float dt) {
	for (auto& p : particles_) {
		p.life -= dt;
		if (p.gravity) {
			p.vel.y += kGravity * 0.55f * dt;
		}
		p.pos += p.vel * dt;
	}
	particles_.erase(
		std::remove_if(particles_.begin(), particles_.end(), [](const Particle3D& p) { return p.life <= 0.0f; }),
		particles_.end());
}

void GameWorld::updateCamera(float dt) {
	glm::vec3 desiredTarget = player_.pos + glm::vec3(player_.facing * 1.4f, 1.65f, 0.0f);
	glm::vec3 desiredPos = desiredTarget + glm::vec3(0.0f, 1.85f, 13.8f);

	if (camOverrideActive_) {
		desiredPos = camOverridePos_;
		desiredTarget = camOverrideTarget_;
	}

	cameraPos_ = dampVec3(cameraPos_, desiredPos, 5.5f, dt);
	cameraTarget_ = dampVec3(cameraTarget_, desiredTarget, 6.5f, dt);

	if (shakeTimer_ > 0.0f) {
		const uint32_t s = static_cast<uint32_t>(elapsed_ * 2000.0f);
		cameraPos_.x += randSigned(s) * shakeStrength_;
		cameraPos_.y += randSigned(s + 7u) * shakeStrength_;
	} else {
		shakeStrength_ = 0.0f;
	}
}

void GameWorld::killPlayer(const std::string& reason) {
	if (!player_.alive) {
		return;
	}
	player_.alive = false;
	player_.state = PlayerState::Dead;
	player_.animClip = AnimClipId::DeathCollapse;
	player_.animTime = 0.0f;
	player_.deathTimer = 1.85f;
	player_.vel = glm::vec3(0.0f);
	flashAmount_ = 0.65f;
	shakeStrength_ = 0.30f;
	shakeTimer_ = 0.35f;
	bannerText_ = reason + " (R: RESPAWN)";
	bannerTimer_ = 2.5f;
	audioQueue_.push_back(AudioCue::HitImpact);
}

void GameWorld::spawnBurst(const glm::vec3& origin, const glm::vec3& color, int count, float speed, bool additive) {
	const uint32_t baseSeed = static_cast<uint32_t>(elapsed_ * 1000.0f) + static_cast<uint32_t>(particles_.size() * 31u);
	for (int i = 0; i < count; ++i) {
		const uint32_t s = baseSeed + static_cast<uint32_t>(i * 13);
		Particle3D pt{};
		pt.pos = origin;
		pt.vel = glm::vec3(randSigned(s), std::abs(randSigned(s + 5u)) + 0.25f, randSigned(s + 9u)) * speed;
		pt.color = color;
		pt.size = additive ? 0.14f : 0.22f;
		pt.life = 0.55f;
		pt.maxLife = 0.55f;
		pt.additive = additive;
		pt.gravity = true;
		particles_.push_back(pt);
	}
}

std::vector<AudioCue> GameWorld::consumeAudioCues() {
	std::vector<AudioCue> out;
	out.swap(audioQueue_);
	return out;
}

} // namespace aworld
