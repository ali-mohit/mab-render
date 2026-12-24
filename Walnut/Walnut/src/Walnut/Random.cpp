#include "Random.h"

namespace Walnut {

	// Seeded per thread: Init() only reaches the thread that calls it
	thread_local std::mt19937 Random::s_RandomEngine{ std::random_device{}() };
	std::uniform_int_distribution<std::mt19937::result_type> Random::s_Distribution;

}