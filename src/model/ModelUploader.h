#pragma once

#include <memory>
#include <cstdint>
#include <string>
#include <vector>

#include "Decoder/IModelDecoder.h"
#include "ModelAsset.h"

#include "../assetManager/AssetManager.h"

#include "../base/Buffer.h"
#include "../base/Device.h"
#include "Vertex/IVertexData.h"

class ModelUploader {

public:
	ModelUploader() = default;
	~ModelUploader() = default;

	static Mesh uploadDecodedModel(Device& device, AssetManager& assets, const std::string& targetScene, DecodedModel& obj);

	static void uploadShaderMaterials(Device& device, Mesh& lod);

private:
	static std::unique_ptr<Buffer> createVertexBuffers(Device& device, IVertexData* vertices);
	static std::unique_ptr<Buffer> createIndexBuffers(Device& device, const std::vector<uint32_t>& indices);
};