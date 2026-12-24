#pragma once

#include <cstdint>
#include <glm/glm.hpp>

// Small PCG generator. Each pixel of each frame gets its own stream, so the noise is
// uncorrelated between pixels and does not depend on how work is spread over threads.
class Rng {
public:
	Rng(uint32_t pixelIndex, uint32_t frame)
		: m_State(Hash(pixelIndex ^ Hash(frame))) {}

	uint32_t UInt()
	{
		m_State = m_State * 747796405u + 2891336453u;
		return Permute(m_State);
	}

	// [0, 1)
	float Float() { return (float)(UInt() >> 8) * (1.0f / 16777216.0f); }

	glm::vec3 Vec3(float min, float max)
	{
		// Separate statements: the evaluation order of function arguments is unspecified
		float x = Float();
		float y = Float();
		float z = Float();
		return glm::vec3(x, y, z) * (max - min) + min;
	}
private:
	static uint32_t Permute(uint32_t state)
	{
		uint32_t word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
		return (word >> 22u) ^ word;
	}
	static uint32_t Hash(uint32_t value) { return Permute(value * 747796405u + 2891336453u); }
private:
	uint32_t m_State;
};
