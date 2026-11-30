#include "effects_panel.hpp"

#include <imgui.h>
#include <ImGuiFileDialog.h>

#include "config/config_manager.hpp"
#include "core/events/reload_effects.hpp"
#include "core/service_locator.hpp"
#include "hooks/hooks.hpp"
#include "runtime/runtime.hpp"
#include "../gui_helpers.hpp"
#include "../gui_style.hpp"

vkShade::EffectsPanel::EffectsPanel()
    : m_config(vkShade::Locator<ConfigManager>::get().app()),
      m_preset(vkShade::Locator<ConfigManager>::get().preset()),
      m_eventBus(vkShade::Locator<EventBus>::get())
{}

void vkShade::EffectsPanel::render()
{
    render_menu_bar();

    ImVec2 contentSize = ImGui::GetContentRegionAvail();

    float uniformHeight = contentSize.y * 0.55f;
    float effectsHeight = contentSize.y - uniformHeight - ImGui::GetStyle().ItemSpacing.y * 2;

    ImGui::BeginChild("EffectsSection", ImVec2(0, effectsHeight), false);
    render_effect_lists();
    ImGui::EndChild();

    ImGui::Separator();

    ImGui::BeginChild("UniformsSection", ImVec2(0, uniformHeight), false);
    render_uniform_controls();
    ImGui::EndChild();
}

