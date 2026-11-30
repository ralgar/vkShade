#include "about_panel.hpp"

#include <algorithm>

#include <imgui.h>

#include "version.hpp" // cppcheck-suppress missingInclude

void vkShade::AboutPanel::render()
{
    // Move the cursor so that the next line of text is horizontally centered
    auto centerNext = [](const char* text)
    {
        float freeSpace = ImGui::GetContentRegionAvail().x - ImGui::CalcTextSize(text).x;

        // Don't push the text off the left edge if the panel is too narrow
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(freeSpace * 0.5f, 0.0f));
    };

    const char* title       = "vkShade";
    const char* description = "A ReShade-compatible Vulkan post-processing layer.";
    const char* copyright   = "Copyright (c) 2026 Ryan Algar";

    centerNext(title);
    ImGui::Text("%s", title);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    centerNext(description);
    ImGui::TextDisabled("%s", description);

    ImGui::Spacing();

    centerNext(VKSHADE_VERSION);
    ImGui::TextDisabled("%s", VKSHADE_VERSION);

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();

    centerNext(copyright);
    ImGui::TextDisabled("%s", copyright);
}
