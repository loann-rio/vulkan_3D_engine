#include "objectManager.h"

#include "../model/preBuild.h"
#include "../model/ModelBuilder.h"
#include "../model/ModelAsset.h"

#include "../Textures/TextureObject.h"
#include "../Textures/TextureBuilder.h"

#include "../assetManager/AssetManager.h"
#include "../assetManager/ModelManager.h"

#include "../base/descriptors.h"
#include "../base/Device.h"
#include "../base/Swap_chain.h"

#include "../Scene/SceneLoader.h"

#include "GameObject.h"

#include <utility>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#include <vulkan/vulkan_core.h>

void ObjectManager::loadHardcodedObjects()
{

    if (true)
    {
        TextureBuilder textureBuilder(device);
        auto texture = assetManager.textures().create(textureBuilder.fromFile("assets/skybox/cubemap_space.ktx").asCubemap(), assetManager.threads());
        
        ModelBuilder builder(device, assetManager);
        ModelManager::ModelID modelId = assetManager.models().create(builder.fromFile("assets/model/cube.obj").withTexture(texture), assetManager.threads());

        if (modelId)
        {
            auto gameObject = GameObjectFactory::createGameObject<GameObjectModel>(device, assetManager);
            gameObject->setName("cubemap");
            gameObject->setModelType(ModelType::OBJ_MODEL);
            gameObject->setModelSubType(ModelSubType::SKYBOX);
            gameObject->setModel(modelId);
            gameObject->saveable = false;
            gameObject->show = false;
            assetManager.gameObject().add(std::move(gameObject));
        }
    }

    if (true)
    {
        std::vector<ModelInstance> instances;
        for (int x = 0; x < 64; x++) {
            for (int z = 0; z < 64; z++) {
                ModelInstance instance;
                instance.position = { x / 5.f - 15.f, 0.0f, z / 5.f - 15.f, 1.f };
                instance.rotation = { 0.0f, static_cast<float>(rand() % 360), 0.0f, 0.0f };
                instance.scale = { 1.f, 1.f, 1.f, 1.f };
                instances.push_back(instance);
            }
        }

        auto texture = assetManager.textures().create(TextureBuilder(device).fromFile("assets/textures/whiteTexture.jpg"), assetManager.threads());
        auto textureGrass = assetManager.textures().create(TextureBuilder(device).fromFile("assets/textures/GrassBillboard.png"), assetManager.threads());

        ModelManager::ModelID grassLod1 = assetManager.models().create(ModelBuilder(device, assetManager).fromFile("assets/model/grassLOD/grassLod1.obj").withShadow(false).withTexture(texture), assetManager.threads());
        ModelManager::ModelID grassLod2 = assetManager.models().create(ModelBuilder(device, assetManager).fromFile("assets/model/grassLOD/grassLod2.obj").withShadow(false).withTexture(texture), assetManager.threads());
        ModelManager::ModelID grassLod3 = assetManager.models().create(ModelBuilder(device, assetManager).fromFile("assets/model/grassLOD/grassLod3.obj").withShadow(false).withTexture(texture), assetManager.threads());
        ModelManager::ModelID grassLod4 = assetManager.models().create(ModelBuilder(device, assetManager).fromFile("assets/model/grassLOD/grassLod4.obj").withShadow(false).withTexture(textureGrass), assetManager.threads());

        auto gameObject = GameObjectFactory::createGameObject<GameObjectModel>(device, assetManager);
        gameObject->setName("grass");
        gameObject->setModelType(ModelType::OBJ_MODEL);
        gameObject->setModel({ grassLod1, grassLod2, grassLod3, grassLod4 });
        gameObject->saveable = false;
        gameObject->setMultipleInstances(instances);
        gameObject->transform.translation = { 12.f, 0.f, 12.f };
		gameObject->createInstanceComputeDescriptorSets(*globalPool);
        assetManager.gameObject().add(std::move(gameObject));


        ComputeObject computeGrass{
            true,
            (instances.size() + 255) / 255, 
            1, 
            1,
            instances.size(),
            dynamic_cast<GameObjectModel*>(assetManager.gameObject().findByName("grass"))
        };

        computeList.push_back(computeGrass);
    }

    {
        ModelBuilder builder(device, assetManager);
        ModelManager::ModelID id = assetManager.models(currentScene).create(builder.fromFile("assets/model/2.0/DamagedHelmet/glTF/DamagedHelmet.gltf"), assetManager.threads());

        if (id)
        {
            auto gameObject = GameObjectFactory::createGameObject<GameObjectModel>(device, assetManager);
            gameObject->setName("testModelBuilder");
            gameObject->setModelType(ModelType::GLTF_MODEL);
            gameObject->setModel(id);
            gameObject->transform.rotation.x = 3.141592f;
            gameObject->transform.rotation.y = 15;
            gameObject->transform.translation = { 0, 0.2f, 8 };
            gameObject->saveable = false;
            gameObject->createPoseResources(*globalPool);

            assetManager.gameObject().add(std::move(gameObject));

        }
    }

    {
        ModelBuilder builder(device, assetManager);
        ModelManager::ModelID id = assetManager.models().create(builder.fromFile("assets/model/people/UAL1_Standard.glb"), assetManager.threads());

        if (id)
        {

            //auto behavior = GameObjectBehavior::createBehaviorFromType("PlayerBehavior", device);

            auto gameObject = GameObjectFactory::createGameObject<GameObjectModel>(device, assetManager);
            gameObject->setName("player");
            //gameObject->setAttachedClass(std::move(behavior));
            gameObject->setModelType(ModelType::GLTF_MODEL);
            gameObject->setModel(id);
            gameObject->transform.rotation = { 0.33f, 0.f, 3.141592f };
            gameObject->transform.translation = { 0.33f, 2.6f, -4.2f };
            //gameObject->saveable = false;
            gameObject->createPoseResources(*globalPool);

            auto* obj = assetManager.gameObject(currentScene).add(std::move(gameObject));

            // player camera -> child of player

            auto cameraObject = GameObjectFactory::createGameObject<GameObjectCamera>(device, assetManager, 0.5f, 1.f, 0.1f, 100.f);
            cameraObject->setName("player camera");
            cameraObject->transform.translation = { 1, -1, 1 };
            cameraObject->saveable = false;
            cameraObject->setParent(obj);
            assetManager.gameObject(currentScene).add(std::move(cameraObject));
        }
    }

    /* {
        auto behavior = GameObjectBehavior::createBehaviorFromType("ChunkManager", device);
		auto gameObject = GameObjectFactory::createGameObject<GameObject>(device);
		gameObject->setName("terrainGenerator");
		gameObject->setAttachedClass(std::move(behavior));
		gameObject->saveable = false;
		pushGameObject(std::move(gameObject));
    }*/

}

