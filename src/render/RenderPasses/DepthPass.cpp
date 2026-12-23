#include "DepthPass.h"

#include "../GlobalRenderSystemBuilder.h"
#include "../../model/Vertex/ObjVertexData.h"
#include "../../model/Vertex/GltfVertexData.h"
#include "../../base/descriptors.h"
#include "../../base/Device.h"
#include "../../base/Frame_info.h"
#include "../../objects/GameObject.h"
#include "../../objects/objectManager.h"

#include <vulkan/vulkan_core.h>
#include <array>
#include <cstdint>
#include <stdexcept>


void DepthPass::createRenderSystems()
{
    auto globalSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)
        .addBinding(1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT)
        .build();

    auto shadowSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)
        .addBinding(1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, DepthPass::MAX_DEPTH_RENDER_COUNT)
        .build();

    depthRenderSystemGltf = GlobalRenderSystemBuilder(device, assets)
        .vertexShader("shaders/shadowmapgltf.vert.spv")
        .renderPass(renderPass)
        .addSetLayout(globalSetLayout->getDescriptorSetLayout())
        .addSetLayout(shadowSetLayout->getDescriptorSetLayout())
        .modelFilterType(ModelType::GLTF_MODEL)
        .shadow()
        .poseBuffer()
        .build<GltfVertexLayout>();

    depthRenderSystem = GlobalRenderSystemBuilder(device, assets)
        .vertexShader("shaders/shadowmap.vert.spv")
        .renderPass(renderPass)
        .addSetLayout(globalSetLayout->getDescriptorSetLayout())
        .addSetLayout(shadowSetLayout->getDescriptorSetLayout())
        .modelFilterType(ModelType::OBJ_MODEL)
        .shadow()
        .build<ObjVertexLayout>();

    depthTerrainRenderSystem = GlobalRenderSystemBuilder(device, assets)
        .vertexShader("shaders/shadowMapTerrain.vert.spv")
        .renderPass(renderPass)
        .addSetLayout(globalSetLayout->getDescriptorSetLayout())
        .addSetLayout(shadowSetLayout->getDescriptorSetLayout())
        .modelFilterType(ModelType::OBJ_MODEL)
        .shadow()
        .modelSubType(ModelSubType::TERRAIN)
        .noInstancing()
        .build<ObjVertexLayout>();
}

void DepthPass::recordPass(ObjectManager & objectManager, FrameInfo & frameInfo, VkCommandBuffer & commandBuffer)
{
    for (int depthRenderIndex = 0; depthRenderIndex < DepthPass::MAX_DEPTH_RENDER_COUNT && depthRenderIndex < frameInfo.spotLightCount; depthRenderIndex++)
    {
        beginRenderPass(commandBuffer, depthRenderIndex, frameInfo.frameIndex);

        for (auto renderSystem : {
                depthRenderSystem,
                depthRenderSystemGltf,
                depthTerrainRenderSystem
            })

            renderSystem->renderGameObjectsDepth(
                commandBuffer,
                frameInfo,
                {
                    frameInfo.globalDescriptorSet[frameInfo.frameIndex],
                    frameInfo.shadowDescriptorSet[frameInfo.frameIndex]
                },
                depthRenderIndex,
                frameInfo.frameIndex
            );

        endRenderPass(commandBuffer);
    }
}

void DepthPass::createRenderPass(VkFormat imageFormat, VkFormat depthFormat)
{
    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = depthFormat;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE; // Store depth results
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef.attachment = 0;
    depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 0;
    subpass.pDepthStencilAttachment = &depthAttachmentRef;

    std::array<VkSubpassDependency, 2> dependencies{};

    dependencies[0].srcSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[0].dstSubpass = 0;
    dependencies[0].srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[0].dstStageMask = VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependencies[0].srcAccessMask = VK_ACCESS_SHADER_READ_BIT;
    dependencies[0].dstAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;

    dependencies[1].srcSubpass = 0;
    dependencies[1].dstSubpass = VK_SUBPASS_EXTERNAL;
    dependencies[1].srcStageMask = VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dependencies[1].dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    dependencies[1].srcAccessMask = VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependencies[1].dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &depthAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = static_cast<uint32_t>(dependencies.size());
    renderPassInfo.pDependencies = dependencies.data();
    
    if (vkCreateRenderPass(device.device(), &renderPassInfo, nullptr, &renderPass) != VK_SUCCESS) {
        throw std::runtime_error("failed to create pre-render depth pass!");
    }
}

void DepthPass::beginRenderPass(VkCommandBuffer commandBuffer, int depthRenderIndex, int frameIndex)
{
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = target->getFrameBuffer(depthRenderIndex + frameIndex * MAX_DEPTH_RENDER_COUNT);

    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent = target->getExtent();

    std::array<VkClearValue, 1> clearValues{};
    clearValues[0].depthStencil = { 1.0f, 0 };

    renderPassInfo.clearValueCount = static_cast<uint32_t>(clearValues.size());
    renderPassInfo.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(commandBuffer, &renderPassInfo, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(target->getExtent().width);
    viewport.height = static_cast<float>(target->getExtent().height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    VkRect2D scissor{ {0, 0}, target->getExtent() };
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
}

void DepthPass::endRenderPass(VkCommandBuffer commandBuffer)
{
    vkCmdEndRenderPass(commandBuffer);
}
