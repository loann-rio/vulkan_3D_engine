#include "PlayerBehavior.h"

#include "../assetManager/AssetManager.h"
#include "../base/Device.h"
#include "../base/Input.h"
#include "../objects/GameObject.h"
#include <cstdint>

void PlayerBehavior::loop(Device& device, Input& input, AssetManager& assetManager, GameObject& object)
{
	auto model = dynamic_cast<GameObjectModel*>(&object);
	if (!model->hasModel) return;
	
	if (input.getKeyState(GLFW_KEY_W).pressed)
	{
		model->animator.play(static_cast<uint32_t>(1), true);
	}

	if (input.getKeyState(GLFW_KEY_W).released)
	{
		model->animator.stop();
	}
}
