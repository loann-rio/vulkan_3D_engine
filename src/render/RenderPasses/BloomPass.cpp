#include "BloomPass.h"

#include "../GlobalRenderSystemBuilder.h"
#include "../../model/Vertex/ObjVertexData.h"
#include <array>
#include <cstdint>
#include <stdexcept>
#include "../../objects/objectManager.h"
#include "../../base/Frame_info.h"
#include "../../base/descriptors.h"
#include <vulkan/vulkan_core.h>
#include <glm/fwd.hpp>

void BloomPass::createRenderSystems()
{
    auto bloomSetLayout = DescriptorSetLayout::Builder(device)
		.addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
		.build();


    bloomRenderSystem = GlobalRenderSystemBuilder(device, assets)
        .fragmentShader("shaders/bloom.frag.spv")
        .vertexShader("shaders/fullscreen.vert.spv")
        .renderPass(renderPass)
        .addSetLayout(bloomSetLayout->getDescriptorSetLayout())
        .fullscreen()
        .modelFilterType(ModelType::OBJ_MODEL)
        .pushSize(sizeof(uint32_t))
        .pushStage(VK_SHADER_STAGE_FRAGMENT_BIT)
        .build<ObjVertexLayout>();
}

void BloomPass::recordPass(ObjectManager& objectManager, FrameInfo& frameInfo, VkCommandBuffer& commandBuffer)
{
    beginRenderPass(commandBuffer, frameInfo.bloomDepthIndex % 2, frameInfo.frameIndex);

    std::vector<VkDescriptorSet> set;
    if (frameInfo.bloomDepthIndex == 0)
        set = frameInfo.firstBloomDescriptorSet;
    else if (frameInfo.bloomDepthIndex % 2 == 0)
        set = frameInfo.bloomVerticalDescriptorSet;
    else
        set = frameInfo.bloomHorizontalDescriptorSet;

    bool horizontal = frameInfo.bloomDepthIndex % 2 == 0;

    struct PushData {
        uint32_t horizontal;
    } pushData{ horizontal };

    bloomRenderSystem->renderFullScreen(
        commandBuffer,
        {set[frameInfo.frameIndex]},
        &pushData,
        sizeof(PushData)
    );

    endRenderPass(commandBuffer);
}

void BloomPass::createRenderPass(VkFormat imageFormat, VkFormat depthFormat)
{
    VkAttachmentDescription color{};
    color.format = imageFormat;
    color.samples = VK_SAMPLE_COUNT_1_BIT;
    color.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    color.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    color.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;

    VkAttachmentReference colorRef{};
    colorRef.attachment = 0;
    colorRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorRef;

    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    VkRenderPassCreateInfo info{};
    info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    info.attachmentCount = 1;
    info.pAttachments = &color;
    info.subpassCount = 1;
    info.pSubpasses = &subpass;
    info.dependencyCount = 1;
    info.pDependencies = &dep;

    if (vkCreateRenderPass(device.device(), &info, nullptr, &renderPass) != VK_SUCCESS) {
        throw std::runtime_error("bloomPass: render pass creation failed");
    }
}

void BloomPass::beginRenderPass(VkCommandBuffer commandBuffer, int depthRenderIndex, int frameIndex)
{
    VkRenderPassBeginInfo rpBegin{};
    rpBegin.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    rpBegin.renderPass = renderPass;

    if (depthRenderIndex == 0)
        rpBegin.framebuffer = target->getFrameBuffer(frameIndex);
    else
        rpBegin.framebuffer = secondTarget->getFrameBuffer(frameIndex);

    rpBegin.renderArea.offset = { 0, 0 };
    rpBegin.renderArea.extent = target->getExtent();

    std::array<VkClearValue, 1> clearValues{};
    clearValues[0].color = { { 1.f, 0.f, 0.1f, 1.0f } };

    rpBegin.clearValueCount = static_cast<uint32_t>(clearValues.size());
    rpBegin.pClearValues = clearValues.data();

    vkCmdBeginRenderPass(commandBuffer, &rpBegin, VK_SUBPASS_CONTENTS_INLINE);

    VkViewport viewport{};
    viewport.x = 0.0f;
    viewport.y = 0.0f;
    viewport.width = static_cast<float>(target->getExtent().width);
    viewport.height = static_cast<float>(target->getExtent().height);
    viewport.minDepth = 0.0f;
    viewport.maxDepth = 1.0f;
    VkRect2D scissor{ { 0, 0 }, target->getExtent() };
    vkCmdSetViewport(commandBuffer, 0, 1, &viewport);
    vkCmdSetScissor(commandBuffer, 0, 1, &scissor);
}

void BloomPass::endRenderPass(VkCommandBuffer commandBuffer)
{
    vkCmdEndRenderPass(commandBuffer);
}