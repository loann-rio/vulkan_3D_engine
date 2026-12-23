#pragma once

#include "../base/Window.h"
#include "../base/Swap_chain.h"
#include "../base/SingleRenderSwap.h"
#include "../base/FrameRateCounter.h"
#include "../base/Frame_info.h"

#include "../assetManager/AssetManager.h"

#include "../objects/objectManager.h"
#include "../objects/BasicUI.h"


#include "RenderPasses/DepthPass.h"
#include "RenderPasses/ColorPass.h"
#include "RenderPasses/PostProPass.h"
#include "RenderPasses/ComputePass.h"
#include "RenderPasses/BloomPass.h"

#include "RenderSystem.h"
#include "FrameRenderer.h"
#include "PassTarget.h"

#include <memory>
#include <vector>

class Device;

class Renderer
{
public:

	Renderer(Window& window, Device& device, AssetManager& assets, ObjectManager& objectManager);

	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;

	~Renderer();
	
	float getAspectRatio() const { return swapChain->extentAspectRatio(); }
	uint32_t getFrameIndex() const { return frameRenderer.getCurrentFrameIndex(); }

	void generateSkybox(const std::string pathTexture, const std::string goName, ObjectManager& objectManager);

	void renderFrame(FrameInfo& frameInfo, ObjectManager& objectManager);

	bool isUiSelected() { return imgui->isWindowSelected; }

	void waitForFrame() { swapChain->waitForFrame(); }

	// buffers
	std::vector<std::unique_ptr<Buffer>> uboBuffers;
	std::vector<std::unique_ptr<Buffer>> shadowUboBuffer;
	std::vector<std::unique_ptr<Buffer>> terrainBuffers;
	
private:
	void recreateSwapChain(ObjectManager& objectManager);
	void createBuffers(ObjectManager& objectManager);
	void createTextureTarget();
	void createPasses();
	void initUi();

	void updateModelPositionBuffer(std::vector<GameObjectModel*>& listGameObjects, uint16_t frameIndex);

	bool aquireNextImage(ObjectManager& objectManager);

	void beginSingleTimeRender(VkCommandBuffer commandBuffer, uint16_t buffer_index = 0);
	TextureManager::TextureID renderHdriToCubeTexture(std::shared_ptr<RenderSystem> renderSystem, VkDescriptorSet descriptorSet);

	void createTimestampPool();
	void readGpuTime(uint32_t frameIndex);

	VkQueryPool timestampPool = VK_NULL_HANDLE;
	std::array<bool, Swap_chain::MAX_FRAMES_IN_FLIGHT> timestampWritten{};

	Window& window;
	Device& device;
	AssetManager& assets; 
	GameObjectModel* base_skybox;
	std::unique_ptr<Swap_chain> swapChain;
	FrameRenderer frameRenderer{ device, swapChain.get()};;

	SingleSwapChain skyboxSwapChain{ device, assets, {1024, 1024} };

	std::unique_ptr<BasicUI> imgui;

	std::vector<std::unique_ptr<Buffer>> objectBuffers;

	// target
	std::unique_ptr<PassTarget> depthFrameTarget;
	std::unique_ptr<PassTarget> colorFrameTarget;
	std::unique_ptr<PassTarget> postPFrameTarget;
	std::unique_ptr<PassTarget> bloomHorizontalFrameTarget;
	std::unique_ptr<PassTarget> bloomVerticalFrameTarget;

	// fps
	float gpuTime = 0.0f;
	FrameRateCounter gpuFrameRate;

	// passes
	std::unique_ptr<DepthPass> depthPass;
	std::unique_ptr<ColorPass> colorPass;
	std::unique_ptr<PostProPass> postPass;
	std::unique_ptr<ComputePass> computePass;
	std::unique_ptr<BloomPass> bloomPass;

	// render systems
	std::shared_ptr<RenderSystem> skyboxCreationRenderSystem;

	// global descriptor sets
	std::vector<VkDescriptorSet> globalDescriptorSet;
	std::vector<VkDescriptorSet> shadowDescriptorSet;
	std::vector<VkDescriptorSet> bloomHorizontalDescriptorSet;
	std::vector<VkDescriptorSet> bloomVerticalDescriptorSet;
	std::vector<VkDescriptorSet> firstBloomDescriptorSet;
	std::vector<VkDescriptorSet> postProDescriptorSet;
	std::vector<VkDescriptorSet> terrainDescriptorSet;
	std::vector<VkDescriptorSet> skyboxDescriptorSet;
};
