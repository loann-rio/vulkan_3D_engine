#pragma once

#include "../base/Input.h"
#include "../objects/GameObject.h"
#include "../assetManager/AssetManager.h"

class mainLightBehavior : public GameObjectBehavior {
	void setup(Device& device, AssetManager& assetManager, GameObject& object) override {}


	void loop(Device& device, Input& input, AssetManager& assetManager, GameObject& object) override {
		auto* camera = assetManager.gameObject().findByName("mainCamera");
		object.transform.translation.x = camera->transform.translation.x;
		object.transform.translation.z = camera->transform.translation.z;
	}
};
