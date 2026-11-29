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

    void loadGltfObject(Device& device, AssetManager& assets, const std::string& filePath, TransformComponent transform, const std::string& name = "", const std::string& targetScene = "");
    void loadObjObject(Device& device, AssetManager& assets, const std::string& filePath, const std::string filePathTexture, TransformComponent transform, const std::string& name = "", const std::string& targetScene = "");

    void requestSwitchScene(std::string newScene) { newSceneName = newScene; }
    DescriptorPool* getPool() const { return globalPool.get(); }

    std::string mainCamera = "mainCamera"; 
    std::string mainSkybox = "cubemap";
    std::string currentScene = "test5";

    void createDescriptorSet(ModelAsset* model, const std::string& targetScene);

    std::vector<ComputeObject> computeList{};

private:
    std::string newSceneName = "";

    Device& device;
    AssetManager& assetManager;

    std::unique_ptr<DescriptorPool> globalPool{};    
};