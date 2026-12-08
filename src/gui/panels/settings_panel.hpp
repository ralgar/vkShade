#pragma once
#include "panel.hpp"

#include "config/config_manager.hpp"
#include "core/service_locator.hpp"

namespace vkShade
{
    class SettingsPanel : public GuiPanel
    {
    public:
        SettingsPanel () : m_config(vkShade::Locator<ConfigManager>::get().app()) {}

        void render() override;

    private:
        ConfigStore& m_config;

        void draw_input_section();
        void draw_preferences_section();
        void draw_reshade_section();
        void draw_ui_section();
    };
} // namespace vkShade