void vkShade::EffectsPanel::render_effect_lists()
{
    auto& internalCfg = vkShade::Locator<vkShade::ConfigManager>::get().internal();

    // Get actually-loaded effects from internal config
    std::vector<std::string> loadedEffects;
    auto loadedEffectsOpt = internalCfg.get<std::vector<std::string>>("__INTERNAL__", "LoadedEffects");
    loadedEffects = loadedEffectsOpt.value_or(std::vector<std::string>{});

    // Get configured/requested effects (what the user wants active)
    std::vector<std::string> activeEffects;
    auto activeEffectsOpt = m_preset.get<std::vector<std::string>>("", "Effects");
    activeEffects = activeEffectsOpt.value_or(std::vector<std::string>{});

    // Build a set of loaded effect names for fast lookup
    std::unordered_set<std::string> loadedSet(loadedEffects.begin(), loadedEffects.end());

    // Scan directory for all effects
    auto effectPaths = m_config.get<std::vector<std::string>>("ReShade", "EffectSearchPaths");
    std::vector<std::string> allEffects;

    namespace fs = std::filesystem;
    for (auto& path : effectPaths.value_or(std::vector<std::string>{}))
    {
        if (fs::exists(path) && fs::is_directory(path))
        {
            for (const auto& entry : fs::directory_iterator(path))
            {
                if (entry.is_regular_file() && entry.path().filename().string().ends_with(".fx"))
                {
                    allEffects.push_back(entry.path().filename().string());
                }
            }
        }
    }
    std::sort(allEffects.begin(), allEffects.end());

    // Filter out active ones to get available
    std::vector<std::string> availableEffects;
    for (const auto& effect : allEffects)
    {
        if (std::find(activeEffects.begin(), activeEffects.end(), effect) == activeEffects.end())
        {
            availableEffects.push_back(effect);
        }
    }

    // Draw the widget
    // We use a table to keep the layout aligned
    if (ImGui::BeginTable("EffectsLayout", 3, ImGuiTableFlags_SizingStretchSame))
    {
        ImGui::TableSetupColumn("Available", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableSetupColumn("Actions", ImGuiTableColumnFlags_WidthFixed, 60.0f);
        ImGui::TableSetupColumn("Active", ImGuiTableColumnFlags_WidthStretch);

        // Row 0: Header
        {
            ImGui::TableNextRow();

            ImGui::TableSetColumnIndex(0);

            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("Available Effects");

            // Nothing in column 1

            ImGui::TableSetColumnIndex(2);

            ImGui::AlignTextToFramePadding();
            ImGui::TextDisabled("Active Effects");

            ImGui::SameLine();

            const float buttonWidth = ImGui::CalcTextSize("Reload").x + ImGui::GetStyle().FramePadding.x * 2.0f;
            const float checkboxWidth = ImGui::GetFrameHeight();
            const float groupWidth = checkboxWidth + ImGui::GetStyle().ItemSpacing.x + buttonWidth;

            // Right-align the group, but never overlap the "Active Effects" text.
            const float offset = ImGui::GetContentRegionAvail().x - groupWidth;
            if (offset > 0.0f)
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset);

            bool effectsEnabled = internalCfg.get<bool>("__INTERNAL__", "EffectsEnabled").value_or(true);
            if (ImGui::Checkbox("##EffectsEnabled", &effectsEnabled))
                internalCfg.set("__INTERNAL__", "EffectsEnabled", effectsEnabled);

            ImGui::SetItemTooltip("Toggle effects");

            ImGui::SameLine();

            if (ImGui::Button("Reload"))
            {
                Events::ReloadEffects event {};
                m_eventBus.enqueue(event);
            }
        }

        // Row 1: Effect Lists
        {
            ImGui::TableNextRow();

            // We subtract the button height from the listbox Y, to reserve space for row 2 buttons.
            float buttonHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().FramePadding.y * 2.0f
                + ImGui::GetStyle().CellPadding.y * 2.0f;

            // Available Effects Cell
            ImGui::TableSetColumnIndex(0);
            {
                if (render_effect_listbox("##AvailableEffects", availableEffects, m_selectedAvailable,
                                          ImVec2(-FLT_MIN, ImGui::GetContentRegionAvail().y - buttonHeight)))
                {
                    m_selectedActive = -1;  // When we select in this listbox, deselect in the other.
                    m_selectedActiveByName.clear();
                }
            }

            // Center Buttons Cell
            ImGui::TableSetColumnIndex(1);
            {
                // Add vertical centering
                float buttonRegionHeight = UIStyle::BUTTON_HEIGHT * 2 + UIStyle::ITEM_SPACING_Y;
                float verticalOffset = (ImGui::GetContentRegionAvail().y - buttonRegionHeight) * 0.5f;
                if (verticalOffset > 0) {
                    ImGui::Dummy(ImVec2(0, verticalOffset));
                }

                bool canActivate = m_selectedAvailable >= 0 &&
                                   m_selectedAvailable < (int32_t)availableEffects.size();

                ImVec2 btnSize(-FLT_MIN, UIStyle::BUTTON_HEIGHT);

                if (UI::Button(">>##Activate", btnSize, canActivate, "Activate selected effect"))
                {
                    std::string effect = availableEffects[m_selectedAvailable];
                    // Add to active list
                    activeEffects.push_back(effect);
                    m_preset.set("", "Effects", activeEffects);
                    m_selectedActive = activeEffects.size() - 1;
                    m_selectedAvailable = -1;
                    m_selectedActiveByName = effect;
                }

                bool canDeactivate = m_selectedActive >= 0 &&
                                     m_selectedActive < (int32_t)activeEffects.size();

                if (UI::Button("<<##Deactivate", btnSize, canDeactivate, "Deactivate selected effect"))
                {
                    // Remove from active list
                    activeEffects.erase(activeEffects.begin() + m_selectedActive);
                    m_preset.set("", "Effects", activeEffects);
                    m_selectedActive = -1;
                    m_selectedActiveByName.clear();
                }
            }

            // Active Effects column
            ImGui::TableSetColumnIndex(2);
            {
                std::unordered_set<std::string> flaggedEffects;
                for (const auto& effect : activeEffects)
                    if (!loadedSet.count(effect))
                        flaggedEffects.insert(effect);

                if (render_effect_listbox("##ActiveEffects", activeEffects, m_selectedActive,
                                          ImVec2(-FLT_MIN, ImGui::GetContentRegionAvail().y - buttonHeight), flaggedEffects))
                {
                    m_selectedAvailable = -1;   // When we select in this listbox, deselect in the other.

                    if (m_selectedActive >= 0 &&
                        m_selectedActive < static_cast<int32_t>(activeEffects.size()))
                    {
                        m_selectedActiveByName = activeEffects[m_selectedActive];
                    }
                    else
                    {
                        m_selectedActiveByName.clear();
                    }
                }
            }
        }

        // Row 2: Footer
        {
            ImGui::TableNextRow();

            // Nothing in column 0

            // Nothing in column 1

            // Move Up/Down buttons, centered under the active list
            ImGui::TableSetColumnIndex(2);

            ImGui::Spacing();
            bool canMoveUp   = m_selectedActive > 0;
            bool canMoveDown = m_selectedActive >= 0 &&
                               m_selectedActive < (int32_t)activeEffects.size() - 1;

            // Size both buttons to fit the longer label ("Move Down")
            float textWidthUp   = ImGui::CalcTextSize("Move Up").x;
            float textWidthDown = ImGui::CalcTextSize("Move Down").x;
            float btnWidth      = std::max(textWidthUp, textWidthDown) + ImGui::GetStyle().FramePadding.x * 2.0f;

            float totalWidth = btnWidth * 2 + ImGui::GetStyle().ItemSpacing.x;
            float indent     = (ImGui::GetContentRegionAvail().x - totalWidth) * 0.5f;
            if (indent > 0) ImGui::SetCursorPosX(ImGui::GetCursorPosX() + indent);

            if (UI::Button("Move Up", ImVec2(btnWidth, 0), canMoveUp))
            {
                std::swap(activeEffects[m_selectedActive], activeEffects[m_selectedActive - 1]);
                m_preset.set("", "Effects", activeEffects);
                m_selectedActive--;
            }

            ImGui::SameLine();

            if (UI::Button("Move Down", ImVec2(btnWidth, 0), canMoveDown))
            {
                std::swap(activeEffects[m_selectedActive], activeEffects[m_selectedActive + 1]);
                m_preset.set("", "Effects", activeEffects);
                m_selectedActive++;
            }

            ImGui::EndTable();
        }
    }
}

