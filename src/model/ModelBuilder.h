#pragma once

#include <string>
#include <cstdint>

#include "ModelAsset.h"
#include "Decoder/IModelDecoder.h"
#include "../assetManager/TextureManager.h"
#include <vector>


class Device;
class ModelManager;
class AssetManager;

class ModelBuilder {
    enum class SourceType { None, GlTF, Obj, Decoded };

public:
    explicit ModelBuilder(Device& device, AssetManager& assets);

    //// Input sources ////
    ModelBuilder& fromFile(const std::string& path);
    ModelBuilder& fromObj(const std::string& path);
    ModelBuilder& fromGlTF(const std::string& path);
	ModelBuilder& fromDecodedModel(DecodedModel decodedModel);
   
    //// Model options ////
	ModelBuilder& withTexture(TextureManager::TextureID texture);

    ModelBuilder& withShadow(bool enable);

private:

    uint64_t hash() const;

    DecodedModel decodeObj() const;
    DecodedModel decodeGlTF() const;

    bool decodeModel(const std::string& targetScene);
    void uploadModel(ModelAsset* model, const std::string& targetScene);
    std::vector<Material> createModelMaterials(const std::string& targetScene, std::vector<DecodedMaterial> materials);
    
    std::string modelPath = "";
    TextureManager::TextureID texture = -1;

    Device& device;
    AssetManager& assets;

    SourceType source = SourceType::None;
    DecodedModel decodedModel;
    std::vector<Material> assetMaterials;


	bool computeShadow = true;

    friend ModelManager;
};
