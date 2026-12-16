#include "core/mesh_builder.hpp"

#include <glm/gtc/matrix_inverse.hpp>
#include <array>
#include <cmath>

namespace aworld {

namespace {

constexpr float kPi = 3.14159265358979323846f;

uint32_t hashU32(uint32_t x) noexcept {
	x ^= x >> 16;
	x *= 0x7feb352du;
	x ^= x >> 15;
	x *= 0x846ca68bu;
	x ^= x >> 16;
	return x;
}

float hashFloat01(uint32_t x) noexcept {
	return static_cast<float>(hashU32(x) & 0x00FFFFFFu) / static_cast<float>(0x01000000u);
}

void pushTri(MeshData& m, const Vertex3D& a, const Vertex3D& b, const Vertex3D& c) {
	const uint32_t base = static_cast<uint32_t>(m.vertices.size());
	glm::vec3 n = glm::cross(b.pos - a.pos, c.pos - a.pos);
	const float len = glm::length(n);
	n = (len > 1e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);

	Vertex3D va = a;
	Vertex3D vb = b;
	Vertex3D vc = c;
	va.normal = n;
	vb.normal = n;
	vc.normal = n;
	m.vertices.push_back(va);
	m.vertices.push_back(vb);
	m.vertices.push_back(vc);
	m.indices.push_back(base);
	m.indices.push_back(base + 1);
	m.indices.push_back(base + 2);
}

void pushQuad(MeshData& m, const Vertex3D& a, const Vertex3D& b, const Vertex3D& c, const Vertex3D& d) {
	const uint32_t base = static_cast<uint32_t>(m.vertices.size());
	glm::vec3 n = glm::cross(b.pos - a.pos, c.pos - a.pos);
	if (glm::length(n) <= 1e-6f) {
		n = glm::cross(c.pos - a.pos, d.pos - a.pos);
	}
	const float len = glm::length(n);
	n = (len > 1e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);

	Vertex3D va = a;
	Vertex3D vb = b;
	Vertex3D vc = c;
	Vertex3D vd = d;
	va.normal = n;
	vb.normal = n;
	vc.normal = n;
	vd.normal = n;

	m.vertices.push_back(va);
	m.vertices.push_back(vb);
	m.vertices.push_back(vc);
	m.vertices.push_back(vd);

	m.indices.push_back(base);
	m.indices.push_back(base + 1);
	m.indices.push_back(base + 2);
	m.indices.push_back(base);
	m.indices.push_back(base + 2);
	m.indices.push_back(base + 3);
}

} // namespace

void MeshData::append(
	const MeshData& other,
	const glm::mat4& transform,
	const glm::vec3* colorTint,
	const glm::vec4* materialOverride) {
	const uint32_t baseVertex = static_cast<uint32_t>(vertices.size());
	const glm::mat3 normalMat = glm::transpose(glm::inverse(glm::mat3(transform)));

	vertices.reserve(vertices.size() + other.vertices.size());
	for (const auto& v : other.vertices) {
		Vertex3D out = v;
		out.pos = glm::vec3(transform * glm::vec4(v.pos, 1.0f));
		const glm::vec3 n = normalMat * v.normal;
		const float len = glm::length(n);
		out.normal = (len > 1e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);
		if (colorTint) {
			out.color *= *colorTint;
		}
		if (materialOverride) {
			out.material = *materialOverride;
		}
		vertices.push_back(out);
	}

	indices.reserve(indices.size() + other.indices.size());
	for (uint32_t idx : other.indices) {
		indices.push_back(baseVertex + idx);
	}
}

namespace mesh_builder {

void recomputeFlatNormals(MeshData& mesh) {
	std::vector<Vertex3D> flatVerts;
	std::vector<uint32_t> flatIndices;
	flatVerts.reserve(mesh.indices.size());
	flatIndices.reserve(mesh.indices.size());

	for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
		Vertex3D a = mesh.vertices[mesh.indices[i]];
		Vertex3D b = mesh.vertices[mesh.indices[i + 1]];
		Vertex3D c = mesh.vertices[mesh.indices[i + 2]];
		glm::vec3 n = glm::cross(b.pos - a.pos, c.pos - a.pos);
		const float len = glm::length(n);
		n = (len > 1e-6f) ? (n / len) : glm::vec3(0.0f, 1.0f, 0.0f);
		a.normal = n;
		b.normal = n;
		c.normal = n;
		const uint32_t base = static_cast<uint32_t>(flatVerts.size());
		flatVerts.push_back(a);
		flatVerts.push_back(b);
		flatVerts.push_back(c);
		flatIndices.push_back(base);
		flatIndices.push_back(base + 1);
		flatIndices.push_back(base + 2);
	}
	mesh.vertices = std::move(flatVerts);
	mesh.indices = std::move(flatIndices);
}

void recomputeSmoothNormals(MeshData& mesh) {
	for (auto& v : mesh.vertices) {
		v.normal = glm::vec3(0.0f);
	}
	for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
		const uint32_t i0 = mesh.indices[i];
		const uint32_t i1 = mesh.indices[i + 1];
		const uint32_t i2 = mesh.indices[i + 2];
		const glm::vec3 faceN = glm::cross(
			mesh.vertices[i1].pos - mesh.vertices[i0].pos,
			mesh.vertices[i2].pos - mesh.vertices[i0].pos);
		mesh.vertices[i0].normal += faceN;
		mesh.vertices[i1].normal += faceN;
		mesh.vertices[i2].normal += faceN;
	}
	for (auto& v : mesh.vertices) {
		const float len = glm::length(v.normal);
		v.normal = (len > 1e-6f) ? (v.normal / len) : glm::vec3(0.0f, 1.0f, 0.0f);
	}
}

