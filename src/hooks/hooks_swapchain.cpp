#include "gui/gui_manager.hpp"
#include "runtime/runtime.hpp"
#include "hooks.hpp"

#include <chrono>
#include <imgui.h>
#include <imgui_impl_vulkan.h>
#include <vulkan/vulkan_core.h>

#include "config/config_manager.hpp"
#include "core/event_bus.hpp"
#include "core/logger.hpp"
#include "core/service_locator.hpp"
#include "input/input_manager.hpp"

std::unordered_map<VkSwapchainKHR, vkShade::Runtime> g_runtimes;
std::mutex g_runtimeMutex;

VK_LAYER_EXPORT VkResult VKAPI_CALL vkShade_CreateSwapchainKHR(VkDevice                        device,
                                                               const VkSwapchainCreateInfoKHR* pCreateInfo,
                                                               const VkAllocationCallbacks*    pAllocator,
                                                               VkSwapchainKHR*                 pSwapchain)
{
    vkShade::Logger::trace("Intercepted VkCreateSwapchainKHR");

    auto& thisDevice = g_vulkanDevices[dispatch_key_from_handle(device)];

    // Add TRANSFER_SRC and TRANSFER_DST usages since we need to blit the image
    VkSwapchainCreateInfoKHR modifiedCreateInfo = *pCreateInfo;
    modifiedCreateInfo.imageUsage |= VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;

    // Call through to create the actual swapchain
    VkResult result = thisDevice.dispatch.CreateSwapchainKHR(device, &modifiedCreateInfo, pAllocator, pSwapchain);
    if (result != VK_SUCCESS)
        return result;

    // Create and store swapchain object
    {
        std::lock_guard<std::mutex> lock(g_runtimeMutex);
        g_runtimes.try_emplace(*pSwapchain, thisDevice, *pSwapchain, *pCreateInfo);
    }

    vkShade::Logger::debug("Swapchain created");
    return VK_SUCCESS;
}

VK_LAYER_EXPORT void VKAPI_CALL vkShade_DestroySwapchainKHR(VkDevice                     device,
                                                            VkSwapchainKHR               swapchain,
                                                            const VkAllocationCallbacks* pAllocator)
{
    vkShade::Logger::trace("Intercepted VkDestroySwapchainKHR");

    // Clean up our bookkeeping data
    {
        std::lock_guard<std::mutex> lock(g_runtimeMutex);
        g_runtimes.erase(swapchain);
    }

    // Call through
    auto& thisDevice = g_vulkanDevices[dispatch_key_from_handle(device)];
    thisDevice.dispatch.DestroySwapchainKHR(device, swapchain, pAllocator);

    vkShade::Logger::debug("Swapchain destroyed");
}

VK_LAYER_EXPORT VkResult VKAPI_CALL vkShade_QueuePresentKHR(VkQueue queue, const VkPresentInfoKHR* pPresentInfo)
{
    // Track delta time for ImGui
    using Clock = std::chrono::steady_clock;
    static auto lastTime = Clock::now();
    auto currentTime = Clock::now();

    // Minimum of 1 microsecond or ImGui assertion will fail after the first frame
    float deltaTime = std::max(std::chrono::duration<float>(currentTime - lastTime).count(), 1e-6f);
    lastTime = currentTime;

    // Get device
    auto& thisDevice = g_vulkanDevices[dispatch_key_from_handle(queue)];

    // Get swapchain data
    auto it = g_runtimes.find(pPresentInfo->pSwapchains[0]);
    if (it == g_runtimes.end())
    {
        vkShade::Logger::error("Swapchain not found in present");
        return thisDevice.dispatch.QueuePresentKHR(queue, pPresentInfo);
    }

    auto& runtime = it->second;

    // Create the GUI Manager if it doesn't exist yet
    if (!vkShade::Locator<vkShade::GuiManager>::has())
        vkShade::Locator<vkShade::GuiManager>::emplace(thisDevice, runtime.format());

    // Get manager handles
    auto& configManager = vkShade::Locator<vkShade::ConfigManager>::get();
    auto& input = vkShade::Locator<vkShade::InputManager>::get();
    auto& gui = vkShade::Locator<vkShade::GuiManager>::get();
    auto& eventBus = vkShade::Locator<vkShade::EventBus>::get();

    // Update managers
    configManager.update();
    eventBus.update();
    input.update();
    gui.update(deltaTime, it->second.extent());

    // Update input actions
    if (input.is_action_just_pressed("ToggleGui"))
        gui.visible(!gui.visible());

    auto& internalCfg = vkShade::Locator<vkShade::ConfigManager>::get().internal();
    const bool effectsEnabled = internalCfg.get<bool>("__INTERNAL__", "EffectsEnabled").value_or(true);
    if (input.is_action_just_pressed("ToggleEffects"))
        internalCfg.set<bool>("__INTERNAL__", "EffectsEnabled", !effectsEnabled);

    // The first submission waits on the application's semaphores. Present then waits on ours instead.
    std::span<const VkSemaphore> appSemaphores(pPresentInfo->pWaitSemaphores, pPresentInfo->waitSemaphoreCount);
    std::vector<VkSemaphore> presentSemaphores;

    // For each swapchain being presented
    for (uint32_t i = 0; i < pPresentInfo->swapchainCount; i++)
    {
        VkSwapchainKHR swapchain = pPresentInfo->pSwapchains[i];
        uint32_t imageIndex = pPresentInfo->pImageIndices[i];

        auto it = g_runtimes.find(swapchain);
        if (it == g_runtimes.end())
        {
            // We can't return early here, as earlier submissions may have consumed the semaphores.
            vkShade::Logger::error("Swapchain not found in present");
            continue;
        }

        // Render runtime
        presentSemaphores.push_back(it->second.render(imageIndex, appSemaphores));
        appSemaphores = {};  // Only the first submission can wait on these.
    }

    // Swap the application's semaphores with our own.
    VkPresentInfoKHR modifiedPresentInfo = *pPresentInfo;
    modifiedPresentInfo.waitSemaphoreCount = static_cast<uint32_t>(presentSemaphores.size());
    modifiedPresentInfo.pWaitSemaphores = presentSemaphores.data();

    // Call down the chain to present
    return thisDevice.dispatch.QueuePresentKHR(queue, &modifiedPresentInfo);
}
