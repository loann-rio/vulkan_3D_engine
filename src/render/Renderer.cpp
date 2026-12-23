#include "Renderer.h"

#include <stdexcept>
#include <array>
#include <memory>
#include <vulkan/vulkan_core.h>
#include <glm/glm.hpp>
#include <utility>

#include "../Textures/TextureBuilder.h"
#include "../Textures/TextureObject.h"
#include "../Textures/TextureUploader.h"
#include "../model/ModelBuilder.h"
#include "../model/Vertex/ObjVertexData.h"
#include "../assetManager/ModelManager.h"
#include "../assetManager/TextureManager.h"
#include "../base/Device.h"
#include "../base/Buffer.h"
#include "../base/Window.h"
#include "../base/Swap_chain.h"
#include "../assetManager/AssetManager.h"
#include "../objects/objectManager.h"

#include "RenderPasses/ColorPass.h"
#include "RenderPasses/PostProPass.h"
#include "RenderPasses/DepthPass.h"
#include "RenderPasses/ComputePass.h"
#include "PassTarget.h"
#include "GlobalRenderSystemBuilder.h"
#include "RenderPasses/BloomPass.h"




Renderer::Renderer(
	Window& window, 
	Device& device, 
	AssetManager& assets, 
	ObjectManager& objectManager) 
	: window{window}, device{device}, assets{assets}
{
	recreateSwapChain(objectManager);

	createPasses();
	initUi();

	createTextureTarget();
	createBuffers(objectManager);
	createTimestampPool();
}

Renderer::~Renderer()
{
	vkDestroyQueryPool(device.device(), timestampPool, nullptr);
}

void Renderer::createTextureTarget()
{
	VkExtent2D extent = swapChain->getSwapChainExtent();

	// shadow
	depthFrameTarget = std::make_unique<PassTarget>(
		device,
		*swapChain.get(),
		assets,
		VkExtent2D{1024, 1024},	
		true,  /*depth*/
		false, /*color*/
		false, /*emissive*/
		DepthPass::MAX_DEPTH_RENDER_COUNT * Swap_chain::MAX_FRAMES_IN_FLIGHT,
		false
	);

	// color
	colorFrameTarget = std::make_unique<PassTarget>(
		device,
		*swapChain.get(),
		assets,
		extent,
		true,
		true,
		true,
		Swap_chain::MAX_FRAMES_IN_FLIGHT,
		false,
		VK_FORMAT_R16G16B16A16_SFLOAT
	);	

	// bloom targets
	bloomVerticalFrameTarget = std::make_unique<PassTarget>(
		device,
		*swapChain.get(),
		assets,
		VkExtent2D{std::max(1u, extent.width / 4u), std::max(1u, extent.height / 4u)},
		false,
		true,
		false,
		Swap_chain::MAX_FRAMES_IN_FLIGHT,
		false,
		VK_FORMAT_R16G16B16A16_SFLOAT
	);

	bloomHorizontalFrameTarget = std::make_unique<PassTarget>(
		device,
		*swapChain.get(),
		assets,
		VkExtent2D{std::max(1u, extent.width / 4u), std::max(1u, extent.height / 4u)},
		false,
		true,
		false,
		Swap_chain::MAX_FRAMES_IN_FLIGHT,
		false,
		VK_FORMAT_R16G16B16A16_SFLOAT);

	// post process
	postPFrameTarget = std::make_unique<PassTarget>(
		device,
		*swapChain.get(),
		assets,
		extent,
		false,
		true,
		false,
		swapChain->imageCount(),
		true
	);

	depthFrameTarget->createLocalFramebuffers(depthPass->getRenderPass());
	colorFrameTarget->createLocalFramebuffers(colorPass->getRenderPass());
	postPFrameTarget->createLocalFramebuffers(postPass->getRenderPass());
	bloomHorizontalFrameTarget->createLocalFramebuffers(bloomPass->getRenderPass());
	bloomVerticalFrameTarget->createLocalFramebuffers(bloomPass->getRenderPass());

	depthPass->setTarget(depthFrameTarget.get());
	colorPass->setTarget(colorFrameTarget.get());
	postPass->setTarget(postPFrameTarget.get());
	bloomPass->setTarget(bloomHorizontalFrameTarget.get());
	bloomPass->secondTarget = bloomVerticalFrameTarget.get();

	swapChain->createFramebuffers(
		assets,
		postPFrameTarget.get(),
		postPass->getRenderPass()
	);
}