MeshData makeBox(const glm::vec3& size, const glm::vec3& color, const glm::vec4& material) {
	MeshData m;
	const glm::vec3 h = 0.5f * size;

	const auto v = [&](float x, float y, float z) {
		return Vertex3D{ glm::vec3(x, y, z), glm::vec3(0.0f, 1.0f, 0.0f), color, material };
	};

	// +Z front, -Z back, +X right, -X left, +Y top, -Y bottom (CCW outward)
	pushQuad(m, v(-h.x, -h.y, h.z), v(h.x, -h.y, h.z), v(h.x, h.y, h.z), v(-h.x, h.y, h.z));
	pushQuad(m, v(h.x, -h.y, -h.z), v(-h.x, -h.y, -h.z), v(-h.x, h.y, -h.z), v(h.x, h.y, -h.z));
	pushQuad(m, v(h.x, -h.y, h.z), v(h.x, -h.y, -h.z), v(h.x, h.y, -h.z), v(h.x, h.y, h.z));
	pushQuad(m, v(-h.x, -h.y, -h.z), v(-h.x, -h.y, h.z), v(-h.x, h.y, h.z), v(-h.x, h.y, -h.z));
	pushQuad(m, v(-h.x, h.y, h.z), v(h.x, h.y, h.z), v(h.x, h.y, -h.z), v(-h.x, h.y, -h.z));
	pushQuad(m, v(-h.x, -h.y, -h.z), v(h.x, -h.y, -h.z), v(h.x, -h.y, h.z), v(-h.x, -h.y, h.z));
	return m;
}