bool vkShade::EffectsPanel::render_effect_listbox(const char* label,
                                                const std::vector<std::string>& effects,
                                                int32_t& selected,
                                                const ImVec2& size,
                                                const std::unordered_set<std::string>& flaggedEffects)
{
    bool changed = false;

    if (ImGui::BeginListBox(label, size))
    {
        for (int32_t i = 0; i < (int32_t)effects.size(); i++)
        {
            const bool isSelected = (selected == i);
            const bool isFlagged = flaggedEffects.count(effects[i]);

            // Grey out items that are flagged
            if (isFlagged)
                ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));

            // Prepend (!) to the display label if flagged
            std::string displayLabel = isFlagged ? "(!) " + effects[i] : effects[i];

            if (ImGui::Selectable(displayLabel.c_str(), isSelected))
            {
                selected = i;
                changed = true;
            }

            if (isFlagged)
                ImGui::PopStyleColor();

            // Set the initial focus when opening the combo (scrolling + keyboard navigation)
            if (isSelected)
                ImGui::SetItemDefaultFocus();

            if (ImGui::IsItemHovered())
            {
                if (isFlagged)
                    ImGui::SetTooltip("This effect failed to load or is not currently active");

                if (ImGui::IsMouseDoubleClicked(0))
                {
                    // TODO: Could trigger activation/deactivation here
                }
            }
        }

        ImGui::EndListBox();
    }

    return changed;
}

void vkShade::EffectsPanel::render_menu_bar()
{
    // Override custom padding and use the default (much less) for menus
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(8.0f, 8.0f));

    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("New"))
            {
                m_preset.clear();
            }

            if (ImGui::MenuItem("Open"))
            {
                IGFD::FileDialogConfig config;
                config.path = ".";
                config.flags = ImGuiFileDialogFlags_Modal;
                config.countSelectionMax = 1;
                ImGuiFileDialog::Instance()->OpenDialog(
                    "OpenPreset", "Open Preset", "Preset Files (*.ini){.ini}", config);
            }

            ImGui::Separator();

            if (ImGui::MenuItem("Save", nullptr, nullptr, m_preset.has_file()))
            {
                m_preset.save();
            }

            if (ImGui::MenuItem("Save As", nullptr, nullptr, true))
            {
                IGFD::FileDialogConfig config;
                config.path = ".";
                config.flags = ImGuiFileDialogFlags_Modal | ImGuiFileDialogFlags_ConfirmOverwrite;
                config.countSelectionMax = 1;
                ImGuiFileDialog::Instance()->OpenDialog(
                    "SavePreset", "Save Preset", "Preset Files (*.ini){.ini}", config);
            }

            ImGui::EndMenu();
        }

        ImGui::EndMenuBar();
    }

    // Draw the file dialogs and define their handlers
    if (ImGuiFileDialog::Instance()->Display("OpenPreset", ImGuiWindowFlags_NoCollapse, ImVec2(600, 400)))
    {
        if (ImGuiFileDialog::Instance()->IsOk())
        {
            std::string filePath = ImGuiFileDialog::Instance()->GetFilePathName();
            m_preset.load(filePath);

            // Save last preset location
            m_config.set("Preferences", "LastPresetPath", filePath);
            m_config.save();
        }

        ImGuiFileDialog::Instance()->Close();
    }

    if (ImGuiFileDialog::Instance()->Display("SavePreset", ImGuiWindowFlags_NoCollapse, ImVec2(600, 400)))
    {
        if (ImGuiFileDialog::Instance()->IsOk())
        {
            std::string filePath = ImGuiFileDialog::Instance()->GetFilePathName();
            m_preset.save(filePath);

            // Save last preset location
            m_config.set("Preferences", "LastPresetPath", filePath);
            m_config.save();
        }

        ImGuiFileDialog::Instance()->Close();
    }

    ImGui::PopStyleVar();  // WindowPadding
}

