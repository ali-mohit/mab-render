#include "CameraController.h"

#include "Walnut/Input/Input.h"

using namespace Walnut;

bool CameraController::OnUpdate(Camera& camera, float ts, bool viewportHovered)
{
	const glm::vec2 mousePosition = Input::GetMousePosition();
	const glm::vec2 mouseDelta = mousePosition - m_LastMousePosition;
	m_LastMousePosition = mousePosition;

	// Only a click that starts over the viewport takes control, not one dragged in from a panel
	const bool buttonDown = Input::IsMouseButtonDown(MouseButton::Right);
	if (!buttonDown)
		SetActive(false);
	else if (!m_WasButtonDown && viewportHovered)
		SetActive(true);
	m_WasButtonDown = buttonDown;

	if (!m_Active)
		return false;

	glm::vec3 offset(0.0f);
	if (Input::IsKeyDown(KeyCode::W))
		offset.z += 1.0f;
	else if (Input::IsKeyDown(KeyCode::S))
		offset.z -= 1.0f;
	if (Input::IsKeyDown(KeyCode::D))
		offset.x += 1.0f;
	else if (Input::IsKeyDown(KeyCode::A))
		offset.x -= 1.0f;
	if (Input::IsKeyDown(KeyCode::E))
		offset.y += 1.0f;
	else if (Input::IsKeyDown(KeyCode::Q))
		offset.y -= 1.0f;

	bool changed = false;

	if (offset != glm::vec3(0.0f)) {
		camera.Move(offset * m_MoveSpeed * ts);
		changed = true;
	}

	if (mouseDelta != glm::vec2(0.0f)) {
		camera.Rotate(mouseDelta.x * m_RotationSpeed, -mouseDelta.y * m_RotationSpeed);
		changed = true;
	}

	return changed;
}

void CameraController::SetActive(bool active)
{
	if (active == m_Active)
		return;

	m_Active = active;
	Input::SetCursorMode(active ? CursorMode::Locked : CursorMode::Normal);
}
