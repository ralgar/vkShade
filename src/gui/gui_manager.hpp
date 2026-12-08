#pragma once

#include <vulkan/vulkan_core.h>

#include "hooks/hooks.hpp"
#include "panels/about_panel.hpp"
#include "panels/effects_panel.hpp"
#include "panels/log_panel.hpp"
#include "panels/settings_panel.hpp"

namespace vkShade
{
    struct KeyboardEvent;
    struct MouseButtonEvent;
    struct MouseMotionEvent;
    struct MouseWheelEvent;
    struct TextInputEvent;

    class GuiManager
    {
    public:
        GuiManager(VulkanDevice deviceContext, VkFormat swapchainFormat);
        ~GuiManager();

        // FIXME: These are useless indirection
        bool visible() const { return m_visible; }
        void visible(bool value) { m_visible = value; }

        void update(float deltaTime, VkExtent2D swapchainExtent);

    private:
        VkDevice m_device;
        VkDescriptorPool m_descriptorPool;

        bool m_dockspaceInitialized {false};

        bool m_visible {false};

        EffectsPanel  m_effectsPanel;
        LogPanel      m_logPanel;
        SettingsPanel m_settingsPanel;
        AboutPanel    m_aboutPanel;

        void draw();
        void draw_cursor();

        // Input event callbacks
        void on_keyboard_event(const KeyboardEvent& event);
        void on_mouse_button_event(const MouseButtonEvent& event);
        void on_mouse_motion_event(const MouseMotionEvent& event);
        void on_mouse_wheel_event(const MouseWheelEvent& event);
        void on_text_input_event(const TextInputEvent& event);

        // Config callbacks
        void on_font_size_changed(const std::string& key, uint32_t value);

        void rebuild_fonts(const uint32_t size);
        void setup_dockspace();
    };
} // namespace vkShade
