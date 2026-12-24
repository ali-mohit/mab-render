#include <cmath>
#include <cstdio>
#include <set>

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include "Camera.h"
#include "Renderer.h"
#include "Rng.h"

static int s_Failures = 0;

#define CHECK(condition) \
	do { \
		if (!(condition)) { \
			printf("    FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); \
			s_Failures++; \
		} \
	} while (false)

static bool Near(float a, float b, float tolerance) { return std::abs(a - b) <= tolerance; }
static bool Near(const glm::vec3& a, const glm::vec3& b, float tolerance) { return glm::length(a - b) <= tolerance; }

static Scene DefaultScene(float groundRoughness = 0.1f)
{
	Scene scene;
	scene.MaterialList = { { { 1.0f, 0.0f, 1.0f }, 0.0f, 0.0f }, { { 0.02f, 0.34f, 0.58f }, groundRoughness, 0.0f } };
	scene.SphereList = { { { 0.0f, 0.0f, 0.0f }, 1.0f, 0 }, { { 0.0f, -101.0f, 0.0f }, 100.0f, 1 } };
	return scene;
}

static Camera MakeCamera(uint32_t width, uint32_t height)
{
	Camera camera(45.0f, 0.1f, 100.0f);
	camera.OnResize(width, height);
	return camera;
}

// The hit distance used to be multiplied by a = dot(D, D) instead of divided by it
static void HitDistanceDoesNotDependOnDirectionLength()
{
	const Scene scene = DefaultScene();

	for (float length : { 0.1f, 0.5f, 1.0f, 2.0f, 10.0f }) {
		Renderer::HitPayload hit = Renderer::TraceRay(scene, { { 0.0f, 0.0f, 6.0f }, { 0.0f, 0.0f, -length } });

		CHECK(hit.ObjectIndex == 0);
		CHECK(Near(hit.HitDistance, 5.0f / length, 1e-3f / length));
		CHECK(Near(hit.WorldPosition, { 0.0f, 0.0f, 1.0f }, 1e-3f));
		CHECK(Near(hit.WorldNormal, { 0.0f, 0.0f, 1.0f }, 1e-3f));
	}
}

static void TraceRayFindsClosestObject()
{
	Scene scene = DefaultScene();
	scene.SphereList.push_back({ { 0.0f, 0.0f, 3.0f }, 0.5f, 0 });

	CHECK(Renderer::TraceRay(scene, { { 0, 0, 6 }, { 0, 0, -1 } }).ObjectIndex == 2);
	// Away from, and past, everything
	CHECK(Renderer::TraceRay(scene, { { 0, 0, 6 }, { 0, 0, 1 } }).HitDistance < 0.0f);
	CHECK(Renderer::TraceRay(scene, { { 0, 0, 6 }, { 0, 1, 0 } }).HitDistance < 0.0f);
	CHECK(Renderer::TraceRay(Scene(), { { 0, 0, 6 }, { 0, 0, -1 } }).HitDistance < 0.0f);
}

// Rough reflections used to be of arbitrary length and could point into the surface
static void ReflectionsAreUnitLengthAndAboveSurface()
{
	const glm::vec3 normal(0.0f, 1.0f, 0.0f);

	for (float roughness : { 0.0f, 0.1f, 0.5f, 1.0f }) {
		for (float slope : { 0.01f, 0.5f, 5.0f }) {
			const glm::vec3 incoming = glm::normalize(glm::vec3(1.0f, -slope, 0.0f));
			bool unitLength = true, aboveSurface = true;

			for (uint32_t i = 0; i < 20000; i++) {
				Rng rng(i, 0);
				const glm::vec3 reflected = Renderer::SampleReflection(incoming, normal, roughness, rng);
				unitLength &= Near(glm::length(reflected), 1.0f, 1e-4f);
				aboveSurface &= glm::dot(reflected, normal) >= -1e-5f;
			}
			CHECK(unitLength);
			CHECK(aboveSurface);
		}
	}

	Rng rng(0, 0);
	const glm::vec3 mirrored = Renderer::SampleReflection(glm::normalize(glm::vec3(1, -1, 0)), normal, 0.0f, rng);
	CHECK(Near(mirrored, glm::normalize(glm::vec3(1, 1, 0)), 1e-5f));
}

static void RandomStreamsDifferPerPixelAndFrame()
{
	std::set<uint32_t> firstValues;
	for (uint32_t frame = 0; frame < 10; frame++)
		for (uint32_t pixel = 0; pixel < 1000; pixel++)
			firstValues.insert(Rng(pixel, frame).UInt());
	CHECK(firstValues.size() > 9990); // A few 32 bit collisions would be acceptable

	double sum = 0.0;
	float smallest = 1.0f, largest = 0.0f;
	for (uint32_t pixel = 0; pixel < 100000; pixel++) {
		const float value = Rng(pixel, 0).Float();
		sum += value;
		smallest = glm::min(smallest, value);
		largest = glm::max(largest, value);
	}
	CHECK(Near((float)(sum / 100000.0), 0.5f, 0.01f));
	CHECK(smallest >= 0.0f && smallest < 0.01f);
	CHECK(largest < 1.0f && largest > 0.99f);
}

// Compares against unprojecting pixel centers with the camera matrices
static void RayDirectionsMatchProjection()
{
	Camera camera = MakeCamera(160, 90);
	camera.Rotate(0.7f, -0.3f);
	camera.Move({ 1.0f, 2.0f, 3.0f });

	for (uint32_t y = 0; y < 90; y += 11) {
		for (uint32_t x = 0; x < 160; x += 13) {
			const glm::vec2 coord = glm::vec2((x + 0.5f) / 160.0f, (y + 0.5f) / 90.0f) * 2.0f - 1.0f;
			const glm::vec4 target = camera.GetInverseProjection() * glm::vec4(coord, 1.0f, 1.0f);
			const glm::vec3 expected = glm::vec3(camera.GetInverseView() * glm::vec4(glm::normalize(glm::vec3(target) / target.w), 0.0f));
			CHECK(Near(camera.GetRayDirection(x, y), expected, 1e-4f));
		}
	}
}

static void CameraStaysUsableWhenLookingUp()
{
	Camera camera = MakeCamera(64, 64);
	CHECK(Near(camera.GetDirection(), { 0, 0, -1 }, 1e-6f));

	camera.Rotate(glm::half_pi<float>(), 0.0f);
	CHECK(Near(camera.GetDirection(), { 1, 0, 0 }, 1e-5f)); // Positive yaw turns right

	camera.Rotate(0.0f, 100.0f);
	CHECK(camera.GetDirection().y > 0.99f && camera.GetDirection().y < 1.0f);

	// Strafing used to slow down with pitch
	const glm::vec3 before = camera.GetPosition();
	camera.Move({ 2.0f, 0.0f, 0.0f });
	CHECK(Near(glm::length(camera.GetPosition() - before), 2.0f, 1e-3f));

	camera.Rotate(0.0f, -200.0f);
	CHECK(camera.GetDirection().y < -0.99f);
	CHECK(Near(glm::length(camera.GetRayDirection(0, 0)), 1.0f, 1e-4f));
}

static void RendersExpectedColors()
{
	const Scene scene = DefaultScene();
	const Camera camera = MakeCamera(101, 101);
	Renderer renderer;
	renderer.OnResize(101, 101);
	renderer.Render(scene, camera);

	const auto& color = renderer.GetAccumulatedColor();

	// Top left: sky
	CHECK(Near(glm::vec3(color[100 * 101]), { 0.6f, 0.7f, 0.9f }, 1e-5f));

	// Center: the pink sphere facing the camera, which reflects the sky at half strength
	const float light = 1.0f / std::sqrt(3.0f);
	CHECK(Near(glm::vec3(color[50 * 101 + 50]), glm::vec3(light, 0.0f, light) + 0.5f * glm::vec3(0.6f, 0.7f, 0.9f), 1e-3f));

	// 8 bit output is packed as ABGR
	CHECK(renderer.GetPixels()[100 * 101] == 0xffe5b299u || renderer.GetPixels()[100 * 101] == 0xffe5b298u);
}

static void ThreadCountDoesNotChangeTheImage()
{
	const Scene scene = DefaultScene(0.5f);
	const Camera camera = MakeCamera(160, 90);

	Renderer parallel, serial;
	serial.GetSettings().Multithreaded = false;
	for (Renderer* renderer : { &parallel, &serial }) {
		renderer->OnResize(160, 90);
		for (int i = 0; i < 4; i++)
			renderer->Render(scene, camera);
	}

	CHECK(parallel.GetAccumulatedColor() == serial.GetAccumulatedColor());
	CHECK(parallel.GetPixels() == serial.GetPixels());
}

static void AccumulationReducesNoise()
{
	const Scene scene = DefaultScene(0.5f);
	const Camera camera = MakeCamera(80, 45);

	auto render = [&](Renderer& renderer, int frames) {
		renderer.OnResize(80, 45);
		for (int i = 0; i < frames; i++)
			renderer.Render(scene, camera);
	};
	auto difference = [](const Renderer& a, const Renderer& b) {
		double sum = 0.0;
		for (size_t i = 0; i < a.GetAccumulatedColor().size(); i++)
			sum += glm::length(a.GetAccumulatedColor()[i] - b.GetAccumulatedColor()[i]);
		return sum;
	};

	Renderer reference, one, many;
	render(reference, 512);
	render(one, 1);
	render(many, 64);
	CHECK(difference(many, reference) < 0.35 * difference(one, reference));

	// Restarting discards the old average
	CHECK(many.GetFrameIndex() == 65);
	many.ResetFrameIndex();
	many.Render(scene, camera);
	CHECK(many.GetFrameIndex() == 2);
	CHECK(difference(many, reference) > 0.5 * difference(one, reference));

	// Without accumulation every frame still gets new noise
	Renderer live;
	live.GetSettings().Accumulate = false;
	render(live, 1);
	const auto first = live.GetAccumulatedColor();
	live.Render(scene, camera);
	CHECK(live.GetFrameIndex() == 1);
	CHECK(live.GetAccumulatedColor() != first);
}

static void HandlesResize()
{
	const Scene scene = DefaultScene();
	Renderer renderer;
	Camera camera = MakeCamera(64, 32);

	for (glm::uvec2 size : { glm::uvec2(64, 32), glm::uvec2(1, 1), glm::uvec2(200, 100) }) {
		renderer.OnResize(size.x, size.y);
		camera.OnResize(size.x, size.y);
		renderer.Render(scene, camera);
		CHECK(renderer.GetPixels().size() == (size_t)size.x * size.y);
		CHECK(renderer.GetFrameIndex() == 2);
	}

	Renderer empty;
	empty.OnResize(0, 0);
	empty.Render(scene, Camera(45.0f, 0.1f, 100.0f));
	CHECK(empty.GetPixels().empty());
}

int main()
{
	struct Test { const char* Name; void (*Run)(); };
	const Test tests[] = {
		{ "Hit distance does not depend on direction length", HitDistanceDoesNotDependOnDirectionLength },
		{ "TraceRay finds the closest object", TraceRayFindsClosestObject },
		{ "Reflections are unit length and above the surface", ReflectionsAreUnitLengthAndAboveSurface },
		{ "Random streams differ per pixel and frame", RandomStreamsDifferPerPixelAndFrame },
		{ "Ray directions match the projection", RayDirectionsMatchProjection },
		{ "Camera stays usable when looking up", CameraStaysUsableWhenLookingUp },
		{ "Renders the expected colors", RendersExpectedColors },
		{ "Thread count does not change the image", ThreadCountDoesNotChangeTheImage },
		{ "Accumulation reduces noise", AccumulationReducesNoise },
		{ "Handles resize", HandlesResize },
	};

	for (const Test& test : tests) {
		const int before = s_Failures;
		test.Run();
		printf("[%s] %s\n", s_Failures == before ? " OK " : "FAIL", test.Name);
	}

	printf("%d check(s) failed\n", s_Failures);
	return s_Failures == 0 ? 0 : 1;
}
