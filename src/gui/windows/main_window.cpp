#include "main_window.hpp"


#include <imgui.h>
#include <ImGuiFileDialog.h>

#include "config/config_manager.hpp"
#include "core/service_locator.hpp"

vkShade::MainWindow::MainWindow()
    :   m_preset(vkShade::Locator<ConfigManager>::get().preset()),
        m_config(vkShade::Locator<ConfigManager>::get().app())
{}

void vkShade::MainWindow::render()
{
    // Set initial/default size and position
    ImVec2 size = ImGui::GetMainViewport()->Size;
    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(size.x * 0.5, size.y * 0.6), ImGuiCond_FirstUseEver);

    if (ImGui::Begin("vkShade", &m_visible, ImGuiWindowFlags_MenuBar))
    {
        render_menu_bar();

        if (ImGui::BeginTabBar("MainTabs"))
        {
            if (ImGui::BeginTabItem("Effects###effects"))
            {
                m_effectsPanel.render();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Logs###logs"))
            {
                m_logPanel.render();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("About###about"))
            {
                m_aboutPanel.render();
                ImGui::EndTabItem();
            }

            ImGui::EndTabBar();
        }
    }

    ImGui::End();
}
