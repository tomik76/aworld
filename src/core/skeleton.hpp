#pragma once

#include "core/math_types.hpp"

#include <array>
#include <cstdint>

namespace aworld {

enum class BoneId : uint8_t {
	Pelvis = 0,
	Torso,
	Head,
	UpperArmL,
	LowerArmL,
	UpperArmR,
	LowerArmR,
	ThighL,
	ShinL,
	ThighR,
	ShinR,
	Weapon,
	Count
};

constexpr size_t kBoneCount = static_cast<size_t>(BoneId::Count);

enum class AnimClipId : uint8_t {
	Idle = 0,
	Walk,
	Run,
	Jump,
	Fall,
	Crouch,
	Kick,
	Climb,
	Swim,
	Aim,
	ShieldCast,
	ChargeBlast,
	DeathCollapse,
	SentinelAlert,
	CreatureCrawl
};

struct BoneTransform {
	glm::vec3 localOffset{ 0.0f };
	glm::quat rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
};

struct SkeletonPose {
	std::array<BoneTransform, kBoneCount> bones{};
};

struct BoneHierarchy {
	std::array<int8_t, kBoneCount> parentIndex{
		-1, // Pelvis
		 0, // Torso -> Pelvis
		 1, // Head -> Torso
		 1, // UpperArmL -> Torso
		 3, // LowerArmL -> UpperArmL
		 1, // UpperArmR -> Torso
		 5, // LowerArmR -> UpperArmR
		 0, // ThighL -> Pelvis
		 7, // ShinL -> ThighL
		 0, // ThighR -> Pelvis
		 9, // ShinR -> ThighR
		 6  // Weapon -> LowerArmR
	};
};

[[nodiscard]] SkeletonPose makeRestPose();

[[nodiscard]] SkeletonPose evaluateClip(AnimClipId clip, float time, bool loop = true);

[[nodiscard]] SkeletonPose blendPoses(const SkeletonPose& a, const SkeletonPose& b, float alpha);

[[nodiscard]] std::array<glm::mat4, kBoneCount> computeBoneWorldMatrices(
	const SkeletonPose& pose,
	const glm::mat4& rootTransform);

} // namespace aworld
