#include "ModelUploader.h"

#include "../assetManager/AssetManager.h"
#include "../assetManager/TextureManager.h"
#include "../base/Buffer.h"
#include "../base/Device.h"

#include "Decoder/IModelDecoder.h"
#include "ModelAsset.h"
#include "Vertex/IVertexData.h"
	
#include <cstdint>
#include <memory>
#include <utility>
#include <vector>
#include <vulkan/vulkan_core.h>
#include <algorithm>
#include <iostream>
#include <string>
#include <stdexcept>
#include <glm/fwd.hpp>

Mesh ModelUploader::uploadDecodedModel(Device& device, AssetManager& assets, const std::string& targetScene, DecodedModel& obj)
{
	std::unique_ptr<Buffer> vertexBuffer = createVertexBuffers(device, obj.vertices.get());
	std::unique_ptr<Buffer> indexBuffer = createIndexBuffers(device, obj.indices);

	Mesh asset{};
	asset.vertexBuffer = std::move(vertexBuffer);
	asset.vertexCount = obj.vertices->vertexCount();
	asset.indexBuffer = std::move(indexBuffer);
	asset.indexCount = obj.indices.size();
	asset.vertexStride = obj.vertices->stride();
	asset.primitives = obj.primitives;
	asset.aabb = obj.aabb;

	return asset;
}

std::unique_ptr<Buffer> ModelUploader::createVertexBuffers(Device& device, IVertexData* vertices)
{
	uint32_t vertexCount = vertices->vertexCount();

	if (vertexCount < 3) {
		throw std::runtime_error("model uploader : Vertex count must be at least 3");
	}

	VkDeviceSize bufferSize = vertices->layout().stride() * vertexCount;
	uint32_t vertexSize = vertices->layout().stride();

	std::unique_ptr<Buffer> stagingBuffer = std::make_unique<Buffer>(
		device,
		vertexSize,
		vertexCount,
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
	);

	stagingBuffer->map();
	stagingBuffer->writeToBuffer((void*)vertices->rawData());

	std::unique_ptr<Buffer> vertexBuffer = std::make_unique<Buffer>(
		device,
		vertexSize,
		vertexCount,
		VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
	);


	device.uploadBuffer(stagingBuffer->getBuffer(), vertexBuffer->getBuffer(), bufferSize, VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT);
	device.currentUploadBatch().stagingObjects.push_back(std::move(stagingBuffer));

	return std::move(vertexBuffer);
}

std::unique_ptr<Buffer> ModelUploader::createIndexBuffers(Device& device, const std::vector<uint32_t>& indices)
{
	uint32_t indexCount = static_cast<uint32_t>(indices.size());

	if (indexCount < 0) {
		throw std::runtime_error("model uploader : index buffer cannot be empty");
	}

	VkDeviceSize bufferSize = sizeof(indices[0]) * indexCount;
	uint32_t indexSize = sizeof(indices[0]);

	std::unique_ptr<Buffer> stagingBuffer = std::make_unique<Buffer>(
		device,
		indexSize,
		indexCount,
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
	);

	stagingBuffer->map();
	stagingBuffer->writeToBuffer((void*)indices.data());

	std::unique_ptr<Buffer> indexBuffer = std::make_unique<Buffer>(
		device,
		indexSize,
		indexCount,
		VK_BUFFER_USAGE_INDEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
	);

	device.uploadBuffer(stagingBuffer->getBuffer(), indexBuffer->getBuffer(), bufferSize, VK_ACCESS_INDEX_READ_BIT, VK_PIPELINE_STAGE_VERTEX_INPUT_BIT);
	device.currentUploadBatch().stagingObjects.push_back(std::move(stagingBuffer));

	return std::move(indexBuffer);
}

void ModelUploader::uploadShaderMaterials(Device& device, Mesh& mesh)
{
	if (mesh.materials.size() == 0) return;

	mesh.textures.clear();

	// returns the index of the texture in lod.textures, -1 if the material doesn't use it
	auto textureIndex = [&mesh](TextureManager::TextureID id) -> int {
		if (!id) return -1;

		auto it = std::find(mesh.textures.begin(), mesh.textures.end(), id);
		if (it != mesh.textures.end()) return static_cast<int>(it - mesh.textures.begin());

		if (mesh.textures.size() >= MAX_MODEL_TEXTURES) {
			std::cerr << "ModelUploader: more than " << MAX_MODEL_TEXTURES << " textures in model, texture ignored\n";
			return -1;
		}

		mesh.textures.push_back(id);
		return static_cast<int>(mesh.textures.size() - 1);
	};

	std::vector<ShaderMaterialData> shaderMaterials{};
	shaderMaterials.reserve(mesh.materials.size());

	for (const auto& material : mesh.materials) {
		ShaderMaterialData data{};

		data.baseColorFactor = material.baseColorFactor;
		data.emissiveFactor = glm::vec4(material.emissiveFactor, 1.f);
		data.metallicFactor = material.metallic;
		data.roughnessFactor = material.roughness;
		data.alphaMask = material.alphaMask ? 1.f : 0.f;
		data.alphaMaskCutoff = material.alphaCutoff;

		data.baseColorTextureIndex = textureIndex(material.albedoTexture);
		data.metallicRoughnessTextureIndex = textureIndex(material.metallicRoughnessTexture);
		data.normalTextureIndex = textureIndex(material.normalTexture);
		data.occlusionTextureIndex = textureIndex(material.occlusionTexture);
		data.emissiveTextureIndex = textureIndex(material.emissiveTexture);

		// only TEXCOORD_0 is decoded for now
		data.baseColorTextureSet = data.baseColorTextureIndex > -1 ? 0 : -1;
		data.physicalDescriptorTextureSet = data.metallicRoughnessTextureIndex > -1 ? 0 : -1;
		data.normalTextureSet = data.normalTextureIndex > -1 ? 0 : -1;
		data.occlusionTextureSet = data.occlusionTextureIndex > -1 ? 0 : -1;
		data.emissiveTextureSet = data.emissiveTextureIndex > -1 ? 0 : -1;

		shaderMaterials.push_back(data);
	}

	if (shaderMaterials.empty())
		shaderMaterials.push_back(ShaderMaterialData{});

	uint32_t instanceSize = sizeof(ShaderMaterialData);
	uint32_t instanceCount = static_cast<uint32_t>(shaderMaterials.size());
	VkDeviceSize bufferSize = static_cast<VkDeviceSize>(instanceSize) * instanceCount;

	std::unique_ptr<Buffer> stagingBuffer = std::make_unique<Buffer>(
		device,
		instanceSize,
		instanceCount,
		VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
		VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
	);

	stagingBuffer->map();
	stagingBuffer->writeToBuffer((void*)shaderMaterials.data());

	mesh.materialBuffer = std::make_unique<Buffer>(
		device,
		instanceSize,
		instanceCount,
		VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
		VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT
	);

	device.uploadBuffer(stagingBuffer->getBuffer(), mesh.materialBuffer->getBuffer(), bufferSize, VK_ACCESS_UNIFORM_READ_BIT, VK_PIPELINE_STAGE_VERTEX_SHADER_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
	device.currentUploadBatch().stagingObjects.push_back(std::move(stagingBuffer));
}
