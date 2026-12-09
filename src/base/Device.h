#pragma once

#include "Window.h"

// std lib headers
#include <vector>
#include <mutex>
#include <unordered_map>
#include <thread>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vulkan/vulkan_core.h>
#include <memory>
#include <utility>

// Im Gui
#include "imgui_impl_vulkan.h"
#include <array>


class Buffer;

struct SwapChainSupportDetails {
    VkSurfaceCapabilitiesKHR capabilities;
    std::vector<VkSurfaceFormatKHR> formats;
    std::vector<VkPresentModeKHR> presentModes;
};

struct QueueFamilyIndices {
    uint32_t graphicsFamily;
    uint32_t presentFamily;
    uint32_t transferFamily;
    bool transferFamilyHasValue = false;
    bool graphicsFamilyHasValue = false;
    bool presentFamilyHasValue = false;
    bool isComplete() const { return graphicsFamilyHasValue && presentFamilyHasValue && transferFamilyHasValue; }
};

struct UploadBatch {
    VkCommandBuffer transferCmd;
    VkCommandBuffer graphicCmd;
    VkSemaphore transferComplete;
    VkFence fence;

    std::vector<std::pair<VkBuffer, VkDeviceMemory>> stagingBuffer;
    std::vector<std::unique_ptr<Buffer>> stagingObjects;


    bool hasWork = false;
};

static void check_vk_result(VkResult err)
{
    if (err == 0)
        return;
    fprintf(stderr, "[vulkan] Error: VkResult = %d\n", err);
    if (err < 0)
        abort();
}

class Device {

public:
#ifdef NDEBUG
    const bool enableValidationLayers = false;
#else
    const bool enableValidationLayers = true;
#endif

    Device(Window& window);
    ~Device();

    // Not copyable or movable
    Device(const Device&) = delete;
    Device& operator=(const Device&) = delete;

    Device(Device&&) = delete;
    Device& operator=(Device&&) = delete;
    
    VkCommandPool getThreadCommandPool();

    VkDevice device() const { return device_; }
    VkSurfaceKHR surface() const { return surface_; }
    VkQueue graphicsQueue() const { return graphicsQueue_; }
    VkQueue presentQueue() const { return presentQueue_; }

    VkPhysicalDevice getPhysicalDevice() const { return physicalDevice; }
    SwapChainSupportDetails getSwapChainSupport() { return querySwapChainSupport(physicalDevice); }
    uint32_t findMemoryType(uint32_t typeFilter, VkMemoryPropertyFlags properties) const;
    VkSampleCountFlagBits getMaxUsableSampleCount(VkPhysicalDeviceProperties properties);
    QueueFamilyIndices findPhysicalQueueFamilies() { return findQueueFamilies(physicalDevice); }
    VkFormat findSupportedFormat(const std::vector<VkFormat>& candidates, VkImageTiling tiling, VkFormatFeatureFlags features) const;
    void getPhysicalFeatures(VkPhysicalDeviceFeatures* pFeatures) const { vkGetPhysicalDeviceFeatures(physicalDevice, pFeatures); }
    bool isFormatSupported(const VkFormat candidate) const;

    void submitToTransferQueue(VkSubmitInfo& submitInfo, VkFence fence);
    void submitToGraphicQueue(VkSubmitInfo& submitInfo, VkFence fence);
    VkResult present(const VkPresentInfoKHR* presentInfo);
	VkResult submitAndPresent(VkSubmitInfo& submitInfo, VkFence fence, const VkPresentInfoKHR* presentInfo);
    VkResult waitQueueIdle(VkQueue queue) { return vkQueueWaitIdle(queue); }

    std::mutex& getTransferMutex() { return queueMutex; }
    std::mutex& getGraphicMutex()  { return queueMutex;  }

    ImGui_ImplVulkan_InitInfo getImGuiInitInfo();

    // Buffer Helper Functions
    void createBuffer(
        VkDeviceSize size,
        VkBufferUsageFlags usage,
        VkMemoryPropertyFlags properties,
        VkBuffer& buffer,
        VkDeviceMemory& bufferMemory) const;

    VkCommandBuffer beginSingleTimeCommands();
    void endSingleTimeCommands(VkCommandBuffer commandBuffer);

