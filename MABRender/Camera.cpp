#include "Camera.h"

#include <glm/gtc/matrix_transform.hpp>

static constexpr glm::vec3 s_UpDirection(0.0f, 1.0f, 0.0f);

Camera::Camera(float verticalFOV, float nearClip, float farClip)
	: m_VerticalFOV(verticalFOV), m_NearClip(nearClip), m_FarClip(farClip)
{
	RecalculateView();
}

void Camera::OnResize(uint32_t width, uint32_t height)
{
	if (width == 0 || height == 0 || (width == m_ViewportWidth && height == m_ViewportHeight))
		return;

	m_ViewportWidth = width;
	m_ViewportHeight = height;

	RecalculateProjection();
	RecalculateRaySteps();
}

void Camera::Move(const glm::vec3& offset)
{
	m_Position += m_RightDirection * offset.x + s_UpDirection * offset.y + m_ForwardDirection * offset.z;
	RecalculateView();
}

void Camera::Rotate(float yawDelta, float pitchDelta)
{
	// Looking straight up or down would make the right direction undefined
	const float maxPitch = glm::radians(89.0f);

	m_Yaw += yawDelta;
	m_Pitch = glm::clamp(m_Pitch + pitchDelta, -maxPitch, maxPitch);

	RecalculateView();
	RecalculateRaySteps();
}

void Camera::RecalculateProjection()
{
	m_Projection = glm::perspectiveFov(glm::radians(m_VerticalFOV), (float)m_ViewportWidth, (float)m_ViewportHeight, m_NearClip, m_FarClip);
	m_InverseProjection = glm::inverse(m_Projection);
}

void Camera::RecalculateView()
{
	m_ForwardDirection = glm::vec3(
		glm::sin(m_Yaw) * glm::cos(m_Pitch),
		glm::sin(m_Pitch),
		-glm::cos(m_Yaw) * glm::cos(m_Pitch));
	m_RightDirection = glm::normalize(glm::cross(m_ForwardDirection, s_UpDirection));

	m_View = glm::lookAt(m_Position, m_Position + m_ForwardDirection, s_UpDirection);
	m_InverseView = glm::inverse(m_View);
}

void Camera::RecalculateRaySteps()
{
	if (m_ViewportWidth == 0 || m_ViewportHeight == 0)
		return;

	// Image plane at distance 1 in front of the camera; pixels are square
	const float pixelSize = 2.0f * glm::tan(glm::radians(m_VerticalFOV) * 0.5f) / (float)m_ViewportHeight;
	const glm::vec3 cameraUp = glm::cross(m_RightDirection, m_ForwardDirection);

	m_RayStepX = m_RightDirection * pixelSize;
	m_RayStepY = cameraUp * pixelSize;
	m_RayCorner = m_ForwardDirection
		- m_RayStepX * ((float)m_ViewportWidth * 0.5f)
		- m_RayStepY * ((float)m_ViewportHeight * 0.5f);
}
