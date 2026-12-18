#pragma once

#include "../base/Input.h"
#include "../base/Device.h"
#include "../assetManager/AssetManager.h"
#include "../objects/GameObject.h"
#include <cstdint>

class PlayerBehavior : public GameObjectBehavior
{
public:
	REGISTER_BEHAVIOR(PlayerBehavior);

	PlayerBehavior(Device& device) : device{ device } {}

	void setup(Device& device, AssetManager& assetManager, GameObject& object) override {}
	void loop(Device& device, Input& input, AssetManager& assetManager, GameObject& object) override;

private:

    enum Animation : uint32_t {
        T_POSE = 0, //
        CROUCH_WALK = 1, //3
        CROUCH_IDLE = 2,
        IDLE = 9,
        JOG = 13,
        JUMP_LAND = 14,
        JUMP_LOOP = 15,
        JUMP_START = 16,
        SPRINT = 36,
        WALK = 42,
    };

    struct KeyMappings {
        int moveForward = GLFW_KEY_W;
        int moveBackward = GLFW_KEY_S;
        int moveLeft = GLFW_KEY_A;
        int moveRight = GLFW_KEY_D;
        int sprint = GLFW_KEY_LEFT_SHIFT;
        int walk = GLFW_KEY_LEFT_ALT;
        int crouch = GLFW_KEY_C;
        int jump = GLFW_KEY_SPACE;
        int lookLeft = GLFW_KEY_LEFT;
        int lookRight = GLFW_KEY_RIGHT;
        int lookUp = GLFW_KEY_UP;
        int lookDown = GLFW_KEY_DOWN;
    } keys{};

    Animation currentAnimation = Animation::T_POSE;

    void playAnimation(GameObjectModel& model, Animation animation, bool loop = true);

    GameObject* camera = nullptr;
    std::string cameraName = "mainCamera";

    float yaw = 0.f;
    float pitch = -0.3f;
    float cameraDistance = 4.f;
    float cameraHeight = 0.75f;
    float mouseSensitivity = 0.005f;
    float lookSpeed = 1.5f;
    float zoomSpeed = 0.5f;
    glm::vec2 lastMousePos{ 0.f };

    // movement
    float walkSpeed = 1.5f;
    float jogSpeed = 4.f;
    float sprintSpeed = 7.f;
    float crouchSpeed = 1.2f;
    float turnSpeed = 10.f;

    // jump
    float jumpSpeed = 5.f;
    float gravity = 15.f;
    float verticalVelocity = 0.f;
    float groundHeight = 0.f;
    bool grounded = true;


	Device& device;
};