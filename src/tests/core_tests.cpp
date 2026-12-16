#include "core/math_types.hpp"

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

void testDampingAndSmoothstep() {
	EXPECT_NEAR(aworld::smoothstepf(0.0f, 1.0f, 0.5f), 0.5f, 1e-5f);
	EXPECT_NEAR(aworld::smoothstepf(0.0f, 1.0f, -1.0f), 0.0f, 1e-5f);
	EXPECT_NEAR(aworld::smoothstepf(0.0f, 1.0f, 2.0f), 1.0f, 1e-5f);

	const float v = aworld::dampScalar(0.0f, 10.0f, 5.0f, 0.1f);
	EXPECT_TRUE(v > 0.0f && v < 10.0f);
}

} // namespace

int main() {
	testAABBAndRay();
	testDampingAndSmoothstep();

	if (g_failures != 0) {
		std::cerr << g_failures << " test(s) failed.\n";
		return 1;
	}
	std::cout << "All aworld_tests passed.\n";
	return 0;
}