void Renderer::createPasses()
{
	depthPass = std::make_unique<DepthPass>(
		device,
		assets,
		swapChain.get()
	);

	colorPass = std::make_unique<ColorPass>(
		device,
		assets,
		swapChain.get()
	);

	bloomPass = std::make_unique<BloomPass>(
		device,
		assets,
		swapChain.get()
	);

	postPass = std::make_unique<PostProPass>(
		device,
		assets,
		swapChain.get()
	);

	computePass = std::make_unique<ComputePass>(
		device,
		assets
	);
}

void Renderer::initUi()
{
	imgui = std::make_unique<BasicUI>(
		device,
		assets,
		window.getGLFWwindow(),
		postPass->getRenderPass()
	);

	postPass->setUi(imgui.get());
}

void Renderer::updateModelPositionBuffer(std::vector<GameObjectModel*>& listGameObjects, uint16_t frameIndex)
{
	auto* objects = static_cast<GpuObjectData*>(objectBuffers[frameIndex]->getMappedMemory());
	uint32_t count = 0;
	for (auto* obj : listGameObjects) {
		if (count == MAX_GPU_OBJECTS) break;  
		obj->gpuObjectIndex = count;
		objects[count++].model = obj->getTransformMat();
	}
}

bool Renderer::aquireNextImage(ObjectManager& objectManager)
{
	auto result = swapChain->acquireNextImage(frameRenderer.getCurrentImageIndex());

	if (result == VK_ERROR_OUT_OF_DATE_KHR) {
		recreateSwapChain(objectManager);
		return false;
	}

	if (result != VK_SUCCESS && result != VK_SUBOPTIMAL_KHR) {
		throw std::runtime_error("failed to acquire swap chain image");
	}

	return true;
}

void Renderer::beginSingleTimeRender(VkCommandBuffer commandBuffer, uint16_t buffer_index)
{
	VkRenderPassBeginInfo renderPassInfo{};
	renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
	renderPassInfo.renderPass = skyboxSwapChain.getRenderPass();
	renderPassInfo.framebuffer = skyboxSwapChain.getFrameBuffer(buffer_index);

	renderPassInfo.renderArea.offset = { 0, 0 };
	renderPassInfo.renderArea.extent = skyboxSwapChain.getSwapChainExtent();

	std::array<VkClearValue, 2> clearValues{};
	clearValues[0].color = { 0.23f, 0.5f, 0.92f, 1.f };
	clearValues[1].depthStencil = { 1.0f, 0 };

	renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
	renderPassInfo.pClearValues = clearValues.data();

	vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

	VkViewport viewport{};
	viewport.x = 0.0f;
	viewport.y = 0.0f;
	viewport.width = static_cast<float>(skyboxSwapChain.getSwapChainExtent().width);
	viewport.height = static_cast<float>(skyboxSwapChain.getSwapChainExtent().height);
	viewport.minDepth = 0.0f;
	viewport.maxDepth = 1.0f;
	VkRect2D scissor{ {0, 0}, skyboxSwapChain.getSwapChainExtent() };
	vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
	vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
}

void Renderer::generateSkybox(const std::string pathTexture, const std::string goName, ObjectManager& objectManager)
{
	auto textureSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.build();

	TextureBuilder builder(device);
	TextureManager::TextureID texture = assets.textures().createNow(builder.fromFile(pathTexture));

	auto imageInfo = assets.textures().get(texture)->getImageInfo();

	VkDescriptorSet descriptorSet;
	DescriptorWriter(*textureSetLayout, *objectManager.getPool())
		.writeImage(0, &imageInfo)
		.build(descriptorSet);

	// render new texture
	auto resultTexture = renderHdriToCubeTexture(skyboxCreationRenderSystem, descriptorSet);

	// remove builder texture
	assets.textures().remove(texture);

	// create go with new texture
	auto gameObject = GameObjectFactory::createGameObject<GameObjectModel>(device, assets);
	gameObject->setName(goName);

	gameObject->setModelType(ModelType::OBJ_MODEL);
	gameObject->setModelSubType(ModelSubType::SKYBOX);

	gameObject->texturePath = pathTexture;
	gameObject->saveable = false;
	gameObject->show = true;

	ModelBuilder modelBuilder(device, assets);
	ModelManager::ModelID modelId = assets
		.models()
		.create(modelBuilder
			.fromFile("assets/model/cube.obj")
			.withTexture(resultTexture),
			assets.threads()
		);

	gameObject->setModel(modelId);

	assets.gameObject(objectManager.currentScene).add(std::move(gameObject));

	auto skyboxSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
        .build();

	skyboxDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < skyboxDescriptorSet.size(); i++)
	{
		auto* texture = assets.textures().get(resultTexture);
		auto texturesInfo = texture->getImageInfo();

		DescriptorWriter(*skyboxSetLayout, *objectManager.getPool())
			.writeImage(0, &texturesInfo)
			.build(skyboxDescriptorSet[i]);
	}
}

