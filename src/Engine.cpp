#include "Engine.h"

// local
#include "base/Buffer.h"
#include "base/Frame_info.h"
#include "render/Camera.h"
#include "render/RenderPasses/DepthPass.h"
#include "objects/GameObject.h"
#include "objects/objectManager.h"

// glm
#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>
#include <glm/fwd.hpp>

// std
#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <iostream>
#include <vector>
#include <GLFW/glfw3.h>
#include <utility>

Engine::Engine() { 
    objectManager.loadHardcodedObjects(); 
    renderer.generateSkybox("assets/skybox/citrus_orchard_puresky_4k.hdr", "testSkybox", objectManager);
}


void Engine::run()
{
    GlobalUbo ubo{};
    SpotLightUbo spotLightUbo{};
    TerrainUbo terrainUbo{};

    auto currentTime = std::chrono::high_resolution_clock::now();
	float frameTime = 0.1f;

    auto* textureObject = dynamic_cast<GameObjectModel*>(assetManager.gameObject().findByName("cubemap1"));

    device.waitQueueIdle(device.presentQueue());
	while (!window.shouldClose())
	{   
        input.beginFrame(frameTime);
		glfwPollEvents();

        // add loaded async model to gameObjectmap 
        objectManager.updateObjectManager();

        // calculate frame time
        auto newTime = std::chrono::high_resolution_clock::now();
        frameTime = std::chrono::duration<float, std::chrono::seconds::period>(newTime - currentTime).count();
        currentTime = newTime;

        int frameIndex = renderer.getFrameIndex();

        assetManager.gameObject().update(assetManager.threads(), input, frameTime);        

        GameObjectCamera* camera = dynamic_cast<GameObjectCamera*>(assetManager.gameObject().findByName(objectManager.mainCamera));

        if (!camera) {
            auto newCamera = GameObjectFactory::createGameObject<GameObjectCamera>(device, assetManager);
            newCamera->setName("mainCamera");
            camera = dynamic_cast<GameObjectCamera*>(assetManager.gameObject(objectManager.currentScene).add(std::move(newCamera)));
            camera->setAttachedClass(GameObjectBehavior::createBehaviorFromType("mainCameraBehavior", device));
        }

        {
            camera->updateCameraView();

            if (camera->camera->aspectRatio != renderer.getAspectRatio()) {
                std::cout << "wrong aspect ratio \n";
                camera->camera->setPerspectiveProjection(renderer.getAspectRatio());
            }

            ubo.projection = camera->camera->getProjection();
            ubo.view = camera->camera->getView();
            ubo.lightPos = glm::vec3(camera->getTransformMat()[3]);
        }

        {
            std::vector<GameObjectPointLight*> pointLigths = assetManager.gameObject().getByType<GameObjectPointLight>();

            uint16_t i = 0;
            for (auto lightObj : pointLigths) {
                if (lightObj->transform.color.w)
                    ubo.pointLights[i++] = PointLight{ glm::vec4(lightObj->transform.translation, lightObj->transform.scale.x), lightObj->transform.color };
                if (i >= MAX_LIGHT) break;
            }
            ubo.numLights = i;
        }

        renderer.waitForFrame();

        renderer.uboBuffers[frameIndex]->writeToBuffer(&ubo); 
        renderer.uboBuffers[frameIndex]->flush();

        std::vector<std::array<FrustumPlane, 6>> frustrumPlanesList;
        // update spotLight
        {
            uint16_t i = 0; 
            std::vector<GameObjectSpotLight*> spotLigths = assetManager.gameObject().getByType<GameObjectSpotLight>();
            for (auto lightObj : spotLigths) {
                if (lightObj->transform.color.w != 0)
                    spotLightUbo.spotLight[i++] = lightObj->getSpotLightInfo(true);

                lightObj->camera->updateFrustrumPlanes();
                frustrumPlanesList.push_back(lightObj->getFrustumPlanes());
                if (i >= DepthPass::MAX_DEPTH_RENDER_COUNT) break;
            }
            spotLightUbo.numLights = i;

            renderer.shadowUboBuffer[frameIndex]->writeToBuffer(&spotLightUbo);
            renderer.shadowUboBuffer[frameIndex]->flush();
        }

        FrameInfo frameInfo{};
        frameInfo.frameIndex = frameIndex;
        frameInfo.frameTime = frameTime;
        frameInfo.spotLightCount = spotLightUbo.numLights;
        frameInfo.cameraPos = camera->transform.translation;
        frameInfo.viewHeight = (float)window.getExtent().height;
        frameInfo.fov = camera->getFov();
        frameInfo.listGameObjects = assetManager.gameObject().getByType<GameObjectModel>();
        frameInfo.listFrustrumPlanes = frustrumPlanesList;
        frameInfo.mainCameraFrustrumPlanes = camera->getFrustumPlanes();

        renderer.renderFrame(frameInfo, objectManager);
	}

    device.waitQueueIdle(device.presentQueue());
}
