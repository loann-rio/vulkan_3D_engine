#pragma once

#include "../objects/objectManager.h"
#include "../base/Input.h"

class Test : public GameObjectBehavior {
	void setup(Device& device, AssetManager& AssetManager, GameObject& object) override {}
	void loop(Device& device, Input& input, AssetManager& AssetManager, GameObject& object) override {}
};