MeshData makeBeveledPanel(const glm::vec3& size, float bevel, const glm::vec3& color, const glm::vec4& material) {
	const float b = std::min({ bevel, size.x * 0.25f, size.y * 0.25f, size.z * 0.25f });
	if (b <= 1e-4f) {
		return makeBox(size, color, material);
	}

	MeshData m;
	const glm::vec3 h = 0.5f * size;
	const glm::vec3 ih = h - glm::vec3(b);

	const auto v = [&](float x, float y, float z, float shade = 1.0f) {
		return Vertex3D{ glm::vec3(x, y, z), glm::vec3(0.0f, 1.0f, 0.0f), color * shade, material };
	};

	// Main inner faces
	pushQuad(m, v(-ih.x, -ih.y, h.z), v(ih.x, -ih.y, h.z), v(ih.x, ih.y, h.z), v(-ih.x, ih.y, h.z));
	pushQuad(m, v(ih.x, -ih.y, -h.z), v(-ih.x, -ih.y, -h.z), v(-ih.x, ih.y, -h.z), v(ih.x, ih.y, -h.z));
	pushQuad(m, v(h.x, -ih.y, ih.z), v(h.x, -ih.y, -ih.z), v(h.x, ih.y, -ih.z), v(h.x, ih.y, ih.z));
	pushQuad(m, v(-h.x, -ih.y, -ih.z), v(-h.x, -ih.y, ih.z), v(-h.x, ih.y, ih.z), v(-h.x, ih.y, -ih.z));
	pushQuad(m, v(-ih.x, h.y, ih.z), v(ih.x, h.y, ih.z), v(ih.x, h.y, -ih.z), v(-ih.x, h.y, -ih.z));
	pushQuad(m, v(-ih.x, -h.y, -ih.z), v(ih.x, -h.y, -ih.z), v(ih.x, -h.y, ih.z), v(-ih.x, -h.y, ih.z));

	// Bevel chamfers around +Z and -Z faces
	const float bs = 0.92f;
	pushQuad(m, v(-ih.x, ih.y, h.z, bs), v(ih.x, ih.y, h.z, bs), v(ih.x, h.y, ih.z, bs), v(-ih.x, h.y, ih.z, bs));
	pushQuad(m, v(-ih.x, -h.y, ih.z, bs), v(ih.x, -h.y, ih.z, bs), v(ih.x, -ih.y, h.z, bs), v(-ih.x, -ih.y, h.z, bs));
	pushQuad(m, v(ih.x, -ih.y, h.z, bs), v(h.x, -ih.y, ih.z, bs), v(h.x, ih.y, ih.z, bs), v(ih.x, ih.y, h.z, bs));
	pushQuad(m, v(-h.x, -ih.y, ih.z, bs), v(-ih.x, -ih.y, h.z, bs), v(-ih.x, ih.y, h.z, bs), v(-h.x, ih.y, ih.z, bs));

	pushQuad(m, v(ih.x, ih.y, -h.z, bs), v(-ih.x, ih.y, -h.z, bs), v(-ih.x, h.y, -ih.z, bs), v(ih.x, h.y, -ih.z, bs));
	pushQuad(m, v(ih.x, -h.y, -ih.z, bs), v(-ih.x, -h.y, -ih.z, bs), v(-ih.x, -ih.y, -h.z, bs), v(ih.x, -ih.y, -h.z, bs));
	pushQuad(m, v(h.x, -ih.y, -ih.z, bs), v(ih.x, -ih.y, -h.z, bs), v(ih.x, ih.y, -h.z, bs), v(h.x, ih.y, -ih.z, bs));
	pushQuad(m, v(-ih.x, -ih.y, -h.z, bs), v(-h.x, -ih.y, -ih.z, bs), v(-h.x, ih.y, -ih.z, bs), v(-ih.x, ih.y, -h.z, bs));

	// Side vertical chamfers
	pushQuad(m, v(ih.x, h.y, ih.z, bs), v(h.x, ih.y, ih.z, bs), v(h.x, ih.y, -ih.z, bs), v(ih.x, h.y, -ih.z, bs));
	pushQuad(m, v(-h.x, ih.y, ih.z, bs), v(-ih.x, h.y, ih.z, bs), v(-ih.x, h.y, -ih.z, bs), v(-h.x, ih.y, -ih.z, bs));
	pushQuad(m, v(h.x, -ih.y, ih.z, bs), v(ih.x, -h.y, ih.z, bs), v(ih.x, -h.y, -ih.z, bs), v(h.x, -ih.y, -ih.z, bs));
	pushQuad(m, v(-ih.x, -h.y, ih.z, bs), v(-h.x, -ih.y, ih.z, bs), v(-h.x, -ih.y, -ih.z, bs), v(-ih.x, -h.y, -ih.z, bs));

	// Corner triangles
	pushTri(m, v(ih.x, ih.y, h.z, bs), v(h.x, ih.y, ih.z, bs), v(ih.x, h.y, ih.z, bs));
	pushTri(m, v(-ih.x, ih.y, h.z, bs), v(-ih.x, h.y, ih.z, bs), v(-h.x, ih.y, ih.z, bs));
	pushTri(m, v(ih.x, -ih.y, h.z, bs), v(ih.x, -h.y, ih.z, bs), v(h.x, -ih.y, ih.z, bs));
	pushTri(m, v(-ih.x, -ih.y, h.z, bs), v(-h.x, -ih.y, ih.z, bs), v(-ih.x, -h.y, ih.z, bs));

	pushTri(m, v(ih.x, ih.y, -h.z, bs), v(ih.x, h.y, -ih.z, bs), v(h.x, ih.y, -ih.z, bs));
	pushTri(m, v(-ih.x, ih.y, -h.z, bs), v(-h.x, ih.y, -ih.z, bs), v(-ih.x, h.y, -ih.z, bs));
	pushTri(m, v(ih.x, -ih.y, -h.z, bs), v(h.x, -ih.y, -ih.z, bs), v(ih.x, -h.y, -ih.z, bs));
	pushTri(m, v(-ih.x, -ih.y, -h.z, bs), v(-ih.x, -h.y, -ih.z, bs), v(-h.x, -ih.y, -ih.z, bs));

	return m;
}