void Renderer::renderFrame(FrameInfo& frameInfo, ObjectManager& objectManager)
{
	frameInfo.gpuFrameRate = gpuFrameRate.get();

	frameInfo.globalDescriptorSet = globalDescriptorSet;
	frameInfo.shadowDescriptorSet = shadowDescriptorSet;
	frameInfo.terrainDescriptorSet = terrainDescriptorSet;
	frameInfo.bloomHorizontalDescriptorSet = bloomHorizontalDescriptorSet;
	frameInfo.bloomVerticalDescriptorSet = bloomVerticalDescriptorSet;
	frameInfo.firstBloomDescriptorSet = firstBloomDescriptorSet;
	frameInfo.postProDescriptorSet = postProDescriptorSet;
	frameInfo.skyboxDescriptorSet = skyboxDescriptorSet;

	if (aquireNextImage(objectManager))
	{
		frameInfo.frameIndex = frameRenderer.getCurrentFrameIndex();
		frameInfo.imageIndex = *frameRenderer.getCurrentImageIndex();


		for (auto* obj : assets.gameObject().getByType<GameObjectModel>())
			obj->uploadPose(static_cast<uint16_t>(frameInfo.frameIndex));

		objectManager.updatePendingTextures(frameInfo.frameIndex);

		updateModelPositionBuffer(frameInfo.listGameObjects, static_cast<uint16_t>(frameInfo.frameIndex));

		if (auto commandBuffer = frameRenderer.beginFrame()) {

			readGpuTime(frameInfo.frameIndex);
			vkCmdResetQueryPool(commandBuffer, timestampPool, frameInfo.frameIndex * 2, 2);
			vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, timestampPool, frameInfo.frameIndex * 2);

			for (ComputeObject computeObject : objectManager.computeList) {
				computePass->recordPass(
					frameInfo,
					commandBuffer,
					computeObject
				);
			}
			
			depthPass->recordPass(
				objectManager,
				frameInfo,
				commandBuffer
			);
			
			colorPass->recordPass(
				objectManager,
				frameInfo,
				commandBuffer
			);

			for (uint8_t i = 0; i < 2; i++) {
				frameInfo.bloomDepthIndex = i * 2;
				bloomPass->recordPass(
					objectManager,
					frameInfo,
					commandBuffer
				);
				
				frameInfo.bloomDepthIndex = i * 2 + 1;
				bloomPass->recordPass(
					objectManager,
					frameInfo,
					commandBuffer
				);
			}

			postPass->recordPass(
				objectManager,
				frameInfo,
				commandBuffer
			);

			vkCmdWriteTimestamp(commandBuffer, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, timestampPool, frameInfo.frameIndex * 2 + 1);
			timestampWritten[frameInfo.frameIndex] = true;

			VkResult result = frameRenderer.endFrame();

			if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR || window.wasWindowResized()) {
				window.resetWindowResizedFlag();
				recreateSwapChain(objectManager);
			}
			else if (result != VK_SUCCESS) {
				throw std::runtime_error("failed to present swap chain image");
			}
		}
	}
}