void vkShade::EffectsPanel::render_uniform_controls()
{
    // FIXME: This is awful but we're already doing it elsewhere and it works for now
    Runtime& runtime = g_runtimes.begin()->second;

    const ReshadeEffect* effect = runtime.get_effect(m_selectedActiveByName);
    if (!effect)
    {
        const char* text = "No active effect selected";

        float availHeight = ImGui::GetContentRegionAvail().y;
        float textHeight = ImGui::CalcTextSize(text).y;
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + (availHeight - textHeight) * 0.5f);

        float textWidth = ImGui::CalcTextSize(text).x;
        ImGui::SetCursorPosX((ImGui::GetContentRegionAvail().x - textWidth) * 0.5f + ImGui::GetCursorPosX());

        ImGui::TextDisabled("%s", text);

        return;
    }

    // Reset Button (All Uniforms)
    if (ImGui::Button("Reset All to Default", ImVec2(-FLT_MIN, 0.0f)))
    {
        for (const auto& uniform : effect->uniforms())
        {
            if (uniform.noReset)
                continue;

            Uniform::dispatch_type(uniform.baseType, uniform.components,
                [&]<typename T>(std::type_identity<T>)
            {
                T value {};

                if constexpr (UniformTraits<T>::components == 1)
                {
                    value = std::get<typename UniformTraits<T>::Scalar>(
                        uniform.defaultValues[0].value());
                }
                else
                {
                    for (uint32_t i = 0; i < UniformTraits<T>::components; i++)
                    {
                        value[i] = std::get<typename UniformTraits<T>::Scalar>(
                            uniform.defaultValues[i].value());
                    }
                }

                m_preset.set(m_selectedActiveByName, uniform.name, value);
            });
        }
    }

    // Size label column according to the longest label string, clamped.
    float labelWidth = 0.0f;
    for (const auto& uniform : effect->uniforms())
        labelWidth = std::max(labelWidth, ImGui::CalcTextSize(uniform.uiLabel.c_str()).x);

    labelWidth += ImGui::GetStyle().CellPadding.x * 2.0f;

    // Cap at 40% of the available width instead of a fixed pixel value, so the
    // column scales with window size and font scale.
    const float maxLabelWidth = std::max(100.0f, ImGui::GetContentRegionAvail().x * 0.4f);
    labelWidth = std::clamp(labelWidth, 100.0f, maxLabelWidth);

    const float resetWidth = ImGui::CalcTextSize("Reset").x + ImGui::GetStyle().FramePadding.x * 2.0f;

    std::string_view currentCategory;
    bool categoryVisible = true;
    bool tableOpen = false;
    bool tableIndented = false;
    bool firstUniform = true;
    for (const auto& uniform : effect->uniforms())
    {
        if (uniform.hidden)
            continue;

        if (firstUniform || uniform.uiCategory != currentCategory)
        {
            firstUniform = false;

            if (tableOpen)
            {
                ImGui::EndTable();

                if (tableIndented)
                {
                    ImGui::Unindent();
                    tableIndented = false;
                }

                tableOpen = false;
            }

            if (!currentCategory.empty())
                ImGui::PopID();

            currentCategory = uniform.uiCategory;
            categoryVisible = true;

            if (!currentCategory.empty())
            {
                ImGui::PushID(currentCategory.data());

                if (uniform.uiCategoryToggle)
                    categoryVisible = m_preset.get<bool>(m_selectedActiveByName, uniform.name).value_or(true);

                // Only draw the header when the category is visible.
                if (categoryVisible)
                {
                    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_None;

                    if (!uniform.uiCategoryClosed)
                        flags |= ImGuiTreeNodeFlags_DefaultOpen;

                    if (!ImGui::CollapsingHeader(currentCategory.data(), flags))
                        continue;

                    ImGui::Indent();
                    tableIndented = true;
                }
            }

            tableOpen = ImGui::BeginTable("Uniforms", 3, ImGuiTableFlags_SizingStretchProp);

            if (tableOpen)
            {
                ImGui::TableSetupColumn("Label", ImGuiTableColumnFlags_WidthFixed, labelWidth);
                ImGui::TableSetupColumn("Value");
                ImGui::TableSetupColumn("Reset", ImGuiTableColumnFlags_WidthFixed, resetWidth);
            }
        }

        if (!tableOpen)
            continue;

        // Skip drawing uniform if the category is not visible, unless
        //  the uniform itself is a category toggle.
        if (!categoryVisible && !uniform.uiCategoryToggle)
            continue;

        ImGui::PushID(uniform.name.c_str());

        ImGui::BeginDisabled(uniform.disabled);

        ImGui::TableNextRow();

        ImGui::TableSetColumnIndex(0);

        for (int32_t i = 0; i < uniform.uiSpacing; i++)
            ImGui::Spacing();

        ImGui::AlignTextToFramePadding();
        ImGui::TextWrapped("%s", uniform.uiLabel.c_str());

        ImGui::TableSetColumnIndex(1);

        for (int32_t i = 0; i < uniform.uiSpacing; i++)
            ImGui::Spacing();

        // Display wrapped uiText above the widget
        if (!uniform.uiText.empty())
            ImGui::TextWrapped("%s", uniform.uiText.c_str());

        bool hasStepControl = (*uniform.uiType == Uniform::UiType::Drag ||
                               *uniform.uiType == Uniform::UiType::Slider) &&
                               uniform.components == 1;

        // Subtract width for step controls, if present.
        float stepControlsWidth = 0.0f;
        if (hasStepControl)
            stepControlsWidth = 2 * ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.x;

        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - stepControlsWidth);

        switch (*uniform.uiType)
        {
            case Uniform::UiType::Input:  render_uniform_input(uniform);  break;
            case Uniform::UiType::Drag:   render_uniform_drag(uniform);   break;
            case Uniform::UiType::Slider: render_uniform_slider(uniform); break;
            case Uniform::UiType::Combo:  render_uniform_combo(uniform);  break;
            case Uniform::UiType::Radio:  render_uniform_radio(uniform);  break;
            case Uniform::UiType::Color:  render_uniform_color(uniform);  break;
            case Uniform::UiType::Button: render_uniform_button(uniform); break;
        }

        // Set the tooltip if we have one
        if (!uniform.uiTooltip.empty())
            ImGui::SetItemTooltip("%s", uniform.uiTooltip.c_str());

        // Draw the step controls if appropriate
        if (hasStepControl)
        {
            ImVec2 spacing = ImGui::GetStyle().ItemSpacing;
            spacing.x /= 2;
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, spacing);

            ImGui::SameLine();
            render_uniform_step_control(uniform);

            ImGui::PopStyleVar();
        }

        ImGui::TableSetColumnIndex(2);

        for (int32_t i = 0; i < uniform.uiSpacing; i++)
            ImGui::Spacing();

        // Reset Button (Individual Uniform)
        if (!uniform.noReset && ImGui::Button("Reset"))
        {
            Uniform::dispatch_type(uniform.baseType, uniform.components,
                [&]<typename T>(std::type_identity<T>)
            {
                T value {};

                if constexpr (UniformTraits<T>::components == 1)
                {
                    value = std::get<typename UniformTraits<T>::Scalar>(
                        uniform.defaultValues[0].value());
                }
                else
                {
                    for (uint32_t i = 0; i < UniformTraits<T>::components; i++)
                    {
                        value[i] = std::get<typename UniformTraits<T>::Scalar>(
                            uniform.defaultValues[i].value());
                    }
                }

                m_preset.set(m_selectedActiveByName, uniform.name, value);
            });
        }

        ImGui::EndDisabled();

        ImGui::PopID();
    }

    if (tableOpen)
    {
        ImGui::EndTable();

        if (tableIndented)
            ImGui::Unindent();
    }

    if (!currentCategory.empty())
        ImGui::PopID();
}