MeshData makeCylinder(
	float radiusBottom,
	float radiusTop,
	float height,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material,
	bool capped) {
	MeshData m;
	const uint32_t segs = std::max(3u, segments);
	const float hy = 0.5f * height;

	for (uint32_t i = 0; i < segs; ++i) {
		const float a0 = (2.0f * kPi * static_cast<float>(i)) / static_cast<float>(segs);
		const float a1 = (2.0f * kPi * static_cast<float>(i + 1)) / static_cast<float>(segs);
		const float c0 = std::cos(a0), s0 = std::sin(a0);
		const float c1 = std::cos(a1), s1 = std::sin(a1);

		const Vertex3D b0{ { c0 * radiusBottom, -hy, s0 * radiusBottom }, {}, color, material };
		const Vertex3D b1{ { c1 * radiusBottom, -hy, s1 * radiusBottom }, {}, color, material };
		const Vertex3D t1{ { c1 * radiusTop, hy, s1 * radiusTop }, {}, color, material };
		const Vertex3D t0{ { c0 * radiusTop, hy, s0 * radiusTop }, {}, color, material };
		pushQuad(m, b0, t0, t1, b1);

		if (capped) {
			if (radiusTop > 1e-4f) {
				const Vertex3D tc{ { 0.0f, hy, 0.0f }, {}, color, material };
				pushTri(m, tc, t1, t0);
			}
			if (radiusBottom > 1e-4f) {
				const Vertex3D bc{ { 0.0f, -hy, 0.0f }, {}, color, material };
				pushTri(m, bc, b0, b1);
			}
		}
	}
	return m;
}

MeshData makeCapsuleLimb(
	float radius,
	float length,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material) {
	// Sleek stylized tapered limb segment centered along -Y from 0 down to -length
	const float bodyLen = std::max(0.05f, length - radius * 0.6f);
	MeshData limb = makeCylinder(radius * 0.85f, radius, bodyLen, segments, color, material, true);
	const glm::mat4 shift = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.5f * length, 0.0f));
	MeshData out;
	out.append(limb, shift);
	return out;
}

MeshData makeCone(
	float radius,
	float height,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material) {
	return makeCylinder(radius, 0.0f, height, segments, color, material, true);
}

MeshData makeFacetedRock(
	float radius,
	uint32_t seed,
	float irregularity,
	const glm::vec3& color,
	const glm::vec4& material) {
	const float phi = 0.5f * (1.0f + std::sqrt(5.0f));
	std::array<glm::vec3, 12> baseVerts = {
		glm::normalize(glm::vec3(-1.0f,  phi,  0.0f)),
		glm::normalize(glm::vec3( 1.0f,  phi,  0.0f)),
		glm::normalize(glm::vec3(-1.0f, -phi,  0.0f)),
		glm::normalize(glm::vec3( 1.0f, -phi,  0.0f)),
		glm::normalize(glm::vec3( 0.0f, -1.0f,  phi)),
		glm::normalize(glm::vec3( 0.0f,  1.0f,  phi)),
		glm::normalize(glm::vec3( 0.0f, -1.0f, -phi)),
		glm::normalize(glm::vec3( 0.0f,  1.0f, -phi)),
		glm::normalize(glm::vec3( phi,  0.0f, -1.0f)),
		glm::normalize(glm::vec3( phi,  0.0f,  1.0f)),
		glm::normalize(glm::vec3(-phi,  0.0f, -1.0f)),
		glm::normalize(glm::vec3(-phi,  0.0f,  1.0f)),
	};

	for (uint32_t i = 0; i < 12; ++i) {
		const float n = hashFloat01(seed * 97u + i * 31u) * 2.0f - 1.0f;
		const float r = radius * (1.0f + irregularity * n);
		baseVerts[i] *= r;
	}

	static constexpr std::array<std::array<uint32_t, 3>, 20> faces = { {
		{ 0, 11,  5 }, { 0,  5,  1 }, { 0,  1,  7 }, { 0,  7, 10 }, { 0, 10, 11 },
		{ 1,  5,  9 }, { 5, 11,  4 }, {11, 10,  2 }, {10,  7,  6 }, { 7,  1,  8 },
		{ 3,  9,  4 }, { 3,  4,  2 }, { 3,  2,  6 }, { 3,  6,  8 }, { 3,  8,  9 },
		{ 4,  9,  5 }, { 2,  4, 11 }, { 6,  2, 10 }, { 8,  6,  7 }, { 9,  8,  1 }
	} };

	MeshData m;
	for (size_t f = 0; f < faces.size(); ++f) {
		const float shade = 0.85f + 0.25f * hashFloat01(seed * 53u + static_cast<uint32_t>(f));
		const glm::vec3 fc = color * shade;
		const Vertex3D a{ baseVerts[faces[f][0]], {}, fc, material };
		const Vertex3D b{ baseVerts[faces[f][1]], {}, fc, material };
		const Vertex3D c{ baseVerts[faces[f][2]], {}, fc, material };
		pushTri(m, a, b, c);
	}
	return m;
}

