#include "Renderer.h"

#include <algorithm>
#include <cassert>
#include <execution>
#include <limits>
#include <numeric>

#include "Utilities.h"

static const glm::vec3 s_SkyColor(0.6f, 0.7f, 0.9f);
static const glm::vec3 s_ToLight = glm::normalize(glm::vec3(1, 1, 1));

void Renderer::OnResize(uint32_t width, uint32_t height)
{
	if (width == m_Width && height == m_Height)
		return;

	m_Width = width;
	m_Height = height;

	m_ImageData.assign((size_t)width * height, 0);
	m_AccumulationData.assign((size_t)width * height, glm::vec4(0.0f));

	m_Rows.resize(height);
	std::iota(m_Rows.begin(), m_Rows.end(), 0);

	ResetFrameIndex();
}

void Renderer::Render(const Scene& scene, const Camera& camera)
{
	assert(camera.GetViewportWidth() == m_Width && camera.GetViewportHeight() == m_Height);

	if (m_FrameIndex == 1)
		std::fill(m_AccumulationData.begin(), m_AccumulationData.end(), glm::vec4(0.0f));

	auto renderRow = [&](uint32_t y) { RenderRow(scene, camera, y); };

	if (m_Settings.Multithreaded)
		std::for_each(std::execution::par, m_Rows.begin(), m_Rows.end(), renderRow);
	else
		std::for_each(m_Rows.begin(), m_Rows.end(), renderRow);

	m_NoiseFrame++;

	if (m_Settings.Accumulate)
		m_FrameIndex++;
	else
		m_FrameIndex = 1;
}

void Renderer::RenderRow(const Scene& scene, const Camera& camera, uint32_t y)
{
	const float newWeight = 1.0f / (float)m_FrameIndex;
	const float oldWeight = (float)(m_FrameIndex - 1) / (float)m_FrameIndex;

	for (uint32_t x = 0; x < m_Width; x++) {
		const size_t index = x + (size_t)y * m_Width;

		// Keep this in two steps. As one expression MSVC reads the returned color back in a way
		// that stalls store forwarding, which costs more than tracing a primary ray.
		const glm::vec4 sample = PerPixel(scene, camera, x, y);
		const glm::vec4 average = m_AccumulationData[index] * oldWeight + sample * newWeight;
		m_AccumulationData[index] = average;

		m_ImageData[index] = Utilities::ConvertToRGBA(glm::clamp(average, glm::vec4(0.0f), glm::vec4(1.0f)));
	}
}

glm::vec4 Renderer::PerPixel(const Scene& scene, const Camera& camera, uint32_t x, uint32_t y) const
{
	Rng rng(x + y * m_Width, m_NoiseFrame);

	Ray ray;
	ray.Origin = camera.GetPosition();
	ray.Direction = camera.GetRayDirection(x, y);

	const uint32_t bounces = 5;

	glm::vec3 finalColor(0.0f);
	float multiplier = 1.0f;

	for (uint32_t i = 0; i < bounces; i++) {
		HitPayload payload = TraceRay(scene, ray);

		// Check if miss happened
		if (payload.HitDistance < 0.0f) {
			finalColor += s_SkyColor * multiplier;
			break;
		}

		float lightIntensity = glm::max(glm::dot(payload.WorldNormal, s_ToLight), 0.0f);

		const Sphere& sphere = scene.SphereList[payload.ObjectIndex];
		const MaterialDescription& material = scene.MaterialList[sphere.MaterialIndex];

		finalColor += material.Albedo * lightIntensity * multiplier;
		multiplier *= 0.5f;

		ray.Origin = payload.WorldPosition + payload.WorldNormal * 0.0001f;
		ray.Direction = SampleReflection(ray.Direction, payload.WorldNormal, material.Roughness, rng);
	}

	return glm::vec4(finalColor, 1.0f);
}

glm::vec3 Renderer::SampleReflection(const glm::vec3& direction, const glm::vec3& normal, float roughness, Rng& rng)
{
	// A perfect mirror needs no random numbers
	if (roughness <= 0.0f)
		return glm::reflect(direction, normal);

	// The offset is shorter than the normal for roughness <= 1, so the sum is never zero
	glm::vec3 tiltedNormal = glm::normalize(normal + roughness * rng.Vec3(-0.5f, 0.5f));
	glm::vec3 reflected = glm::reflect(direction, tiltedNormal);

	// A strongly tilted normal can send the ray into the surface; mirror it back out
	float height = glm::dot(reflected, normal);
	if (height < 0.0f)
		reflected -= 2.0f * height * normal;

	return reflected; // Reflections keep the unit length of the incoming direction
}

Renderer::HitPayload Renderer::TraceRay(const Scene& scene, const Ray& ray)
{
	// (D.D)t^2 + 2(O.D)t + (O.O - R^2) = 0
	// Where
	// R = Radius
	// O = Ray Origin, relative to the center of the sphere
	// D = Ray Direction
	// t = Hit Distance
	//
	// With halfB = O.D the solutions are (-halfB +- sqrt(halfB^2 - a * c)) / a

	float hitDistance = std::numeric_limits<float>::max();
	int hitObjectIndex = -1;

	const float a = glm::dot(ray.Direction, ray.Direction);
	const float inverseA = 1.0f / a;

	for (size_t i = 0; i < scene.SphereList.size(); i++) {
		const Sphere& sphere = scene.SphereList[i];

		glm::vec3 origin = ray.Origin - sphere.Position;

		float halfB = glm::dot(origin, ray.Direction);
		float c = glm::dot(origin, origin) - sphere.Radius * sphere.Radius;

		float discriminant = halfB * halfB - a * c;
		if (discriminant < 0.0f)
			continue;

		// Only the near intersection: spheres are not visible from the inside
		float t = (-halfB - glm::sqrt(discriminant)) * inverseA;

		if (t > 0.0f && t < hitDistance) {
			hitDistance = t;
			hitObjectIndex = (int)i;
		}
	}

	if (hitObjectIndex < 0)
		return Miss();

	return ClosestHit(scene, ray, hitDistance, hitObjectIndex);
}

Renderer::HitPayload Renderer::ClosestHit(const Scene& scene, const Ray& ray, float hitDistance, int objectIndex)
{
	const Sphere& sphere = scene.SphereList[objectIndex];

	// Work relative to the sphere center to keep precision
	glm::vec3 localPosition = (ray.Origin - sphere.Position) + ray.Direction * hitDistance;

	HitPayload payload;
	payload.HitDistance = hitDistance;
	payload.ObjectIndex = objectIndex;
	payload.WorldNormal = glm::normalize(localPosition);
	payload.WorldPosition = localPosition + sphere.Position;

	return payload;
}

Renderer::HitPayload Renderer::Miss()
{
	return HitPayload();
}
