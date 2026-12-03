#include "ModelBuilder.h"

#include <algorithm> 
#include <stdexcept>
#include <iostream>
#include <random>
#include <cctype>
#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <utility>

#include "Decoder/ObjModelDecoder.h"
#include "Decoder/GlTFModelDecoder.h"
#include "Decoder/IModelDecoder.h"

#include "ModelUploader.h"
#include "ModelAsset.h"

#include "../assetManager/AssetManager.h"
#include "../assetManager/TextureManager.h"
#include "../base/Device.h"
#include "../Textures/TextureBuilder.h"
#include <vector>

namespace {

    /// Return lowercase extension without dot
    std::string getExtension(const std::string& path) {
        auto pos = path.find_last_of('.');
        if (pos == std::string::npos)
            return {};

        std::string ext = path.substr(pos + 1);
        std::transform(ext.begin(), ext.end(), ext.begin(),
            [](unsigned char c) { return std::tolower(c); });
        return ext;
    }

    TextureManager::TextureID createTexture(Device& device, AssetManager& assets, const std::string& targetScene, const DecodedTexture& texture, bool srgb = true)
    {
        TextureBuilder builder(device);
        builder.withSRGB(srgb);

        // embedded image, already decoded to RGBA8 by the decoder
        if (!texture.pixels.empty()) {
            uint32_t mipLevels = static_cast<uint32_t>(std::floor(std::log2(std::max(texture.width, texture.height)))) + 1;
            return assets.textures(targetScene).create(builder.fromCharBuffer(texture.pixels, texture.width, texture.height, 4, mipLevels), assets.threads());
        }

        return assets.textures(targetScene).create(builder.fromFile(texture.path), assets.threads());
    }
}

ModelBuilder::ModelBuilder(Device& device, AssetManager& assets) : device(device), assets(assets) {}

ModelBuilder& ModelBuilder::fromFile(const std::string& path)
{

    auto ext = getExtension(path);
    if (ext == "obj")
    {
        if (source != SourceType::Obj && source != SourceType::None) 
            throw std::runtime_error("all model should have the same type");

        source = SourceType::Obj;
    }
    else if (ext == "gltf" || ext == "glb")
    {
        if (source != SourceType::GlTF && source != SourceType::None)
            throw std::runtime_error("all model should have the same type");

        source = SourceType::GlTF;
    }

    modelPath = path;
    return *this;
}

ModelBuilder& ModelBuilder::fromObj(const std::string& path)
{
    if (source != SourceType::Obj && source != SourceType::None)
        throw std::runtime_error("all model should have the same type");

    auto ext = getExtension(path);
    if (ext != "obj")
        throw std::runtime_error("not compatible type");

    source = SourceType::Obj;
    modelPath = path;
    return *this;    
}

ModelBuilder& ModelBuilder::fromGlTF(const std::string& path)
{
    if (source != SourceType::GlTF && source != SourceType::None)
        throw std::runtime_error("all model should have the same type");

    auto ext = getExtension(path);
    if (ext != "gltf" && ext != "glb")
        throw std::runtime_error("not compatible type");

    source = SourceType::GlTF;
    modelPath = path;
    return *this;
}

ModelBuilder& ModelBuilder::fromDecodedModel(DecodedModel decodedModelParam)
{
    if (source != SourceType::Decoded && source != SourceType::None)
        throw std::runtime_error("all model should have the same type");

    source = SourceType::Decoded;
    decodedModel = std::move(decodedModelParam);
    return *this;
}

ModelBuilder& ModelBuilder::withTexture(TextureManager::TextureID _texture)
{
    texture = _texture;
    return *this;
}

ModelBuilder& ModelBuilder::withShadow(bool enable)
{
	computeShadow = enable;
	return *this;
}

uint64_t ModelBuilder::hash() const
{
    auto combine = [](uint64_t& seed, uint64_t v) {
        seed ^= v + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
        };

    std::hash<std::string> strHash;
    std::hash<uint64_t> intHash;

    uint64_t h = 0;

    if (source == SourceType::Decoded) {
        std::random_device rd;
        std::mt19937_64 gen(rd());
        uint64_t rnd = gen();
        combine(h, rnd);
        return h;
    }

    combine(h, strHash(modelPath));
    combine(h, intHash(texture));

    return h;
}