MeshData makeArch(
	float span,
	float height,
	float thickness,
	float depth,
	uint32_t segments,
	const glm::vec3& color,
	const glm::vec4& material) {
	MeshData m;
	const uint32_t segs = std::max(4u, segments);
	const float rxOuter = 0.5f * span;
	const float rxInner = std::max(0.2f, rxOuter - thickness);
	const float ryOuter = height;
	const float ryInner = std::max(0.2f, ryOuter - thickness);
	const float hz = 0.5f * depth;

	for (uint32_t i = 0; i < segs; ++i) {
		const float t0 = kPi * static_cast<float>(i) / static_cast<float>(segs);
		const float t1 = kPi * static_cast<float>(i + 1) / static_cast<float>(segs);

		const glm::vec2 o0(std::cos(t0) * rxOuter, std::sin(t0) * ryOuter);
		const glm::vec2 o1(std::cos(t1) * rxOuter, std::sin(t1) * ryOuter);
		const glm::vec2 i0(std::cos(t0) * rxInner, std::sin(t0) * ryInner);
		const glm::vec2 i1(std::cos(t1) * rxInner, std::sin(t1) * ryInner);

		const Vertex3D fi0{ { i0.x, i0.y,  hz }, {}, color, material };
		const Vertex3D fo0{ { o0.x, o0.y,  hz }, {}, color, material };
		const Vertex3D fo1{ { o1.x, o1.y,  hz }, {}, color, material };
		const Vertex3D fi1{ { i1.x, i1.y,  hz }, {}, color, material };

		const Vertex3D bi0{ { i0.x, i0.y, -hz }, {}, color, material };
		const Vertex3D bo0{ { o0.x, o0.y, -hz }, {}, color, material };
		const Vertex3D bo1{ { o1.x, o1.y, -hz }, {}, color, material };
		const Vertex3D bi1{ { i1.x, i1.y, -hz }, {}, color, material };

		// Front, back, outer rim, inner soffit
		pushQuad(m, fi0, fo0, fo1, fi1);
		pushQuad(m, bo0, bi0, bi1, bo1);
		pushQuad(m, fo0, bo0, bo1, fo1);
		pushQuad(m, bi0, fi0, fi1, bi1);
	}
	return m;
}

MeshData makeCrystalCluster(
	float height,
	float radius,
	uint32_t seed,
	const glm::vec3& color,
	const glm::vec4& material) {
	MeshData cluster;
	const uint32_t shards = 5;
	for (uint32_t i = 0; i < shards; ++i) {
		const float hScale = (i == 0) ? 1.0f : (0.45f + 0.45f * hashFloat01(seed * 19u + i));
		const float rScale = (i == 0) ? 0.55f : 0.35f;
		MeshData shard = makeCylinder(radius * rScale, radius * rScale * 0.15f, height * hScale, 5, color, material, true);

		glm::mat4 xform(1.0f);
		if (i > 0) {
			const float ang = 2.0f * kPi * static_cast<float>(i - 1) / static_cast<float>(shards - 1);
			const float tilt = 0.25f + 0.25f * hashFloat01(seed * 41u + i);
			xform = glm::rotate(xform, ang, glm::vec3(0.0f, 1.0f, 0.0f));
			xform = glm::translate(xform, glm::vec3(radius * 0.35f, 0.0f, 0.0f));
			xform = glm::rotate(xform, -tilt, glm::vec3(0.0f, 0.0f, 1.0f));
		}
		xform = glm::translate(xform, glm::vec3(0.0f, 0.5f * height * hScale, 0.0f));
		cluster.append(shard, xform);
	}
	return cluster;
}

MeshData makeQuad(float width, float height, const glm::vec3& color, const glm::vec4& material) {
	MeshData m;
	const float hx = 0.5f * width;
	const float hy = 0.5f * height;
	const Vertex3D a{ { -hx, -hy, 0.0f }, { 0.0f, 0.0f, 1.0f }, color, material };
	const Vertex3D b{ {  hx, -hy, 0.0f }, { 0.0f, 0.0f, 1.0f }, color, material };
	const Vertex3D c{ {  hx,  hy, 0.0f }, { 0.0f, 0.0f, 1.0f }, color, material };
	const Vertex3D d{ { -hx,  hy, 0.0f }, { 0.0f, 0.0f, 1.0f }, color, material };
	pushQuad(m, a, b, c, d);
	return m;
}

} // namespace mesh_builder

} // namespace aworld
