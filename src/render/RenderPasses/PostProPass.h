#pragma once

#include "BaseRenderPass.h"

#include <vulkan/vulkan_core.h>
#include <memory>

class Device;
class AssetManager;
class ObjectManager;
class RenderSystem;
class FrameInfo;
class Swap_chain;

class PostProPass : public BaseRenderPass
{
public:
	PostProPass(
		Device& device_, 
		AssetManager& assets_, 
		Swap_chain* swapchain
	);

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

	void createRenderPass(
		VkFormat imageFormat,
		VkFormat depthFormat
	) override;

	void beginRenderPass(
		VkCommandBuffer commandBuffer,
		int depthRenderIndex,
		int frameIndex
	) override;

	void endRenderPass(
		VkCommandBuffer commandBuffer
	) override;

	std::shared_ptr<RenderSystem> postProcessingRenderSystem;
	BasicUI* imgui;
};
