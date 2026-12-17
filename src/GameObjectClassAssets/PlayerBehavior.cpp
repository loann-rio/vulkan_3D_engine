#include "PlayerBehavior.h"

#include "../assetManager/AssetManager.h"
#include "../base/Device.h"
#include "../base/Input.h"
#include "../objects/GameObject.h"

#include <glm/gtc/constants.hpp>
#include <cmath>
#include <limits>
#include <GLFW/glfw3.h>

void PlayerBehavior::loop(Device& device, Input& input, AssetManager& assetManager, GameObject& object)
{
    auto model = dynamic_cast<GameObjectModel*>(&object);
    if (!model || !model->hasModel) return;

    if (!camera) {
        camera = assetManager.gameObject().findByName(cameraName);
        if (!camera) return;

        yaw = camera->transform.rotation.y;
        groundHeight = object.transform.translation.y;
        lastMousePos = input.getMousePos();
    }

    const float dt = input.deltaTime;

    // camera orbit
    glm::vec2 mousePos = input.getMousePos();
    glm::vec2 mouseDelta = mousePos - lastMousePos;
    lastMousePos = mousePos;

    if (input.getButtonState(GLFW_MOUSE_BUTTON_RIGHT).down) {
        yaw += mouseDelta.x * mouseSensitivity;
        pitch -= mouseDelta.y * mouseSensitivity;
    }

    if (input.getKeyState(keys.lookRight).down) yaw += lookSpeed * dt;
    if (input.getKeyState(keys.lookLeft).down) yaw -= lookSpeed * dt;
    if (input.getKeyState(keys.lookUp).down) pitch += lookSpeed * dt;
    if (input.getKeyState(keys.lookDown).down) pitch -= lookSpeed * dt;

    pitch = glm::clamp(pitch, -1.2f, 0.5f);
    yaw = glm::mod(yaw, glm::two_pi<float>());

    cameraDistance = glm::clamp(cameraDistance - input.getMousescroll().y * zoomSpeed, 2.f, 10.f);

    // movement relative to camera
    const glm::vec3 forwardDir{ sin(yaw), 0.f, cos(yaw) };
    const glm::vec3 rightDir{ forwardDir.z, 0.f, -forwardDir.x };

    glm::vec3 moveDir{ 0.f };
    if (input.getKeyState(keys.moveForward).down) moveDir += forwardDir;
    if (input.getKeyState(keys.moveBackward).down) moveDir -= forwardDir;
    if (input.getKeyState(keys.moveRight).down) moveDir += rightDir;
    if (input.getKeyState(keys.moveLeft).down) moveDir -= rightDir;

    const bool moving = glm::dot(moveDir, moveDir) > std::numeric_limits<float>::epsilon();
    const bool crouching = input.getKeyState(keys.crouch).down;
    const bool sprinting = !crouching && input.getKeyState(keys.sprint).down;
    const bool walking = !crouching && !sprinting && input.getKeyState(keys.walk).down;

    if (moving) {
        float speed = jogSpeed;
        if (crouching) speed = crouchSpeed;
        else if (sprinting) speed = sprintSpeed;
        else if (walking) speed = walkSpeed;

        moveDir = glm::normalize(moveDir);
        object.transform.translation += speed * dt * moveDir;

        float targetYaw = atan2(moveDir.x, moveDir.z);
        float diff = glm::mod(targetYaw - object.transform.rotation.y + glm::pi<float>(), glm::two_pi<float>()) - glm::pi<float>();
        object.transform.rotation.y += diff * glm::min(1.f, turnSpeed * dt);
    }

    // jump (up is -Y)
    if (grounded && input.getKeyState(keys.jump).pressed) {
        verticalVelocity = -jumpSpeed;
        grounded = false;
        playAnimation(*model, JUMP_START, false);
    }

    if (!grounded) {
        verticalVelocity += gravity * dt;
        object.transform.translation.y += verticalVelocity * dt;

        if (object.transform.translation.y >= groundHeight) {
            object.transform.translation.y = groundHeight;
            verticalVelocity = 0.f;
            grounded = true;
            playAnimation(*model, JUMP_LAND, false);
        }
    }

    // animation
    const bool landing = currentAnimation == JUMP_LAND && model->animator.isPlaying();

    if (!grounded) {
        if (currentAnimation == JUMP_START && !model->animator.isPlaying()) playAnimation(*model, JUMP_LOOP);
    }
    else if (!landing || moving) {
        if (crouching)       playAnimation(*model, moving ? CROUCH_WALK : CROUCH_IDLE);
        else if (!moving)    playAnimation(*model, IDLE);
        else if (sprinting)  playAnimation(*model, SPRINT);
        else if (walking)    playAnimation(*model, WALK);
        else                 playAnimation(*model, JOG);
    }

    // third person camera
    const glm::vec3 target = object.transform.translation + glm::vec3{ 0.f, -cameraHeight, 0.f };
    const glm::vec3 viewDir{ sin(yaw) * cos(pitch), -sin(pitch), cos(yaw) * cos(pitch) };

    camera->transform.translation = target - viewDir * cameraDistance;
    camera->transform.rotation = { pitch, yaw, 0.f };
}

void PlayerBehavior::playAnimation(GameObjectModel& model, Animation animation, bool loop)
{
    if (animation == currentAnimation) return;

    model.animator.play(animation + 2, loop);
    currentAnimation = animation;
}
