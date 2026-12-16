#include "core/skeleton.hpp"

#include <cmath>

namespace aworld {

namespace {

glm::quat eulerXYZ(float rxDeg, float ryDeg, float rzDeg) {
	return glm::quat(glm::radians(glm::vec3(rxDeg, ryDeg, rzDeg)));
}

} // namespace

SkeletonPose makeRestPose() {
	SkeletonPose pose{};
	pose.bones[static_cast<size_t>(BoneId::Pelvis)].localOffset    = glm::vec3(0.0f, 0.92f, 0.0f);
	pose.bones[static_cast<size_t>(BoneId::Torso)].localOffset     = glm::vec3(0.0f, 0.45f, 0.0f);
	pose.bones[static_cast<size_t>(BoneId::Head)].localOffset      = glm::vec3(0.0f, 0.34f, 0.0f);
	pose.bones[static_cast<size_t>(BoneId::UpperArmL)].localOffset = glm::vec3(0.0f, 0.24f, -0.22f);
	pose.bones[static_cast<size_t>(BoneId::LowerArmL)].localOffset = glm::vec3(0.0f, -0.28f, 0.0f);
	pose.bones[static_cast<size_t>(BoneId::UpperArmR)].localOffset = glm::vec3(0.0f, 0.24f, 0.22f);
	pose.bones[static_cast<size_t>(BoneId::LowerArmR)].localOffset = glm::vec3(0.0f, -0.28f, 0.0f);
	pose.bones[static_cast<size_t>(BoneId::ThighL)].localOffset    = glm::vec3(0.0f, -0.04f, -0.12f);
	pose.bones[static_cast<size_t>(BoneId::ShinL)].localOffset     = glm::vec3(0.0f, -0.42f, 0.0f);
	pose.bones[static_cast<size_t>(BoneId::ThighR)].localOffset    = glm::vec3(0.0f, -0.04f, 0.12f);
	pose.bones[static_cast<size_t>(BoneId::ShinR)].localOffset     = glm::vec3(0.0f, -0.42f, 0.0f);
	pose.bones[static_cast<size_t>(BoneId::Weapon)].localOffset    = glm::vec3(0.16f, -0.26f, 0.0f);
	return pose;
}

SkeletonPose evaluateClip(AnimClipId clip, float time, bool loop) {
	SkeletonPose p = makeRestPose();
	const auto setRot = [&](BoneId id, float rx, float ry, float rz) {
		p.bones[static_cast<size_t>(id)].rotation = eulerXYZ(rx, ry, rz);
	};
	const auto addOffset = [&](BoneId id, const glm::vec3& d) {
		p.bones[static_cast<size_t>(id)].localOffset += d;
	};

	const float t = loop ? time : std::max(0.0f, time);

	switch (clip) {
	case AnimClipId::Idle: {
		const float breathe = std::sin(t * 2.4f);
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, 0.02f * breathe, 0.0f));
		setRot(BoneId::Torso, 0.0f, 0.0f, -4.0f + 2.0f * breathe);
		setRot(BoneId::Head, 0.0f, 0.0f, 4.0f - 2.0f * breathe);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, -10.0f + 4.0f * breathe);
		setRot(BoneId::LowerArmL, 0.0f, 0.0f, 18.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 10.0f - 4.0f * breathe);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 22.0f);
		break;
	}
	case AnimClipId::Walk: {
		const float phase = t * 6.5f;
		const float s = std::sin(phase);
		const float bob = std::abs(std::cos(phase)) * 0.05f;
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, bob, 0.0f));
		setRot(BoneId::Torso, 0.0f, 0.0f, -8.0f);
		setRot(BoneId::ThighL, 0.0f, 0.0f, 28.0f * s);
		setRot(BoneId::ShinL, 0.0f, 0.0f, -22.0f * std::max(0.0f, -s) - 6.0f);
		setRot(BoneId::ThighR, 0.0f, 0.0f, -28.0f * s);
		setRot(BoneId::ShinR, 0.0f, 0.0f, -22.0f * std::max(0.0f, s) - 6.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, -24.0f * s);
		setRot(BoneId::LowerArmL, 0.0f, 0.0f, 24.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 24.0f * s);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 24.0f);
		break;
	}
	case AnimClipId::Run: {
		const float phase = t * 11.0f;
		const float s = std::sin(phase);
		const float bob = std::abs(std::cos(phase)) * 0.09f;
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, bob - 0.04f, 0.0f));
		setRot(BoneId::Torso, 0.0f, 0.0f, -20.0f);
		setRot(BoneId::Head, 0.0f, 0.0f, 14.0f);
		setRot(BoneId::ThighL, 0.0f, 0.0f, 52.0f * s);
		setRot(BoneId::ShinL, 0.0f, 0.0f, -55.0f * std::max(0.0f, -s) - 10.0f);
		setRot(BoneId::ThighR, 0.0f, 0.0f, -52.0f * s);
		setRot(BoneId::ShinR, 0.0f, 0.0f, -55.0f * std::max(0.0f, s) - 10.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, -48.0f * s);
		setRot(BoneId::LowerArmL, 0.0f, 0.0f, 55.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 48.0f * s);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 55.0f);
		break;
	}
	case AnimClipId::Jump: {
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, 0.06f, 0.0f));
		setRot(BoneId::Torso, 0.0f, 0.0f, -12.0f);
		setRot(BoneId::ThighL, 0.0f, 0.0f, 45.0f);
		setRot(BoneId::ShinL, 0.0f, 0.0f, -65.0f);
		setRot(BoneId::ThighR, 0.0f, 0.0f, -18.0f);
		setRot(BoneId::ShinR, 0.0f, 0.0f, -24.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 110.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 80.0f);
		break;
	}
	case AnimClipId::Fall: {
		setRot(BoneId::Torso, 0.0f, 0.0f, -14.0f);
		setRot(BoneId::ThighL, 0.0f, 0.0f, 22.0f);
		setRot(BoneId::ShinL, 0.0f, 0.0f, -35.0f);
		setRot(BoneId::ThighR, 0.0f, 0.0f, -12.0f);
		setRot(BoneId::ShinR, 0.0f, 0.0f, -20.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 130.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 115.0f);
		break;
	}
	case AnimClipId::Crouch: {
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, -0.34f, 0.0f));
		setRot(BoneId::Torso, 0.0f, 0.0f, -24.0f);
		setRot(BoneId::Head, 0.0f, 0.0f, 16.0f);
		setRot(BoneId::ThighL, 0.0f, 0.0f, 68.0f);
		setRot(BoneId::ShinL, 0.0f, 0.0f, -95.0f);
		setRot(BoneId::ThighR, 0.0f, 0.0f, 45.0f);
		setRot(BoneId::ShinR, 0.0f, 0.0f, -88.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 42.0f);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 35.0f);
		break;
	}
	case AnimClipId::Kick: {
		const float k = clampf(t * 4.5f, 0.0f, 1.0f);
		const float swing = std::sin(k * 3.14159f);
		setRot(BoneId::Torso, 0.0f, 0.0f, 14.0f * swing);
		setRot(BoneId::ThighR, 0.0f, 0.0f, 88.0f * swing);
		setRot(BoneId::ShinR, 0.0f, 0.0f, -10.0f * swing);
		setRot(BoneId::ThighL, 0.0f, 0.0f, -15.0f * swing);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, -45.0f * swing);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 40.0f * swing);
		break;
	}
	case AnimClipId::Climb: {
		const float s = std::sin(t * 7.0f);
		setRot(BoneId::Torso, 0.0f, 0.0f, -15.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 120.0f + 35.0f * s);
		setRot(BoneId::LowerArmL, 0.0f, 0.0f, 45.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 120.0f - 35.0f * s);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 45.0f);
		setRot(BoneId::ThighL, 0.0f, 0.0f, 35.0f - 25.0f * s);
		setRot(BoneId::ShinL, 0.0f, 0.0f, -60.0f);
		setRot(BoneId::ThighR, 0.0f, 0.0f, 35.0f + 25.0f * s);
		setRot(BoneId::ShinR, 0.0f, 0.0f, -60.0f);
		break;
	}
	case AnimClipId::Swim: {
		const float s = std::sin(t * 5.0f);
		setRot(BoneId::Pelvis, 0.0f, 0.0f, -62.0f);
		setRot(BoneId::Torso, 0.0f, 0.0f, -10.0f + 6.0f * s);
		setRot(BoneId::Head, 0.0f, 0.0f, 38.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 110.0f + 45.0f * s);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 110.0f - 45.0f * s);
		setRot(BoneId::ThighL, 0.0f, 0.0f, -20.0f + 24.0f * s);
		setRot(BoneId::ThighR, 0.0f, 0.0f, -20.0f - 24.0f * s);
		break;
	}
	case AnimClipId::Aim: {
		setRot(BoneId::Torso, 0.0f, 0.0f, -8.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 88.0f);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 4.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 65.0f);
		setRot(BoneId::LowerArmL, 0.0f, 0.0f, 25.0f);
		setRot(BoneId::ThighL, 0.0f, 0.0f, 14.0f);
		setRot(BoneId::ThighR, 0.0f, 0.0f, -16.0f);
		break;
	}
	case AnimClipId::ShieldCast: {
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, -0.06f, 0.0f));
		setRot(BoneId::Torso, 0.0f, 0.0f, 8.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 102.0f);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 12.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 95.0f);
		setRot(BoneId::LowerArmL, 0.0f, 0.0f, 20.0f);
		break;
	}
	case AnimClipId::ChargeBlast: {
		const float pulse = std::sin(t * 24.0f) * 3.0f;
		setRot(BoneId::Torso, 0.0f, 0.0f, 12.0f);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 92.0f + pulse);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 2.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 85.0f - pulse);
		setRot(BoneId::LowerArmL, 0.0f, 0.0f, 14.0f);
		break;
	}
	case AnimClipId::DeathCollapse: {
		const float d = clampf(t * 2.2f, 0.0f, 1.0f);
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, -0.76f * d, 0.0f));
		setRot(BoneId::Pelvis, 0.0f, 0.0f, 88.0f * d);
		setRot(BoneId::Torso, 0.0f, 0.0f, 18.0f * d);
		setRot(BoneId::Head, 0.0f, 0.0f, -22.0f * d);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 45.0f * d);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, -40.0f * d);
		setRot(BoneId::ThighL, 0.0f, 0.0f, -15.0f * d);
		setRot(BoneId::ThighR, 0.0f, 0.0f, 18.0f * d);
		break;
	}
	case AnimClipId::SentinelAlert: {
		const float sway = std::sin(t * 3.2f);
		setRot(BoneId::Torso, 0.0f, 0.0f, -6.0f + 2.0f * sway);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 75.0f + 6.0f * sway);
		setRot(BoneId::LowerArmR, 0.0f, 0.0f, 10.0f);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 40.0f);
		break;
	}
	case AnimClipId::CreatureCrawl: {
		const float s = std::sin(t * 10.0f);
		addOffset(BoneId::Pelvis, glm::vec3(0.0f, -0.55f, 0.0f));
		setRot(BoneId::Pelvis, 0.0f, 0.0f, -72.0f);
		setRot(BoneId::Torso, 0.0f, 0.0f, 12.0f * s);
		setRot(BoneId::UpperArmL, 0.0f, 0.0f, 60.0f + 35.0f * s);
		setRot(BoneId::UpperArmR, 0.0f, 0.0f, 60.0f - 35.0f * s);
		setRot(BoneId::ThighL, 0.0f, 0.0f, -30.0f - 30.0f * s);
		setRot(BoneId::ThighR, 0.0f, 0.0f, -30.0f + 30.0f * s);
		break;
	}
	}

	return p;
}