void vkShade::EffectsPanel::render_uniform_button(const Uniform& uniform)
{
    if (uniform.baseType != Uniform::BaseType::Bool || uniform.components != 1)
    {
        ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform type for button");
        return;
    }

    bool pressed = ImGui::Button(uniform.uiLabel.c_str(), ImVec2(-FLT_MIN, 0));

    m_preset.set(m_selectedActiveByName, uniform.name, pressed);
}

void vkShade::EffectsPanel::render_uniform_color(const Uniform& uniform)
{
    if (uniform.baseType != Uniform::BaseType::Float ||
        (uniform.components != 3 && uniform.components != 4))
    {
        ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform type for color");
        return;
    }

    Uniform::dispatch_type(uniform.baseType, uniform.components,
        [&]<typename T>(std::type_identity<T>)
    {
        if constexpr (std::is_same_v<typename UniformTraits<T>::Scalar, float> &&
            (UniformTraits<T>::components == 3 || UniformTraits<T>::components == 4))
        {
            auto value = m_preset.get<T>(m_selectedActiveByName, uniform.name);
            if (!value)
            {
                ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform value");
                return;
            }

            T v = *value;

            ImGuiColorEditFlags flags = ImGuiColorEditFlags_None;

            bool changed = false;
            if constexpr (UniformTraits<T>::components == 3)
                changed = ImGui::ColorEdit3("##value", &v[0], flags);
            else if constexpr (UniformTraits<T>::components == 4)
                changed = ImGui::ColorEdit4("##value", &v[0], flags);

            if (changed)
                m_preset.set(m_selectedActiveByName, uniform.name, v);
        }
    });
}