void ObjectManager::createPrimitive(PrimitivesModelType type, int detail, TransformComponent transform, const std::string& name, const std::string& filePathTexture, const std::string& targetScene)
{
    auto gameObject = GameObjectFactory::createGameObject<GameObjectModel>(device, assetManager);
    gameObject->transform = transform; 
    gameObject->setName(name.empty() ? "primitive_" + std::to_string(gameObject->getId()) : name);
	gameObject->setModelType(ModelType::OBJ_MODEL);
    gameObject->setPrimitivesModelType(type);
	gameObject->primitiveLOD = detail;
	gameObject->texturePath = filePathTexture;

    gameObject->createPoseResources(*globalPool);
    gameObject->show = true;
        
    ModelManager::ModelID modelID = 0;
    std::string scene = targetScene;

    switch (type) {
    case PrimitivesModelType::PLANE:
        modelID = PrebuiltModel::createPlane(
            this->device,
            this->assetManager,
            scene,
            detail,
            1,
            { 1, 1, 1 },
            filePathTexture.empty() ? "assets/textures/whiteTexture.jpg" : filePathTexture,
            20
        );
        break;
    case PrimitivesModelType::CUBE:
    case PrimitivesModelType::SPHERE:
    case PrimitivesModelType::CYLINDER:
    case PrimitivesModelType::CONE:
    default:
        std::cerr << "Unknown primitive type\n";
        break;
    }

    gameObject->setModel(modelID);
    assetManager.gameObject(targetScene).add(std::move(gameObject));
}

    /////// add objects ///////

