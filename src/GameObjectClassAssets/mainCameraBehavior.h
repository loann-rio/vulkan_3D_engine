#pragma once

#include "../base/Input.h"
#include "../objects/GameObject.h"
#include "../assetManager/AssetManager.h"
#include "../base/Device.h"

class mainCameraBehavior : public GameObjectBehavior {
	//REGISTER_BEHAVIOR(mainCameraBehavior);

public:
	mainCameraBehavior(Device& device) : device{ device } {}

	void setup(Device& device, AssetManager& assetManager, GameObject& object) override {}
    void loop(Device& device, Input& input, AssetManager& assetManager, GameObject& object);
private:
    struct KeyMappings {
        int moveLeft = GLFW_KEY_A;
        int moveRight = GLFW_KEY_D;
        int moveForward = GLFW_KEY_W;
        int moveBackward = GLFW_KEY_S;
        int moveUp = GLFW_KEY_E;
        int moveDown = GLFW_KEY_Q;
        int lookLeft = GLFW_KEY_LEFT;
        int lookRight = GLFW_KEY_RIGHT;
        int lookUp = GLFW_KEY_UP;
        int lookDown = GLFW_KEY_DOWN;
    };

    KeyMappings keys{};
    float sensiMove{ 5.0f };
    float sensiLook{ 1.5f };

    Device& device;
};
