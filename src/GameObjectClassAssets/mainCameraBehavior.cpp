#include "mainCameraBehavior.h"

void mainCameraBehavior::loop(Device& device, Input& input, AssetManager& assetManager, GameObject& object)
{
	glm::vec3 rotate{ 0 };
	if (input.getKeyState(keys.lookRight).down) rotate.y += 1.f;
	if (input.getKeyState(keys.lookLeft).down) rotate.y -= 1.f;

	if (input.getKeyState(keys.lookUp).down) rotate.x += 1.f;
	if (input.getKeyState(keys.lookDown).down) rotate.x -= 1.f;

	if (glm::dot(rotate, rotate) > std::numeric_limits<float>::epsilon()) {
		object.transform.rotation += sensiLook * input.deltaTime * glm::normalize(rotate);
	}

	object.transform.rotation.x = glm::clamp(object.transform.rotation.x, -1.5f, 1.5f);
	object.transform.rotation.y = glm::mod(object.transform.rotation.y, glm::two_pi<float>());

	float yaw = object.transform.rotation.y;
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
		object.transform.translation += sensiMove * input.deltaTime * glm::normalize(moveDir);
	}
}