void ObjectManager::updateObjectManager()
{
    auto uploadedModels = assetManager.uploadPendingAssets(device);
    for (std::unique_ptr<ModelManager::UploadedModel>& model : uploadedModels) {
        if (!createDescriptorSet(model->model, model->targetScene))
            modelsWithPendingTextures.push_back({ model->key, model->targetScene, Swap_chain::MAX_FRAMES_IN_FLIGHT });

        for (auto* gameObject : assetManager.gameObject(model->targetScene).getByType<GameObjectModel>()) {
            if (
                !gameObject->lodModelAssets.empty() &&
                gameObject->lodModelAssets[0] == model->key &&
                gameObject->getPoseDescriptorSet(0) == VK_NULL_HANDLE
            )
                gameObject->createPoseResources(*globalPool, model->targetScene);
        }
    }

    // switch scene if requested
   
    if (newSceneName.size()) {
        assetManager.switchScene(newSceneName);
        currentScene = newSceneName;
        newSceneName = "";
    }
}

void ObjectManager::loadObject(Device& device, AssetManager& assets, ModelType type, const std::string& filePath, TransformComponent transform, const std::string& name, const std::string& targetScene, const std::string& filePathTexture)
{
    auto gameObject = GameObjectFactory::createGameObject<GameObjectModel>(device, assets);
    gameObject->transform = transform;  
    gameObject->setName(name.empty() ? filePath : name); 

    gameObject->modelPath = filePath;
    gameObject->texturePath = filePathTexture;
    
    gameObject->setModelType(type);

    ModelBuilder builder(device, assets);

    if (!filePathTexture.empty()) {
        TextureBuilder textureBuilder(device);
        auto texture = assets.textures(targetScene).create(textureBuilder.fromFile(filePathTexture), assets.threads());
        builder.withTexture(texture);
    }

    ModelManager::ModelID modelId = assets.models(targetScene).create(builder.fromFile(filePath), assets.threads());

    gameObject->setModel(modelId);
    gameObject->createPoseResources(*globalPool);
    gameObject->show = true;

    gameObject->setup();
    assets.gameObject(targetScene).add(std::move(gameObject));
}

ObjectManager::ObjectManager(Device& device, AssetManager& assetManager) : device{ device }, assetManager{ assetManager }
{
    globalPool = DescriptorPool::Builder(device)
        .setMaxSets(Swap_chain::MAX_FRAMES_IN_FLIGHT * 320)
        .addPoolSize(VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, Swap_chain::MAX_FRAMES_IN_FLIGHT * 640)
        .addPoolSize(VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, Swap_chain::MAX_FRAMES_IN_FLIGHT * 640)
        .addPoolSize(VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, Swap_chain::MAX_FRAMES_IN_FLIGHT * 640)
        .build();

    gltfTextureSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT, MAX_MODEL_TEXTURES)
        .addBinding(1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_SHADER_STAGE_FRAGMENT_BIT)
        .build();

    objTextureSetLayout = DescriptorSetLayout::Builder(device)
        .addBinding(0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, VK_SHADER_STAGE_FRAGMENT_BIT)
        .build();

    whiteTexture      = assetManager.textures("fix_elements").createNow(TextureBuilder(device).fromCharBuffer({ 255, 255, 255, 255 }, 1, 1, 4, 1));
    flatNormalTexture = assetManager.textures("fix_elements").createNow(TextureBuilder(device).withSRGB(false).fromCharBuffer({ 128, 128, 255, 255 }, 1, 1, 4, 1));
    blackTexture      = assetManager.textures("fix_elements").createNow(TextureBuilder(device).fromCharBuffer({ 0, 0, 0, 255 }, 1, 1, 4, 1));

    assetManager.createNewScene(currentScene);
    assetManager.switchScene(currentScene);
    SceneLoader{ device, assetManager, *this }.load(currentScene);
};

