#include "PlayerBehavior.h"

#include "../assetManager/AssetManager.h"
#include "../base/Device.h"
#include "../base/Input.h"
#include "../objects/GameObject.h"

void PlayerBehavior::loop(Device& device, Input& input, AssetManager& assetManager, GameObject& object)
{
	auto model = dynamic_cast<GameObjectModel*>(&object);
	if (!model->hasModel) return;
	
	if (input.getButtonState(GLFW_KEY_Z).pressed)
	{
		model->animator.play(static_cast<uint32_t>(12), true);
	}

	if (input.getButtonState(GLFW_KEY_Z).released)
	{
		model->animator.stop();
	}




}
