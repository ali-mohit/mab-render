#pragma once

#include <glm/glm.hpp>

#include "Camera.h"

// Fly camera: hold the right mouse button over the viewport to look around and move with WASD / QE
class CameraController
{
public:
	// Returns true if the camera changed
	bool OnUpdate(Camera& camera, float ts, bool viewportHovered);
private:
	void SetActive(bool active);
private:
	bool m_Active = false;
	bool m_WasButtonDown = false;
	glm::vec2 m_LastMousePosition{ 0.0f, 0.0f };

	float m_MoveSpeed = 5.0f;
	float m_RotationSpeed = 0.0006f; // Radians per pixel
};