bool ObjectManager::createDescriptorSet(ModelAsset* model, const std::string& targetScene, int frameIndex)
{

    auto& mesh = model->mesh;
    bool allTexturesReady = true;

    if (mesh.materialBuffer) {
        auto& textures  = assetManager.textures(targetScene);
        auto& fallbacks = assetManager.textures("fix_elements");

        std::vector<VkDescriptorImageInfo> texturesInfo(MAX_MODEL_TEXTURES, fallbacks.get(whiteTexture)->getImageInfo());
        for (size_t i = 0; i < mesh.textures.size(); i++)
        {
            auto* texture = textures.get(mesh.textures[i]);
            if (texture) {
                texturesInfo[i] = texture->getImageInfo();
                continue;
            }

            if (textures.isPending(mesh.textures[i]))
                allTexturesReady = false;

            uint64_t fallback = whiteTexture;
            for (auto& material : mesh.materials) {
                if (material.normalTexture == mesh.textures[i])   fallback = flatNormalTexture;
                if (material.emissiveTexture == mesh.textures[i]) fallback = blackTexture;
            }
            texturesInfo[i] = fallbacks.get(fallback)->getImageInfo();
        }

        VkDescriptorBufferInfo materialBufferInfo = mesh.materialBuffer->descriptorInfo();

        mesh.descriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT);
        for (int i = 0; i < mesh.descriptorSet.size(); i++)
        {
            if (frameIndex >= 0 && i != frameIndex)
                continue;

            DescriptorWriter writer(*gltfTextureSetLayout, *globalPool);
            writer.writeImage(0, texturesInfo.data(), MAX_MODEL_TEXTURES)
                  .writeBuffer(1, &materialBufferInfo);

            if (frameIndex >= 0)
                writer.overwrite(mesh.descriptorSet[i]);
            else
                writer.build(mesh.descriptorSet[i]);
        }
        return allTexturesReady;
    }

    for (auto& material : mesh.materials)
    {
        material.descriptorSet.resize(Swap_chain::MAX_FRAMES_IN_FLIGHT * mesh.materials.size());
        for (int i = 0; i < material.descriptorSet.size(); i++)
        {
            if (frameIndex >= 0 && i != frameIndex)
                continue;

            auto* texture  = assetManager.textures(targetScene).get(material.albedoTexture);
            auto imageInfo = texture ? texture->getImageInfo() : assetManager.textures("fix_elements").get(whiteTexture)->getImageInfo();

            if (assetManager.textures(targetScene).isPending(material.albedoTexture))
                allTexturesReady = false;

            DescriptorWriter writer(*objTextureSetLayout, *globalPool);
            writer.writeImage(0, &imageInfo);

            if (frameIndex >= 0)
                writer.overwrite(material.descriptorSet[i]);
            else
                writer.build(material.descriptorSet[i]);
        }
    }

    return allTexturesReady;
}

void ObjectManager::updatePendingTextures(int frameIndex)
{
    for (auto it = modelsWithPendingTextures.begin(); it != modelsWithPendingTextures.end(); )
    {
        ModelAsset* model = assetManager.models(it->targetScene).get(it->modelId);
        if (!model) {
            it = modelsWithPendingTextures.erase(it);
            continue;
        }

        if (createDescriptorSet(model, it->targetScene, frameIndex))
            it->framesToUpdate--;
        else
            it->framesToUpdate = Swap_chain::MAX_FRAMES_IN_FLIGHT;

        if (it->framesToUpdate == 0)
            it = modelsWithPendingTextures.erase(it);
        else
            ++it;
    }
}