TextureManager::TextureID Renderer::renderHdriToCubeTexture(std::shared_ptr<RenderSystem> renderSystem, VkDescriptorSet descriptorSet)
{

	glm::mat4 captureViews[] = {
		glm::lookAt(glm::vec3(0), glm::vec3(1,  0,  0), glm::vec3(0, -1,  0)), // +X
		glm::lookAt(glm::vec3(0), glm::vec3(-1, 0,  0), glm::vec3(0, -1,  0)), // -X
		glm::lookAt(glm::vec3(0), glm::vec3(0, -1,  0), glm::vec3(0,  0, -1)), // +Y
		glm::lookAt(glm::vec3(0), glm::vec3(0,  1,  0), glm::vec3(0,  0,  1)), // -Y
		glm::lookAt(glm::vec3(0), glm::vec3(0,  0,  1), glm::vec3(0, -1,  0)), // +Z
		glm::lookAt(glm::vec3(0), glm::vec3(0,  0, -1), glm::vec3(0, -1,  0))  // -Z
	};

	glm::mat4 captureProj = glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
	captureProj[1][1] *= -1.0f;

	for (size_t face = 0; face < 6; face++)
	{
		if (auto commandBuffer = device.beginSingleTimeCommands()) {
			beginSingleTimeRender(commandBuffer, face);

			CubeMapPushConstantData push{};
			push.view = captureViews[face];
			push.proj = captureProj;

			renderSystem->renderFullScreen(commandBuffer, { descriptorSet }, &push, sizeof(CubeMapPushConstantData));

			vkCmdEndRenderPass(commandBuffer);
			device.endSingleTimeCommands(commandBuffer);
		}

	}

	VkImage image = assets.textures().get(skyboxSwapChain.getTextureColor())->image();
	uint32_t mipLevels = skyboxSwapChain.getMipLevels();

	if (auto commandBuffer = device.beginSingleTimeCommands()) {
        VkImageMemoryBarrier barrier{};
        barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
        barrier.image = image;
        barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
        barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        barrier.srcAccessMask = 0;
        barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
        barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
        barrier.subresourceRange.baseMipLevel = 1;
        barrier.subresourceRange.levelCount = mipLevels - 1;
        barrier.subresourceRange.baseArrayLayer = 0;
        barrier.subresourceRange.layerCount = 6;

        vkCmdPipelineBarrier(
                commandBuffer,
                VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT,
                0,
                0, nullptr,
                0, nullptr,
                1, &barrier
        );

        TextureUploader::generateMipmaps(commandBuffer, image, skyboxSwapChain.width(), skyboxSwapChain.height(), mipLevels, 6);

        device.endSingleTimeCommands(commandBuffer);
	}

	return skyboxSwapChain.getTextureColor();
}

void Renderer::createTimestampPool()
{
	VkQueryPoolCreateInfo info{};
	info.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO;
	info.queryType = VK_QUERY_TYPE_TIMESTAMP;
	info.queryCount = 2 * Swap_chain::MAX_FRAMES_IN_FLIGHT;

	if (vkCreateQueryPool(device.device(), &info, nullptr, &timestampPool) != VK_SUCCESS) {
		throw std::runtime_error("failed to create timestamp query pool");
	}
}

void Renderer::readGpuTime(uint32_t frameIndex)
{
	if (!timestampWritten[frameIndex]) return;

	uint64_t ts[2];
	VkResult result = vkGetQueryPoolResults(
		device.device(), 
		timestampPool,
		frameIndex * 2,
		2,
		sizeof(ts),
		ts,
		sizeof(uint64_t),
		VK_QUERY_RESULT_64_BIT
	);

	if (result == VK_SUCCESS) {
		gpuTime = static_cast<float>(ts[1] - ts[0]) * device.properties.limits.timestampPeriod * 1e-9f;
		gpuFrameRate.update(gpuTime);
	}
}

