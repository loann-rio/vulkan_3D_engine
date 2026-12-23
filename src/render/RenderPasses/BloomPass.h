#pragma once

#include "BaseRenderPass.h"
#include "../../base/Swap_chain.h"
#include "../../objects/BasicUI.h"
#include "../RenderSystem.h"
#include "../../objects/objectManager.h"
#include "../../base/Frame_info.h"

#include <vulkan/vulkan_core.h>
#include <memory>
#include "../PassTarget.h"



class Device;
class AssetManager;

class BloomPass : public BaseRenderPass
{
public:
	BloomPass(Device& device_, AssetManager& assets_, Swap_chain* swapchain)
		: BaseRenderPass(device_, assets_) {
		createRenderPass(
			swapchain->getSwapChainImageFormat(),
			VK_FORMAT_UNDEFINED
		);

		createRenderSystems();
	}

	void recordPass(
		ObjectManager& objectManager,
		FrameInfo& frameInfo,
		VkCommandBuffer& commandBuffer
	) override;

	PassTarget* secondTarget = nullptr;

private:
	void createRenderSystems();

	void beginRenderPass(
		VkCommandBuffer commandBuffer,
		int depthRenderIndex,
		int frameIndex
	) override;

	void endRenderPass(
		VkCommandBuffer commandBuffer
	) override;

	void createRenderPass(
		VkFormat imageFormat,
		VkFormat depthFormat
	) override;

	std::shared_ptr<RenderSystem> bloomRenderSystem;

	
};
