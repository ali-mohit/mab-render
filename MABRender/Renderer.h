#pragma once

#include <cstdint>
#include <vector>

#include <glm/glm.hpp>

#include "Camera.h"
#include "Ray.h"
#include "Rng.h"
#include "Scene.h"

// CPU ray tracer. Produces RGBA8 pixels in memory and knows nothing about Vulkan or the UI.
class Renderer {
public:
	struct Settings {
		bool Accumulate = true;
		bool Multithreaded = true;
	};

	struct HitPayload {
		float HitDistance = -1.0f; // Negative means nothing was hit
		glm::vec3 WorldNormal{ 0.0f };
		glm::vec3 WorldPosition{ 0.0f };

		int ObjectIndex = -1;
	};
public:
	void OnResize(uint32_t width, uint32_t height);
	// The camera must have been resized to the same dimensions
	void Render(const Scene& scene, const Camera& camera);

	uint32_t GetWidth() const { return m_Width; }
	uint32_t GetHeight() const { return m_Height; }
	// Row 0 is the bottom of the image
	const std::vector<uint32_t>& GetPixels() const { return m_ImageData; }
	const std::vector<glm::vec4>& GetAccumulatedColor() const { return m_AccumulationData; }

	void ResetFrameIndex() { m_FrameIndex = 1; }
	uint32_t GetFrameIndex() const { return m_FrameIndex; }
	Settings& GetSettings() { return m_Settings; }

	static HitPayload TraceRay(const Scene& scene, const Ray& ray);
	// Mirrors a unit direction around a randomly tilted normal; the result is unit length and above the surface
	static glm::vec3 SampleReflection(const glm::vec3& direction, const glm::vec3& normal, float roughness, Rng& rng);
private:
	void RenderRow(const Scene& scene, const Camera& camera, uint32_t y);
	glm::vec4 PerPixel(const Scene& scene, const Camera& camera, uint32_t x, uint32_t y) const; // RayGen shader

	static HitPayload ClosestHit(const Scene& scene, const Ray& ray, float hitDistance, int objectIndex);
	static HitPayload Miss();
private:
	Settings m_Settings;

	uint32_t m_Width = 0, m_Height = 0;
	std::vector<uint32_t> m_ImageData;
	std::vector<glm::vec4> m_AccumulationData;
	std::vector<uint32_t> m_Rows;

	uint32_t m_FrameIndex = 1;  // Number of samples in the running average, including the next one
	uint32_t m_NoiseFrame = 0;  // Never reset, so the noise also changes when not accumulating
};
