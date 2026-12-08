#include "settings_panel.hpp"
#include "gui_style.hpp"
#include "input/input_manager.hpp"

#include <imgui.h>
#include <misc/cpp/imgui_stdlib.h>
#include <magic_enum/magic_enum.hpp>

void vkShade::SettingsPanel::draw_input_section()
{
    if (ImGui::CollapsingHeader("Input", ImGuiTreeNodeFlags_DefaultOpen))
    {
        constexpr auto keyCodes = magic_enum::enum_names<KeyCode>();
        std::array<const char*, keyCodes.size() - 1> options;
        for (size_t i = 0; i < keyCodes.size() - 1; i++)
            options[i] = keyCodes[i].data();

        auto toggleEffectsString = m_config.get<std::string>("Input", "ToggleEffects").value_or("");
        KeyCode toggleEffectsEnum = magic_enum::enum_cast<KeyCode>(toggleEffectsString).value_or(DEFAULT_KEY_EFFECTS_TOGGLE);
        int toggleEffectsSelected = static_cast<int>( magic_enum::enum_index(toggleEffectsEnum).value_or(0));
        if (ImGui::Combo("Toggle Effects Key", &toggleEffectsSelected, options.data(), options.size()))
        {
            auto selected = std::string(magic_enum::enum_name<KeyCode>(static_cast<KeyCode>(toggleEffectsSelected)));
            m_config.set("Input", "ToggleEffects", selected);
        }
        ImGui::SetItemTooltip("Key used to toggle effects on and off");

        auto toggleGuiString = m_config.get<std::string>("Input", "ToggleGui").value_or("");
        KeyCode toggleGuiEnum = magic_enum::enum_cast<KeyCode>(toggleGuiString).value_or(DEFAULT_KEY_GUI_TOGGLE);
        int toggleGuiSelected = static_cast<int>( magic_enum::enum_index(toggleGuiEnum).value_or(0));
        if (ImGui::Combo("Toggle GUI Key", &toggleGuiSelected, options.data(), options.size()))
        {
            auto selected = std::string(magic_enum::enum_name<KeyCode>(static_cast<KeyCode>(toggleGuiSelected)));
            m_config.set("Input", "ToggleGui", selected);
        }
        ImGui::SetItemTooltip("Key used to toggle GUI visibility");
    }
}

void vkShade::SettingsPanel::draw_preferences_section()
{
    if (ImGui::CollapsingHeader("Preferences", ImGuiTreeNodeFlags_DefaultOpen))
    {
        bool presetAutosavePreference = m_config.get<bool>("Preferences", "PresetAutosave").value_or(false);
        if (ImGui::Checkbox("Preset Autosave", &presetAutosavePreference))
        {
            m_config.set("Preferences", "PresetAutosave", presetAutosavePreference);
        }
        ImGui::SetItemTooltip("Automatically save the preset when it changes");

        bool useLastPresetPreference = m_config.get<bool>("Preferences", "UseLastPreset").value_or(false);
        if (ImGui::Checkbox("Use Last Preset", &useLastPresetPreference))
        {
            m_config.set("Preferences", "UseLastPreset", useLastPresetPreference);
        }
        ImGui::SetItemTooltip("Automatically load the last used preset on startup");
    }
}

void vkShade::SettingsPanel::draw_reshade_section()
{
    if (ImGui::CollapsingHeader("ReShade", ImGuiTreeNodeFlags_DefaultOpen))
    {
        std::string effectPaths = m_config.get<std::string>("ReShade", "EffectSearchPaths").value_or("");
        if (ImGui::InputText("Effect Search Paths", &effectPaths, ImGuiInputTextFlags_EnterReturnsTrue))
        {
            m_config.set("ReShade", "EffectSearchPaths", effectPaths);
        }
        ImGui::SetItemTooltip("Directories to search for ReShade effect files (comma delimited)");

        std::string texturePaths = m_config.get<std::string>("ReShade", "TextureSearchPaths").value_or("");
        if (ImGui::InputText("Texture Search Paths", &texturePaths, ImGuiInputTextFlags_EnterReturnsTrue))
        {
            m_config.set("ReShade", "TextureSearchPaths", texturePaths);
        }
        ImGui::SetItemTooltip("Directories to search for ReShade texture files (comma delimited)");
    }
}

void vkShade::SettingsPanel::draw_ui_section()
{
    if (ImGui::CollapsingHeader("UI", ImGuiTreeNodeFlags_DefaultOpen))
    {
        uint32_t fontSize = m_config.get<uint32_t>("UI", "FontSize").value_or(UIStyle::DEFAULT_FONT_SIZE);
        uint32_t fontStep = 1;
        if (ImGui::InputScalar("Font Size", ImGuiDataType_U32, &fontSize, &fontStep, &fontStep,
            nullptr, ImGuiInputTextFlags_EnterReturnsTrue))
        {
            m_config.set("UI", "FontSize", fontSize);
        }
        ImGui::SetItemTooltip("Font size used by the GUI");
    }
}

void vkShade::SettingsPanel::render()
{
    draw_input_section();
    draw_preferences_section();
    draw_reshade_section();
    draw_ui_section();
}