void vkShade::EffectsPanel::render_uniform_combo(const Uniform& uniform)
{
    if ((uniform.baseType != Uniform::BaseType::Int && uniform.baseType != Uniform::BaseType::Uint) ||
        uniform.components != 1)
    {
        ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform type for combo");
        return;
    }

    if (uniform.uiItems.empty())
        return;  // No items, so we don't draw. This matches ReShade behavior.

    Uniform::dispatch_type(uniform.baseType, uniform.components,
        [&]<typename T>(std::type_identity<T>)
    {
        if constexpr (UniformTraits<T>::components == 1 &&
                     (std::is_same_v<typename UniformTraits<T>::Scalar, int32_t> ||
                      std::is_same_v<typename UniformTraits<T>::Scalar, uint32_t>))
        {
            auto value = m_preset.get<T>(m_selectedActiveByName, uniform.name);
            if (!value)
            {
                ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform value");
                return;
            }

            int current = static_cast<int>(*value);
            if (current < 0 || current >= static_cast<int>(uniform.uiItems.size()))
                current = 0;

            const char* previewLabel = uniform.uiItems[current].c_str();

            if (ImGui::BeginCombo("##value", previewLabel))
            {
                for (int i = 0; i < static_cast<int>(uniform.uiItems.size()); i++)
                {
                    const bool isSelected = (i == current);

                    if (ImGui::Selectable(uniform.uiItems[i].c_str(), isSelected))
                    {
                        T newValue = static_cast<T>(i);
                        m_preset.set(m_selectedActiveByName, uniform.name, newValue);
                    }

                    if (isSelected)
                        ImGui::SetItemDefaultFocus();
                }

                ImGui::EndCombo();
            }
        }
    });
}

