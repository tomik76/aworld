#pragma once

#include "core/math_types.hpp"

#include <cstdint>
#include <vector>

namespace aworld {

struct Vertex3D {
	glm::vec3 pos{ 0.0f };
	glm::vec3 normal{ 0.0f, 1.0f, 0.0f };
	glm::vec3 color{ 1.0f };
	// x = roughness [0..1], y = specular strength [0..2], z = emissive intensity [0..20], w = Fresnel rim strength [0..2]
	glm::vec4 material{ 0.55f, 0.45f, 0.0f, 0.75f };
};

struct MeshData {
	std::vector<Vertex3D> vertices;
	std::vector<uint32_t> indices;

	void clear() {
		vertices.clear();
		indices.clear();
	}

	void append(
		const MeshData& other,
		const glm::mat4& transform = glm::mat4(1.0f),
		const glm::vec3* colorTint = nullptr,
		const glm::vec4* materialOverride = nullptr);
};

namespace mesh_builder {

void recomputeFlatNormals(MeshData& mesh);
void recomputeSmoothNormals(MeshData& mesh);

MeshData makeBox(
	const glm::vec3& size,
	const glm::vec3& color,
	const glm::vec4& material = { 0.55f, 0.45f, 0.0f, 0.75f });

MeshData makeBeveledPanel(
	const glm::vec3& size,
	float bevel,
	const glm::vec3& color,
	const glm::vec4& material = { 0.40f, 0.70f, 0.0f, 0.85f });

MeshData makeCylinder(
	float radiusBottom,
	float radiusTop,
	float height,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material = { 0.45f, 0.60f, 0.0f, 0.80f },
	bool capped = true);

MeshData makeCapsuleLimb(
	float radius,
	float length,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material = { 0.45f, 0.55f, 0.0f, 0.90f });

MeshData makeCone(
	float radius,
	float height,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material = { 0.50f, 0.50f, 0.0f, 0.80f });

MeshData makeFacetedRock(
	float radius,
	uint32_t seed,
	float irregularity,
	const glm::vec3& color,
	const glm::vec4& material = { 0.80f, 0.25f, 0.0f, 0.75f });

MeshData makeArch(
	float span,
	float height,
	float thickness,
	float depth,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material = { 0.75f, 0.30f, 0.0f, 0.80f });

MeshData makeCrystalCluster(
	float height,
	float radius,
	uint32_t seed,
	const glm::vec3& color,
	const glm::vec4& material = { 0.20f, 1.0f, 2.5f, 1.1f });

MeshData makeQuad(
	float width,
	float height,
	const glm::vec3& color,
	const glm::vec4& material = { 0.20f, 0.10f, 2.0f, 0.25f });

} // namespace mesh_builder

} // namespace aworld
