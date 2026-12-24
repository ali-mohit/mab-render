#pragma once

#include <cstdint>
#include <glm/glm.hpp>

// Pinhole camera. Input handling lives in CameraController.
class Camera
{
public:
	Camera(float verticalFOV, float nearClip, float farClip);

	void OnResize(uint32_t width, uint32_t height);

	// Moves along the camera's right (x), the world's up (y) and the camera's forward (z)
	void Move(const glm::vec3& offset);
	// Radians. Positive yaw turns right, positive pitch looks up; pitch stops just short of vertical
	void Rotate(float yawDelta, float pitchDelta);

	const glm::mat4& GetProjection() const { return m_Projection; }
	const glm::mat4& GetInverseProjection() const { return m_InverseProjection; }
	const glm::mat4& GetView() const { return m_View; }
	const glm::mat4& GetInverseView() const { return m_InverseView; }

	const glm::vec3& GetPosition() const { return m_Position; }
	const glm::vec3& GetDirection() const { return m_ForwardDirection; }

	uint32_t GetViewportWidth() const { return m_ViewportWidth; }
	uint32_t GetViewportHeight() const { return m_ViewportHeight; }

	// Unit world space direction through the center of a pixel. Row 0 is the bottom of the image.
	glm::vec3 GetRayDirection(uint32_t x, uint32_t y) const
	{
		return glm::normalize(m_RayCorner + ((float)x + 0.5f) * m_RayStepX + ((float)y + 0.5f) * m_RayStepY);
	}
private:
	void RecalculateProjection();
	void RecalculateView();
	void RecalculateRaySteps();
private:
	glm::mat4 m_Projection{ 1.0f };
	glm::mat4 m_View{ 1.0f };
	glm::mat4 m_InverseProjection{ 1.0f };
	glm::mat4 m_InverseView{ 1.0f };

	float m_VerticalFOV = 45.0f;
	float m_NearClip = 0.1f;
	float m_FarClip = 100.0f;

	glm::vec3 m_Position{ 0.0f, 0.0f, 6.0f };
	float m_Yaw = 0.0f;
	float m_Pitch = 0.0f;

	// Derived from yaw and pitch
	glm::vec3 m_ForwardDirection{ 0.0f, 0.0f, -1.0f };
	glm::vec3 m_RightDirection{ 1.0f, 0.0f, 0.0f };

	// Ray through the bottom left corner of the image plane, and the step from pixel to pixel
	glm::vec3 m_RayCorner{ 0.0f, 0.0f, -1.0f };
	glm::vec3 m_RayStepX{ 0.0f };
	glm::vec3 m_RayStepY{ 0.0f };

	uint32_t m_ViewportWidth = 0, m_ViewportHeight = 0;
};