    VkCommandBuffer beginSingleTimeTransferCommands() const;
    void endSingleTimeTransferCommands(VkCommandBuffer commandBuffer);
    UploadBatch& currentUploadBatch() { return uploadBatches[currentUpload]; }

    void waitUpload();

    void copyBuffer(VkBuffer srcBuffer, VkBuffer dstBuffer, VkDeviceSize size);
    void uploadBuffer(VkBuffer src, VkBuffer sdt, VkDeviceSize size, VkAccessFlags dstAccess, VkPipelineStageFlags dstFlag);
    
    void uploadImage(VkBuffer srcBuffer, VkImage dstImage, uint32_t mipLevels, uint32_t width, uint32_t height);

    void copyBufferToImage(VkBuffer buffer, VkImage image, uint32_t width, uint32_t height, uint32_t layerCount, uint32_t mipLevel = 0, uint32_t bufferOffset = 0);
    void copyBufferToImage(VkBuffer buffer, VkImage image, std::vector<VkBufferImageCopy> regions);

    void copyImageToBuffer(VkImage image, VkBuffer buffer, uint32_t width, uint32_t height, uint32_t layerCount, uint32_t mipLevel = 0, uint32_t bufferOffset = 0);
    void copyImageToBuffer(VkImage image, VkBuffer buffer, std::vector<VkBufferImageCopy> regions);

    bool isUploadRecording() const { return uploadRecording; }

    void createImageWithInfo(
        const VkImageCreateInfo& imageInfo,
        VkMemoryPropertyFlags properties,
        VkImage& image,
        VkDeviceMemory& imageMemory) const;

    void transitionImageLayout(VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, uint32_t mipLevel, uint32_t layerCount = 1u);
    void transitionImageLayout(VkCommandBuffer& commandBuffer, VkImage image, VkFormat format, VkImageLayout oldLayout, VkImageLayout newLayout, uint32_t mipLevel, uint32_t layerCount = 1u);

    VkPhysicalDeviceProperties properties;

    Window& getWindow() { return window; }

    UploadBatch& beginUpload();
    void submitUpload();

private:
    void createInstance();
    void setupDebugMessenger();
    void createSurface();
    void pickPhysicalDevice();
    void createLogicalDevice();
    void createCommandPool();
    void createTransferPool();
    void createTransferBatch();

    // helper functions
    bool isDeviceSuitable(VkPhysicalDevice device);
    std::vector<const char*> getRequiredExtensions() const;
    bool checkValidationLayerSupport();
    QueueFamilyIndices findQueueFamilies(VkPhysicalDevice device) const;
    void populateDebugMessengerCreateInfo(VkDebugUtilsMessengerCreateInfoEXT& createInfo);
    void hasGflwRequiredInstanceExtensions();
    bool checkDeviceExtensionSupport(VkPhysicalDevice device);
    SwapChainSupportDetails querySwapChainSupport(VkPhysicalDevice device) const;

    bool hasStencilComponent(VkFormat format) {
        return format == VK_FORMAT_D32_SFLOAT_S8_UINT || format == VK_FORMAT_D24_UNORM_S8_UINT;
    }

    VkInstance instance;
    VkDebugUtilsMessengerEXT debugMessenger;
    VkPhysicalDevice physicalDevice = VK_NULL_HANDLE;
    Window& window;
    VkCommandPool commandPool;
    VkCommandPool transferPool;

    uint32_t graphicsQueueFamilyIndex;

    std::unordered_map<std::thread::id, VkCommandPool> threadCommandPools;
    std::mutex threadCommandPoolsMutex;

    VkDevice device_;
    VkSurfaceKHR surface_;

    VkQueue graphicsQueue_;
    VkQueue presentQueue_;
    VkQueue transferQueue_;

    std::array<UploadBatch, 2> uploadBatches;
    uint32_t currentUpload = 0;

    uint32_t srcFamily;
    uint32_t dstFamily;
    bool ownershipTransfer;
    bool uploadRecording = false;

    std::mutex queueMutex;

    const std::vector<const char*> validationLayers = { "VK_LAYER_KHRONOS_validation"};
    const std::vector<const char*> deviceExtensions = { VK_KHR_SWAPCHAIN_EXTENSION_NAME };
};