void vkShade::EffectsPanel::render_uniform_drag(const Uniform& uniform)
{
    Uniform::dispatch_type(uniform.baseType, uniform.components,
        [&]<typename T>(std::type_identity<T>)
    {
        auto value = m_preset.get<T>(m_selectedActiveByName, uniform.name);
        if (!value)
        {
            ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform value");
            return;
        }

        T v = *value;

        ImGuiDataType dataType;
        Uniform::Scalar min;
        Uniform::Scalar max;
        std::string format;

        switch (uniform.baseType)
        {
            case Uniform::BaseType::Float:
                dataType = ImGuiDataType_Float;
                min = get_ui_value(uniform.uiMin, 0.0f);
                max = get_ui_value(uniform.uiMax, 1.0f);
                format = "%.3f" + uniform.uiUnits;
                break;

            case Uniform::BaseType::Int:
                dataType = ImGuiDataType_S32;
                min = get_ui_value(uniform.uiMin, int32_t{0});
                max = get_ui_value(uniform.uiMax, int32_t{100});
                format = "%d" + uniform.uiUnits;
                break;

            case Uniform::BaseType::Uint:
                dataType = ImGuiDataType_U32;
                min = get_ui_value(uniform.uiMin, uint32_t{0});
                max = get_ui_value(uniform.uiMax, uint32_t{100});
                format = "%u" + uniform.uiUnits;
                break;

            default:
                ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform type for slider");
                return;
        }

        float speed = get_ui_value(uniform.uiStep, 0.0f);
        if (ImGui::DragScalarN("##value", dataType, &v, uniform.components, speed, &min, &max, format.c_str()))
            m_preset.set(m_selectedActiveByName, uniform.name, v);
    });
}

void vkShade::EffectsPanel::render_uniform_input(const Uniform& uniform)
{
    if (uniform.baseType == Uniform::BaseType::Bool && uniform.components == 1)
    {
        auto value = m_preset.get<bool>(m_selectedActiveByName, uniform.name);
        if (!value)
        {
            ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform value");
            return;
        }

        bool v = *value;
        if (ImGui::Checkbox("##value", &v))
            m_preset.set(m_selectedActiveByName, uniform.name, v);

        return;
    }

    Uniform::dispatch_type(uniform.baseType, uniform.components,
        [&]<typename T>(std::type_identity<T>)
    {
        auto value = m_preset.get<T>(m_selectedActiveByName, uniform.name);
        if (!value)
        {
            ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform value");
            return;
        }

        T v = *value;

        ImGuiDataType dataType;
        std::string format;

        switch (uniform.baseType)
        {
            case Uniform::BaseType::Float:
                dataType = ImGuiDataType_Float;
                format = "%.3f" + uniform.uiUnits;
                break;

            case Uniform::BaseType::Int:
                dataType = ImGuiDataType_S32;
                format = "%d" + uniform.uiUnits;
                break;

            case Uniform::BaseType::Uint:
                dataType = ImGuiDataType_U32;
                format = "%u" + uniform.uiUnits;
                break;

            default:
                ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform type for input");
                return;
        }

        ImGuiInputTextFlags flags = ImGuiInputTextFlags_EnterReturnsTrue;

        if (ImGui::InputScalarN("##value", dataType, &v, uniform.components, nullptr, nullptr, format.c_str(), flags))
        {
            using Scalar = typename UniformTraits<T>::Scalar;

            // Clamp to min/max if the shader specified them.
            Scalar min = get_ui_value(uniform.uiMin, std::numeric_limits<Scalar>::lowest());
            Scalar max = get_ui_value(uniform.uiMax, std::numeric_limits<Scalar>::max());

            if constexpr (UniformTraits<T>::components == 1)
            {
                if (uniform.uiMin)
                    v = std::max(v, min);
                if (uniform.uiMax)
                    v = std::min(v, max);
            }
            else
            {
                for (uint32_t i = 0; i < UniformTraits<T>::components; i++)
                {
                    if (uniform.uiMin)
                        v[i] = std::max(v[i], min);
                    if (uniform.uiMax)
                        v[i] = std::min(v[i], max);
                }
            }

            m_preset.set(m_selectedActiveByName, uniform.name, v);
        }
    });
}