void Renderer::createBuffers(ObjectManager& objectManager)
{
	/// global buffer + object matrix buffer
	uboBuffers.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < uboBuffers.size(); i++)
	{
		uboBuffers[i] = std::make_unique<Buffer>(
			device,
			sizeof(GlobalUbo),
			1,
			VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
			device.properties.limits.minUniformBufferOffsetAlignment
		);

		uboBuffers[i]->map();
	}

	objectBuffers.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
		for (int i = 0; i < objectBuffers.size(); i++)
		{
			objectBuffers[i] = std::make_unique<Buffer>(
				device,
				sizeof(GpuObjectData) * MAX_GPU_OBJECTS,
				1,
				VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
				VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
				device.properties.limits.minUniformBufferOffsetAlignment
			);

			objectBuffers[i]->map();
		}

	auto globalSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)
		.addBinding(1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT)
		.build();

	globalDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < globalDescriptorSet.size(); i++)
	{
		auto bufferInfo = uboBuffers[i]->descriptorInfo();
		auto objectInfo = objectBuffers[i]->descriptorInfo();

		DescriptorWriter(*globalSetLayout, *objectManager.getPool())
			.writeBuffer(0, &bufferInfo)
			.writeBuffer(1, &objectInfo)
			.build(globalDescriptorSet[i]);
	}

	//// terrain buffer 
	terrainBuffers.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < terrainBuffers.size(); i++)
	{
		terrainBuffers[i] = std::make_unique<Buffer>(
			device,
			sizeof(TerrainUbo),
			1,
			VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
			device.properties.limits.minUniformBufferOffsetAlignment
		);

		terrainBuffers[i]->map();
	}

	auto terrainSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.build();

	terrainDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < terrainDescriptorSet.size(); i++)
	{
		auto bufferInfo = terrainBuffers[i]->descriptorInfo();

		DescriptorWriter(*terrainSetLayout, *objectManager.getPool())
			.writeBuffer(0, &bufferInfo)
			.build(terrainDescriptorSet[i]);
	}

	//// shadow buffer
	shadowUboBuffer.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < shadowUboBuffer.size(); i++)
	{
		shadowUboBuffer[i] = std::make_unique<Buffer>(
			device,
			sizeof(SpotLightUbo),
			1,
			VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT,
			VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT,
			device.properties.limits.minUniformBufferOffsetAlignment
		);

		shadowUboBuffer[i]->map();
	}

	auto shadowSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)
		.addBinding(1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, DepthPass::MAX_DEPTH_RENDER_COUNT)
		.build();

	shadowDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < shadowDescriptorSet.size(); i++)
	{
		auto bufferInfo = shadowUboBuffer[i]->descriptorInfo();

		std::array<VkDescriptorImageInfo, DepthPass::MAX_DEPTH_RENDER_COUNT> imagesInfo;
		for (uint16_t depthImageIndex = 0; depthImageIndex < DepthPass::MAX_DEPTH_RENDER_COUNT; depthImageIndex++) 
		{
			uint16_t depthIndex = i * DepthPass::MAX_DEPTH_RENDER_COUNT + depthImageIndex;
			imagesInfo[depthImageIndex] = depthFrameTarget->getDepthImageInfo(depthIndex);
		}

		DescriptorWriter(*shadowSetLayout, *objectManager.getPool())
			.writeBuffer(0, &bufferInfo)
			.writeImage(1, imagesInfo.data(), DepthPass::MAX_DEPTH_RENDER_COUNT)
			.build(shadowDescriptorSet[i]);
	}

	auto bloomSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.build();

	firstBloomDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < firstBloomDescriptorSet.size(); i++) {
		auto emissiveInfo = colorFrameTarget->getEmissiveImageInfo(i);

		DescriptorWriter(*bloomSetLayout, *objectManager.getPool())
			.writeImage(0, &emissiveInfo)
			.build(firstBloomDescriptorSet[i]);
	}

	bloomVerticalDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < bloomVerticalDescriptorSet.size(); i++) {
		auto emissiveInfo = bloomVerticalFrameTarget->getColorImageInfo(i);

		DescriptorWriter(*bloomSetLayout, *objectManager.getPool())
			.writeImage(0, &emissiveInfo)
			.build(bloomVerticalDescriptorSet[i]);
	}

	bloomHorizontalDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < bloomHorizontalDescriptorSet.size(); i++) {
		auto emissiveInfo = bloomHorizontalFrameTarget->getColorImageInfo(i);

		DescriptorWriter(*bloomSetLayout, *objectManager.getPool())
			.writeImage(0, &emissiveInfo)
			.build(bloomHorizontalDescriptorSet[i]);
	}

	auto postSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.addBinding(1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.build();

	postProDescriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
	for (int i = 0; i < postProDescriptorSet.size(); i++) {

		auto colorInfo = colorFrameTarget->getColorImageInfo(i);
		auto emissiveInfo = bloomVerticalFrameTarget->getColorImageInfo(i);

		DescriptorWriter(*postSetLayout, *objectManager.getPool())
			.writeImage(0, &colorInfo)
			.writeImage(1, &emissiveInfo)
			.build(postProDescriptorSet[i]);
	}

	/// skybox 
	auto skyboxSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.build();

	skyboxCreationRenderSystem = GlobalRenderSystemBuilder(device, assets)
		.vertexShader("shaders/fullscreen.vert.spv")
		.fragmentShader("shaders/equirectangular_to_cube.frag.spv")
		.renderPass(skyboxSwapChain.getRenderPass())
		.modelFilterType(ModelType::OBJ_MODEL)
		.fullscreen()
		.pushStage(static_cast<VkShaderStageFlagBits>(VK_SHADER_STAGE_FRAGMENT_BIT))
		.pushSize(sizeof(CubeMapPushConstantData))
		.build<ObjVertexLayout>();
}