DecodedModel ModelBuilder::decodeObj() const
{
    if (modelPath == "") {
        throw std::runtime_error("path cannot be empty for obj");
    }

    ObjModelDecoder decoder;
    if (!decoder.canDecode(modelPath)) {
        throw std::runtime_error("obj not suported by decoder");
    }

    return decoder.decode(modelPath);
}

DecodedModel ModelBuilder::decodeGlTF() const
{

    if (modelPath == "") {
        throw std::runtime_error("path cannot be empty for gltf");
    }

    GlTFModelDecoder decoder;
    if (!decoder.canDecode(modelPath)) {
        throw std::runtime_error("obj not suported by decoder");
    }

    return decoder.decode(modelPath);
}

bool ModelBuilder::decodeModel(const std::string& targetScene)
{
    try {
        switch (source)
        {
            case ModelBuilder::SourceType::GlTF:
                decodedModel = decodeGlTF();
                break;
            case ModelBuilder::SourceType::Obj:
                decodedModel = decodeObj();
                break;
			case ModelBuilder::SourceType::Decoded:
                break;
            case ModelBuilder::SourceType::None:
            default:
                throw std::runtime_error("no suported file provided");
        }

    }
    catch (const std::exception& e)
    {
        std::cerr << std::string("ModelBuilder: build failed: ") + e.what() << "\n";
        return false;
    }

    decodedModel.texture = texture;
    assetMaterials = createModelMaterials(targetScene, decodedModel.materials);
    return true;
}

void ModelBuilder::uploadModel(ModelAsset* model, const std::string& targetScene)
{

    Mesh mesh = ModelUploader::uploadDecodedModel(device, assets, targetScene, decodedModel);
    mesh.materials = std::move(assetMaterials);

    if (decodedModel.texture != -1) {
        Material mat;
        mat.albedoTexture = decodedModel.texture;
        mesh.materials.push_back(mat);
    }

    if (mesh.materials.empty()) {
        Material mat;
        TextureBuilder builder(device);
        mat.albedoTexture = assets.textures(targetScene).create(builder.fromFile("assets/textures/whiteTexture.jpg"), assets.threads());
        mesh.materials.push_back(mat);
    }

    if (source == ModelBuilder::SourceType::GlTF)
        ModelUploader::uploadShaderMaterials(device, mesh);

    model->mesh = std::move(mesh);
    model->hasMesh = true;

    model->hasShadow = computeShadow;
    model->skeleton = std::move(decodedModel.skeleton);
}

std::vector<Material> ModelBuilder::createModelMaterials(const std::string& targetScene, std::vector<DecodedMaterial> materials)
{
    std::vector<Material> outMaterials{};
       
    for (auto& mat : materials) {
        Material targetMat;

        if (!mat.albedoTexture.empty())
            targetMat.albedoTexture = createTexture(device, assets, targetScene, mat.albedoTexture);
        else
            targetMat.albedoTexture = createTexture(device, assets, targetScene, DecodedTexture("assets/textures/whiteTexture.jpg"));

        if (!mat.normalTexture.empty())
            targetMat.normalTexture = createTexture(device, assets, targetScene, mat.normalTexture, false);

        if (!mat.metallicRoughnessTexture.empty())
            targetMat.metallicRoughnessTexture = createTexture(device, assets, targetScene, mat.metallicRoughnessTexture, false);

        if (!mat.occlusionTexture.empty())
            targetMat.occlusionTexture = createTexture(device, assets, targetScene, mat.occlusionTexture, false);

        if (!mat.emissiveTexture.empty())
            targetMat.emissiveTexture = createTexture(device, assets, targetScene, mat.emissiveTexture);

        targetMat.metallic = mat.metallic;
        targetMat.roughness = mat.roughness;
        targetMat.baseColorFactor = mat.baseColorFactor;
        targetMat.emissiveFactor = mat.emissiveFactor;
        targetMat.alphaMask = mat.alphaMask;
        targetMat.alphaCutoff = mat.alphaCutoff;

        outMaterials.push_back(targetMat);
    }

    return outMaterials;
}
