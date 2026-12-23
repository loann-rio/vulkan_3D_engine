#pragma once

#include "BaseRenderPass.h"
#include "../../base/Swap_chain.h"
#include "../../objects/BasicUI.h"
#include "../RenderSystem.h"
#include "../../objects/objectManager.h"
#include "../../base/Frame_info.h"

#include <vulkan/vulkan_core.h>
#include <memory>



class Device;
class AssetManager;

class ColorPass : public BaseRenderPass
{
public:
	ColorPass(Device& device_, AssetManager& assets_, Swap_chain* swapchain)
		: BaseRenderPass(device_, assets_) {
		createRenderPass(
			swapchain->getSwapChainImageFormat(),
			swapchain->getSwapChainDepthFormat()
		);

		createRenderSystems();
	}

	void recordPass(
		ObjectManager& objectManager,
		FrameInfo& frameInfo,
		VkCommandBuffer& commandBuffer
	) override;

	void setUi(BasicUI* ui) {
		imgui = ui;
	}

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

	std::shared_ptr<RenderSystem> gltfRenderSystem;
	std::shared_ptr<RenderSystem> objRenderSystem;
	std::shared_ptr<RenderSystem> terrainRenderSystem;
	std::shared_ptr<RenderSystem> skyboxRenderSystem;

	BasicUI* imgui;
};