void Renderer::recreateSwapChain(ObjectManager& objectManager)
{
	// get size window
	auto extent = window.getExtent();

	// if the size of the window is null, wait for the user to modify it to an allowed value
	while (extent.width == 0 || extent.height == 0) {
		extent = window.getExtent();
		glfwWaitEvents();
	}

	// wait for the device to render previous frame
	vkDeviceWaitIdle(device.device());

	// if the swapchain does not already exist create a new one
	if (swapChain == nullptr)
	{
		swapChain = std::make_unique<Swap_chain>(device, assets, extent);
	}
	else
	{
		std::shared_ptr<Swap_chain> oldSwapChain = std::move(swapChain);
		swapChain = std::make_unique<Swap_chain>(device, assets, extent, oldSwapChain);

		if (!oldSwapChain->compareSwapFormat(*swapChain.get())) {
			throw std::runtime_error("Swap chain image format as changed");
		}
	}

	if (depthFrameTarget) {
		VkExtent2D extent = swapChain->getSwapChainExtent();

		depthFrameTarget->resizeTargets(
			VkExtent2D{1024, 1024},
			DepthPass::MAX_DEPTH_RENDER_COUNT * Swap_chain::MAX_FRAMES_IN_FLIGHT, 
			swapChain->getSwapChainImageFormat(), 
			swapChain->getSwapChainDepthFormat()
		);

		colorFrameTarget->resizeTargets(
			extent,
			Swap_chain::MAX_FRAMES_IN_FLIGHT,
			VK_FORMAT_R16G16B16A16_SFLOAT,
			swapChain->getSwapChainDepthFormat()
		);

		postPFrameTarget->resizeTargets(
			extent,
			swapChain->imageCount(),
			swapChain->getSwapChainImageFormat(),
			swapChain->getSwapChainDepthFormat()
		);

		bloomHorizontalFrameTarget->resizeTargets(
			VkExtent2D{std::max(1u, extent.width / 4u), std::max(1u, extent.height / 4u)},
			Swap_chain::MAX_FRAMES_IN_FLIGHT,
			VK_FORMAT_R16G16B16A16_SFLOAT,
			VK_FORMAT_UNDEFINED
		);

		bloomVerticalFrameTarget->resizeTargets(
			VkExtent2D{std::max(1u, extent.width / 4u), std::max(1u, extent.height / 4u)},
			Swap_chain::MAX_FRAMES_IN_FLIGHT,
			VK_FORMAT_R16G16B16A16_SFLOAT,
			VK_FORMAT_UNDEFINED
		);

		bloomHorizontalFrameTarget->createLocalFramebuffers(bloomPass->getRenderPass());
		bloomVerticalFrameTarget->createLocalFramebuffers(bloomPass->getRenderPass());
		depthFrameTarget->createLocalFramebuffers(depthPass->getRenderPass());
		colorFrameTarget->createLocalFramebuffers(colorPass->getRenderPass());
		postPFrameTarget->createLocalFramebuffers(postPass->getRenderPass());

		swapChain->createFramebuffers(
			assets,
			postPFrameTarget.get(),
			postPass->getRenderPass()
		);

		createBuffers(objectManager);
	}
	
	frameRenderer.recreate(swapChain.get());
}