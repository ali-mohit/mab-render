#include "Walnut/Application.h"
#include "Walnut/EntryPoint.h"

#include "Walnut/Image.h"
#include "Walnut/Timer.h"

#include "../Camera.h"
#include "../CameraController.h"
#include "../Renderer.h"
#include "DefaultLayout.h"

#include "glm/gtc/type_ptr.hpp"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>

class RendererLayer : public Walnut::Layer
{
public:
	explicit RendererLayer(bool smokeTest)
		: m_Camera(45.0f, 0.1f, 100.0f), m_SmokeTest(smokeTest)
	{
		MaterialDescription& pinkSphere = m_Scene.MaterialList.emplace_back();
		pinkSphere.Albedo = { 1.0f, 0.0f, 1.0f };
		pinkSphere.Roughness = 0.0f;

		MaterialDescription& blueSphere = m_Scene.MaterialList.emplace_back();
		blueSphere.Albedo = { 0.02f, 0.34f, 0.58f };
		blueSphere.Roughness = 0.1f;

		{
			Sphere sphere;
			sphere.Position = { 0.0f, 0.0f, 0.0f };
			sphere.Radius = 1.0f;
			sphere.MaterialIndex = 0;
			m_Scene.SphereList.push_back(sphere);
		}

		{
			Sphere sphere;
			sphere.Position = { 0.0f, -101.0f, 0.0f };
			sphere.Radius = 100.0f;
			sphere.MaterialIndex = 1;
			m_Scene.SphereList.push_back(sphere);
		}
	}

	virtual void OnAttach() override
	{
		const char* iniFile = ImGui::GetIO().IniFilename;
		if (iniFile && !std::filesystem::exists(iniFile))
			ImGui::LoadIniSettingsFromMemory(s_DefaultLayout);
	}

	virtual void OnUpdate(float ts) override
	{
		if (m_CameraController.OnUpdate(m_Camera, ts, m_ViewportHovered))
			m_Renderer.ResetFrameIndex();
	}

	virtual void OnUIRender() override
	{
		bool changed = DrawSettingsPanel();
		changed |= DrawScenePanel();
		if (changed)
			m_Renderer.ResetFrameIndex();

		DrawViewport();
		Render();

		if (m_SmokeTest)
			SmokeTestStep();
	}
private:
	bool DrawSettingsPanel()
	{
		ImGui::Begin("Settings");
		ImGui::Text("Last render: %.3fms", m_LastRenderTime);
		ImGui::Text("Samples: %u", m_Renderer.GetFrameIndex() - 1);

		bool changed = ImGui::Checkbox("Accumulate", &m_Renderer.GetSettings().Accumulate);
		changed |= ImGui::Button("Reset");

		ImGui::End();
		return changed;
	}

	bool DrawScenePanel()
	{
		// Without AlwaysClamp, Ctrl+click accepts any typed value, e.g. a material that does not exist
		const ImGuiSliderFlags clamp = ImGuiSliderFlags_AlwaysClamp;

		// Combine with |= and not ||: every widget has to be submitted every frame
		bool changed = false;

		ImGui::Begin("Scene");

		for (size_t i = 0; i < m_Scene.SphereList.size(); i++) {
			Sphere& sphere = m_Scene.SphereList[i];
			const std::string id = std::to_string(i);

			changed |= ImGui::DragFloat3(("Position Object " + id).c_str(), glm::value_ptr(sphere.Position), 0.1f);
			changed |= ImGui::DragFloat(("Radius Object " + id).c_str(), &sphere.Radius, 0.1f, 0.001f, 100000.0f, "%.3f", clamp);
			changed |= ImGui::DragInt(("Material Index Object " + id).c_str(), &sphere.MaterialIndex, 1.0f, 0, (int)m_Scene.MaterialList.size() - 1, "%d", clamp);

			ImGui::Separator();
		}

		for (size_t i = 0; i < m_Scene.MaterialList.size(); i++) {
			MaterialDescription& material = m_Scene.MaterialList[i];
			const std::string id = std::to_string(i);

			changed |= ImGui::ColorEdit3(("Albedo Material " + id).c_str(), glm::value_ptr(material.Albedo));
			changed |= ImGui::DragFloat(("Roughness Material " + id).c_str(), &material.Roughness, 0.05f, 0.0f, 1.0f, "%.3f", clamp);
			changed |= ImGui::DragFloat(("Metalic Material " + id).c_str(), &material.Metalic, 0.05f, 0.0f, 1.0f, "%.3f", clamp);

			ImGui::Separator();
		}

		ImGui::End();
		return changed;
	}

