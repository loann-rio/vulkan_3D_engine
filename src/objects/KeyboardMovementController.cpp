#include "KeyboardMovementController.h"

#include <cmath>
#include <limits>
#include <GLFW/glfw3.h>
#include <glm/fwd.hpp>
#include "GameObject.h"
#include "../base/Input.h"

void KeyboardMovementController::moveInPlaneXZ(Input& input, float dt, GameObject* gameObject)
{
	glm::vec3 rotate{ 0 };
	if (input.getKeyState(keys.lookRight).down) rotate.y += 1.f;
	if (input.getKeyState(keys.lookLeft).down) rotate.y -= 1.f;
	
	if (input.getKeyState(keys.lookUp).down) rotate.x += 1.f;
	if (input.getKeyState(keys.lookDown).down) rotate.x -= 1.f;

	if (glm::dot(rotate, rotate) > std::numeric_limits<float>::epsilon()) {
		gameObject->transform.rotation += sensiLook * dt * glm::normalize(rotate);
	}

	gameObject->transform.rotation.x = glm::clamp(gameObject->transform.rotation.x, -1.5f, 1.5f);
	gameObject->transform.rotation.y = glm::mod(gameObject->transform.rotation.y, glm::two_pi<float>());

	float yaw = gameObject->transform.rotation.y;
	const glm::vec3 forwardDir{ sin(yaw), 0.f, cos(yaw) };
	const glm::vec3 rightDir{ forwardDir.z, 0.f, -forwardDir.x };
	const glm::vec3 upDir{ 0.f, -1.f, 0.f };

	glm::vec3 moveDir{ 0.f };
	if (input.getKeyState(keys.moveForward).down) moveDir += forwardDir;
	if (input.getKeyState(keys.moveBackward).down) moveDir -= forwardDir;

	if (input.getKeyState(keys.moveRight).down) moveDir += rightDir;
	if (input.getKeyState(keys.moveLeft).down) moveDir -= rightDir;

	if (input.getKeyState(keys.moveUp).down) moveDir += upDir;
	if (input.getKeyState(keys.moveDown).down) moveDir -= upDir;

	if (glm::dot(moveDir, moveDir) > std::numeric_limits<float>::epsilon()) {
		gameObject->transform.translation += sensiMove * dt * glm::normalize(moveDir);
	}
}
