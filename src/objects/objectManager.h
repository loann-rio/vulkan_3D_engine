#pragma once

#include <vector>
#include <cstdint>
#include <memory>
#include <string>
#include <../json.hpp>

using json = nlohmann::json;

class GameObject;
class Device;
class AssetManager;
class ModelAsset;
class DescriptorPool;
class DescriptorSetLayout;
enum class ModelType;
struct TransformComponent;
enum class PrimitivesModelType;

struct ComputeObject {
    bool enable{ false };
    uint32_t groupX{ 1 };
    uint32_t groupY{ 1 };
    uint32_t groupZ{ 1 };
    size_t instanceCount{ 0 };
    GameObject* gameObject;
};

class ObjectManager
{
public:

    ObjectManager(const ObjectManager&) = delete;
    ObjectManager& operator=(const ObjectManager&) = delete;

    ObjectManager(Device& device, AssetManager& assetManager);
    ~ObjectManager() { globalPool = nullptr; }
	
	void loadHardcodedObjects(); 
	void updateObjectManager();

	void createPrimitive(PrimitivesModelType type, int detail, TransformComponent transform, const std::string& name = "", const std::string& filePathTexture = "", const std::string& targetScene = "");

    void loadObject(Device& device, AssetManager& assets, ModelType type, const std::string& filePath, TransformComponent transform, const std::string& name = "", const std::string& targetScene = "", const std::string& filePathTexture = "");

    void requestSwitchScene(std::string newScene) { newSceneName = newScene; }
    DescriptorPool* getPool() const { return globalPool.get(); }

    std::string mainCamera = "mainCamera"; 
    std::string mainSkybox = "cubemap";
    std::string currentScene = "test5";

    bool createDescriptorSet(ModelAsset* model, const std::string& targetScene, int frameIndex = -1);
    void updatePendingTextures(int frameIndex);

    std::vector<ComputeObject> computeList{};

private:
    std::string newSceneName = "";

    Device& device;
    AssetManager& assetManager;

    std::unique_ptr<DescriptorPool> globalPool{};
    std::unique_ptr<DescriptorSetLayout> gltfTextureSetLayout{};
    std::unique_ptr<DescriptorSetLayout> objTextureSetLayout{};

    uint64_t whiteTexture = 0;
    uint64_t flatNormalTexture = 0;
    uint64_t blackTexture = 0;

    struct ModelWithPendingTextures {
        uint64_t modelId;
        std::string targetScene;
        int framesToUpdate;
    };

    std::vector<ModelWithPendingTextures> modelsWithPendingTextures{};
};