SkeletonPose blendPoses(const SkeletonPose& a, const SkeletonPose& b, float alpha) {
	const float t = clampf(alpha, 0.0f, 1.0f);
	SkeletonPose out{};
	for (size_t i = 0; i < kBoneCount; ++i) {
		out.bones[i].localOffset = glm::mix(a.bones[i].localOffset, b.bones[i].localOffset, t);
		out.bones[i].rotation = glm::normalize(glm::slerp(a.bones[i].rotation, b.bones[i].rotation, t));
	}
	return out;
}

std::array<glm::mat4, kBoneCount> computeBoneWorldMatrices(
	const SkeletonPose& pose,
	const glm::mat4& rootTransform) {
	static constexpr BoneHierarchy hierarchy{};
	std::array<glm::mat4, kBoneCount> world{};
	for (size_t i = 0; i < kBoneCount; ++i) {
		const glm::mat4 local =
			glm::translate(glm::mat4(1.0f), pose.bones[i].localOffset) *
			glm::mat4_cast(pose.bones[i].rotation);
		const int8_t parent = hierarchy.parentIndex[i];
		if (parent < 0) {
			world[i] = rootTransform * local;
		} else {
			world[i] = world[static_cast<size_t>(parent)] * local;
		}
	}
	return world;
}

} // namespace aworld