	void DrawViewport()
	{
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::Begin("Viewport");

		m_ViewportHovered = ImGui::IsWindowHovered();

		// Can be zero or negative when the panel is collapsed or very small
		const ImVec2 available = ImGui::GetContentRegionAvail();
		m_ViewportWidth = available.x >= 1.0f ? (uint32_t)available.x : 0;
		m_ViewportHeight = available.y >= 1.0f ? (uint32_t)available.y : 0;

		// Flipped vertically: row 0 of the renderer is the bottom of the image
		if (m_FinalImage)
			ImGui::Image(
				m_FinalImage->GetDescriptorSet(),
				{ (float)m_FinalImage->GetWidth(), (float)m_FinalImage->GetHeight() },
				ImVec2(0, 1), ImVec2(1, 0));

		ImGui::End();
		ImGui::PopStyleVar();
	}

	void Render()
	{
		if (m_ViewportWidth == 0 || m_ViewportHeight == 0)
			return;

		Walnut::Timer timer;

		m_Renderer.OnResize(m_ViewportWidth, m_ViewportHeight);
		m_Camera.OnResize(m_ViewportWidth, m_ViewportHeight);
		m_Renderer.Render(m_Scene, m_Camera);

		if (m_FinalImage)
			m_FinalImage->Resize(m_ViewportWidth, m_ViewportHeight);
		else
			m_FinalImage = std::make_unique<Walnut::Image>(m_ViewportWidth, m_ViewportHeight, Walnut::ImageFormat::RGBA);
		m_FinalImage->SetData(m_Renderer.GetPixels().data());

		m_LastRenderTime = timer.ElapsedMillis();
	}

	// Resizes the image more often than the descriptor pool has room for (11000), then quits.
	// Used by scripts/BuildAndTest.ps1 to check that nothing leaks and Vulkan reports no errors.
	void SmokeTestStep()
	{
		if (!m_FinalImage)
			return;

		for (int i = 0; i < 100; i++)
			m_FinalImage->Resize(64 + (i & 1), 64);
		m_FinalImage->Resize(m_ViewportWidth, m_ViewportHeight);
		m_FinalImage->SetData(m_Renderer.GetPixels().data());

		if (++m_SmokeTestFrames == 130) {
			printf("Smoke test finished\n");
			Walnut::Application::Get().Close();
		}
	}
private:
	Renderer m_Renderer;
	Scene m_Scene;
	Camera m_Camera;
	CameraController m_CameraController;
	std::unique_ptr<Walnut::Image> m_FinalImage;

	uint32_t m_ViewportWidth = 0;
	uint32_t m_ViewportHeight = 0;
	bool m_ViewportHovered = false;
	float m_LastRenderTime = 0.0f;

	bool m_SmokeTest = false;
	int m_SmokeTestFrames = 0;
};

Walnut::Application* Walnut::CreateApplication(int argc, char** argv)
{
	Walnut::ApplicationSpecification spec;
	spec.Name = "M-Renderer";

	const bool smokeTest = argc > 1 && std::strcmp(argv[1], "--smoke-test") == 0;

	Walnut::Application* app = new Walnut::Application(spec);
	app->PushLayer(std::make_shared<RendererLayer>(smokeTest));
	app->SetMenubarCallback([app]()
	{
		if (ImGui::BeginMenu("File"))
		{
			if (ImGui::MenuItem("Exit"))
			{
				app->Close();
			}
			ImGui::EndMenu();
		}
	});
	return app;
}
