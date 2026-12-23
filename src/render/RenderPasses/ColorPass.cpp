#include "ColorPass.h"

#include "../GlobalRenderSystemBuilder.h"
#include "../../model/Vertex/ObjVertexData.h"
#include "../../model/Vertex/GltfVertexData.h"
#include <array>
#include <cstdint>
#include <stdexcept>
#include "../../objects/objectManager.h"
#include "../../base/Frame_info.h"
//#include "DepthPass.h"

void ColorPass::createRenderSystems()
{
    auto globalSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)
        .addBinding(1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_VERTEX_BIT)
        .build();

    auto terrainSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT)
        .build();

    auto shadowSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, VK_SHADER_STAGE_ALL_GRAPHICS)
        .addBinding(1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, 4)// DepthPass::MAX_DEPTH_RENDER_COUNT)
        .build();

    auto skyboxSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
        .build();

    
    gltfRenderSystem = GlobalRenderSystemBuilder(device, assets)
        .fragmentShader("shaders/simple_shader_gltf.frag.spv")
        .vertexShader("shaders/simple_shader_gltf.vert.spv")
        .renderPass(renderPass)
        .addSetLayout(globalSetLayout->getDescriptorSetLayout())
        .addSetLayout(shadowSetLayout->getDescriptorSetLayout())
        .addSetLayout(skyboxSetLayout->getDescriptorSetLayout())
        .modelFilterType(ModelType::GLTF_MODEL)
        .materialBuffer()
        .poseBuffer()
        .emissive()
        .build<GltfVertexLayout>();
    
    objRenderSystem = GlobalRenderSystemBuilder(device, assets)
        .fragmentShader("shaders/simple_shader.frag.spv")
        .vertexShader("shaders/simple_shader.vert.spv")
        .renderPass(renderPass)
        .addSetLayout(globalSetLayout->getDescriptorSetLayout())
        .addSetLayout(shadowSetLayout->getDescriptorSetLayout())
        .modelFilterType(ModelType::OBJ_MODEL)
        .emissive()
        .build<ObjVertexLayout>();

    skyboxRenderSystem = GlobalRenderSystemBuilder(device, assets)
        .fragmentShader("shaders/skybox.frag.spv")
        .vertexShader("shaders/skybox.vert.spv")
        .renderPass(renderPass)
        .addSetLayout(globalSetLayout->getDescriptorSetLayout())
        .modelFilterType(ModelType::OBJ_MODEL)
        .emissive()
        .skybox()
        .build<ObjVertexLayout>();
}

void ColorPass::recordPass(ObjectManager& objectManager, FrameInfo& frameInfo, VkCommandBuffer& commandBuffer)
{
    beginRenderPass(commandBuffer, 0, frameInfo.frameIndex);

    objRenderSystem->renderGameObjects(
        commandBuffer,
        frameInfo,
        {
            frameInfo.globalDescriptorSet[frameInfo.frameIndex],
            frameInfo.shadowDescriptorSet[frameInfo.frameIndex]
        },
        frameInfo.mainCameraFrustrumPlanes
    );

    if (frameInfo.skyboxDescriptorSet.size()) {
        gltfRenderSystem->renderGameObjects(
            commandBuffer,
            frameInfo,
            {
                frameInfo.globalDescriptorSet[frameInfo.frameIndex],
                frameInfo.shadowDescriptorSet[frameInfo.frameIndex],
                frameInfo.skyboxDescriptorSet[frameInfo.frameIndex]
            },
            frameInfo.mainCameraFrustrumPlanes
        );
    }

    skyboxRenderSystem->renderGameObjects(
        commandBuffer,
        frameInfo,
        {
            frameInfo.globalDescriptorSet[frameInfo.frameIndex]
        }
    );

    //imgui->drawUI(commandBuffer, &objectManager, frameInfo.gpuFrameRate);

    endRenderPass(commandBuffer);
}

void ColorPass::createRenderPass(VkFormat imageFormat, VkFormat depthFormat)
{
    VkAttachmentDescription depthAttachment{};
    depthAttachment.format = depthFormat;
    depthAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    depthAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    depthAttachment.storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    depthAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    depthAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    depthAttachment.finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentReference depthAttachmentRef{};
    depthAttachmentRef.attachment = 2;
    depthAttachmentRef.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

    VkAttachmentDescription colorAttachment = {};
    colorAttachment.format = imageFormat;
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentReference colorAttachmentRef = {};
    colorAttachmentRef.attachment = 0;
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkAttachmentDescription emissiveAttachment = {};
    emissiveAttachment.format = VK_FORMAT_R16G16B16A16_SFLOAT;
    emissiveAttachment.samples = VK_SAMPLE_COUNT_1_BIT;
    emissiveAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    emissiveAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    emissiveAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    emissiveAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    emissiveAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    emissiveAttachment.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentReference emissiveAttachmentRef = {};
    emissiveAttachmentRef.attachment = 1;
    emissiveAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    std::array<VkAttachmentReference, 3> attachementReference = { colorAttachmentRef, emissiveAttachmentRef };

    VkSubpassDescription subpass = {};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 2;
    subpass.pColorAttachments = attachementReference.data();
    subpass.pDepthStencilAttachment = &depthAttachmentRef;

    VkSubpassDependency dependency = {};
    dependency.dstSubpass = 0;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;
    dependency.srcAccessMask = 0;
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;

    VkSubpassDependency outgoingDependency = {};
    outgoingDependency.srcSubpass = 0;
    outgoingDependency.dstSubpass = VK_SUBPASS_EXTERNAL;
    outgoingDependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    outgoingDependency.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    outgoingDependency.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    outgoingDependency.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;

    std::array<VkSubpassDependency, 2> dependencies = { dependency, outgoingDependency };

    std::array<VkAttachmentDescription, 3> attachments = { colorAttachment, emissiveAttachment, depthAttachment };
    VkRenderPassCreateInfo renderPassInfo = {};

    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = static_cast<uint32_t>(attachments.size());
    renderPassInfo.pAttachments = attachments.data();
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = static_cast<uint32_t>(dependencies.size());
    renderPassInfo.pDependencies = dependencies.data();

    if (vkCreateRenderPass(device.device(), &renderPassInfo, nullptr, &renderPass) != VK_SUCCESS) {
        throw std::runtime_error("failed to create render pass!");
    }

}

void ColorPass::beginRenderPass(VkCommandBuffer commandBuffer, int depthRenderIndex, int frameIndex)
{
    VkRenderPassBeginInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    renderPassInfo.renderPass = renderPass;
    renderPassInfo.framebuffer = target->getFrameBuffer(frameIndex);

    renderPassInfo.renderArea.offset = { 0, 0 };
    renderPassInfo.renderArea.extent = target->getExtent();

    std::array<VkClearValue, 3> clearValues{};
    clearValues[0].color = { 0.23f, 0.5f, 0.92f, 1.f };
    clearValues[1].color = { 0.f, 0.f, 0.f };
    clearValues[2].depthStencil = { 1.0f, 0 };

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

void ColorPass::endRenderPass(VkCommandBuffer commandBuffer)
{
    vkCmdEndRenderPass(commandBuffer);
}