void vkShade::EffectsPanel::render_uniform_radio(const Uniform& uniform)
{
    if ((uniform.baseType != Uniform::BaseType::Bool &&
        uniform.baseType != Uniform::BaseType::Int &&
        uniform.baseType != Uniform::BaseType::Uint) ||
        uniform.components != 1)
    {
        ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform type for radio");
        return;
    }

    // Bool radios default to a plain True/False pair when no items are given.
    static const std::vector<std::string> defaultBoolItems = { "False", "True" };
    const std::vector<std::string>& items =
        (uniform.baseType == Uniform::BaseType::Bool && uniform.uiItems.empty())
            ? defaultBoolItems
            : uniform.uiItems;

    if (items.empty())
        return;  // No items, so we don't draw. This matches ReShade behavior.

    Uniform::dispatch_type(uniform.baseType, uniform.components,
        [&]<typename T>(std::type_identity<T>)
    {
        if constexpr (UniformTraits<T>::components == 1 &&
                     (std::is_same_v<typename UniformTraits<T>::Scalar, bool> ||
                      std::is_same_v<typename UniformTraits<T>::Scalar, int32_t> ||
                      std::is_same_v<typename UniformTraits<T>::Scalar, uint32_t>))
        {
            auto value = m_preset.get<T>(m_selectedActiveByName, uniform.name);
            if (!value)
            {
                ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform value");
                return;
            }

            int current = static_cast<int>(*value);

            for (int i = 0; i < static_cast<int>(items.size()); i++)
            {
                ImGui::PushID(i);

                if (ImGui::RadioButton(items[i].c_str(), current == i))
                {
                    T newValue = static_cast<T>(i);
                    m_preset.set(m_selectedActiveByName, uniform.name, newValue);
                }

                ImGui::PopID();

                if (i < static_cast<int>(items.size()) - 1)
                    ImGui::SameLine();
            }
        }
    });
}

void vkShade::EffectsPanel::render_uniform_slider(const Uniform& uniform)
{
    Uniform::dispatch_type(uniform.baseType, uniform.components,
        [&]<typename T>(std::type_identity<T>)
    {
        auto value = m_preset.get<T>(m_selectedActiveByName, uniform.name);
        if (!value)
        {
            ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform value");
            return;
        }

        T v = *value;

        ImGuiDataType dataType;
        Uniform::Scalar min;
        Uniform::Scalar max;
        std::string format;

        switch (uniform.baseType)
        {
            case Uniform::BaseType::Float:
                dataType = ImGuiDataType_Float;
                min = get_ui_value(uniform.uiMin, 0.0f);
                max = get_ui_value(uniform.uiMax, 1.0f);
                format = "%.3f" + uniform.uiUnits;
                break;

            case Uniform::BaseType::Int:
                dataType = ImGuiDataType_S32;
                min = get_ui_value(uniform.uiMin, int32_t{0});
                max = get_ui_value(uniform.uiMax, int32_t{100});
                format = "%d" + uniform.uiUnits;
                break;

            case Uniform::BaseType::Uint:
                dataType = ImGuiDataType_U32;
                min = get_ui_value(uniform.uiMin, uint32_t{0});
                max = get_ui_value(uniform.uiMax, uint32_t{100});
                format = "%u" + uniform.uiUnits;
                break;

            default:
                ImGui::TextColored(UIStyle::Palette::RED, "Invalid uniform type for slider");
                return;
        }

        if (ImGui::SliderScalarN("##value", dataType, &v, uniform.components, &min, &max, format.c_str()))
            m_preset.set(m_selectedActiveByName, uniform.name, v);
    });
}

void vkShade::EffectsPanel::render_uniform_step_control(const Uniform& uniform)
{
    ImGui::BeginGroup();

    float frameHeight = ImGui::GetFrameHeight();

    if (ImGui::Button("-", ImVec2(frameHeight, frameHeight)))
        step_component(uniform, -1);

    ImGui::SameLine();

    if (ImGui::Button("+", ImVec2(frameHeight, frameHeight)))
        step_component(uniform, 1);

    ImGui::EndGroup();
}

void vkShade::EffectsPanel::step_component(const Uniform& uniform, int32_t direction)
{
    Uniform::dispatch_type(uniform.baseType, uniform.components, [&]<typename T>(std::type_identity<T>)
    {
        using Scalar = typename UniformTraits<T>::Scalar;

        if constexpr (UniformTraits<T>::components == 1 && (std::is_same_v<Scalar, float> ||
            std::is_same_v<Scalar, int32_t> || std::is_same_v<Scalar, uint32_t>))
        {
            auto value = m_preset.get<T>(m_selectedActiveByName, uniform.name);

            if (!value)
                return;

            Scalar& v = *value;

            const Scalar step = get_ui_value(uniform.uiStep, Scalar{1});
            v += step * direction;

            // Clamp between min and max
            if (uniform.uiMin)
                v = std::max(v, get_ui_value(uniform.uiMin, std::numeric_limits<Scalar>::lowest()));
            if (uniform.uiMax)
                v = std::min(v, get_ui_value(uniform.uiMax, std::numeric_limits<Scalar>::max()));

            m_preset.set(m_selectedActiveByName, uniform.name, *value);
        }
    });
}
