#pragma once

#ifndef GLM_FORCE_RADIANS
#define GLM_FORCE_RADIANS
#endif
#ifndef GLM_FORCE_DEPTH_ZERO_TO_ONE
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#endif
#ifndef GLM_ENABLE_EXPERIMENTAL
#define GLM_ENABLE_EXPERIMENTAL
#endif
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace aworld {

struct AABB {
	glm::vec3 min{ 0.0f };
	glm::vec3 max{ 0.0f };

	[[nodiscard]] glm::vec3 center() const noexcept { return 0.5f * (min + max); }
	[[nodiscard]] glm::vec3 extents() const noexcept { return 0.5f * (max - min); }
	[[nodiscard]] glm::vec3 size() const noexcept { return max - min; }

	[[nodiscard]] bool valid() const noexcept {
		return min.x <= max.x && min.y <= max.y && min.z <= max.z;
	}

	[[nodiscard]] bool intersects(const AABB& other) const noexcept {
		return (min.x <= other.max.x && max.x >= other.min.x) &&
		       (min.y <= other.max.y && max.y >= other.min.y) &&
		       (min.z <= other.max.z && max.z >= other.min.z);
	}

	[[nodiscard]] bool containsPoint(const glm::vec3& p) const noexcept {
		return (p.x >= min.x && p.x <= max.x) &&
		       (p.y >= min.y && p.y <= max.y) &&
		       (p.z >= min.z && p.z <= max.z);
	}

	void expand(const glm::vec3& p) noexcept {
		min = glm::min(min, p);
		max = glm::max(max, p);
	}
};

struct Ray {
	glm::vec3 origin{ 0.0f };
	glm::vec3 direction{ 1.0f, 0.0f, 0.0f };
};

[[nodiscard]] inline float clampf(float v, float lo, float hi) noexcept {
	return std::clamp(v, lo, hi);
}

[[nodiscard]] inline float lerpf(float a, float b, float t) noexcept {
	return a + (b - a) * t;
}

[[nodiscard]] inline float smoothstepf(float edge0, float edge1, float x) noexcept {
	if (edge1 <= edge0) {
		return x >= edge1 ? 1.0f : 0.0f;
	}
	float t = clampf((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}

[[nodiscard]] std::optional<float> intersectRayAABB(const Ray& ray, const AABB& box, float maxDist = std::numeric_limits<float>::infinity()) noexcept;

[[nodiscard]] AABB makeAABBFromCenterSize(const glm::vec3& center, const glm::vec3& size) noexcept;

[[nodiscard]] float dampScalar(float current, float target, float lambda, float dt) noexcept;

[[nodiscard]] glm::vec3 dampVec3(const glm::vec3& current, const glm::vec3& target, float lambda, float dt) noexcept;

} // namespace aworld
