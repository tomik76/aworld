#include "core/math_types.hpp"

namespace aworld {

std::optional<float> intersectRayAABB(const Ray& ray, const AABB& box, float maxDist) noexcept {
	float tmin = 0.0f;
	float tmax = maxDist;

	for (int axis = 0; axis < 3; ++axis) {
		const float origin = ray.origin[axis];
		const float dir = ray.direction[axis];
		if (std::abs(dir) < 1e-6f) {
			if (origin < box.min[axis] || origin > box.max[axis]) {
				return std::nullopt;
			}
			continue;
		}
		const float invD = 1.0f / dir;
		float t0 = (box.min[axis] - origin) * invD;
		float t1 = (box.max[axis] - origin) * invD;
		if (t0 > t1) {
			std::swap(t0, t1);
		}
		tmin = std::max(tmin, t0);
		tmax = std::min(tmax, t1);
		if (tmax < tmin) {
			return std::nullopt;
		}
	}
	return tmin;
}

AABB makeAABBFromCenterSize(const glm::vec3& center, const glm::vec3& size) noexcept {
	const glm::vec3 half = 0.5f * size;
	return AABB{ center - half, center + half };
}

float dampScalar(float current, float target, float lambda, float dt) noexcept {
	if (dt <= 0.0f) {
		return current;
	}
	const float factor = 1.0f - std::exp(-lambda * dt);
	return lerpf(current, target, factor);
}

glm::vec3 dampVec3(const glm::vec3& current, const glm::vec3& target, float lambda, float dt) noexcept {
	if (dt <= 0.0f) {
		return current;
	}
	const float factor = 1.0f - std::exp(-lambda * dt);
	return glm::mix(current, target, factor);
}

} // namespace aworld
