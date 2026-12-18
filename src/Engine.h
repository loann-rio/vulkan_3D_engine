#pragma once

#include "base/Window.h"
#include "base/Device.h"
#include "base/Input.h"
#include "render/Renderer.h"
#include "objects/objectManager.h"

#include "assetManager/AssetManager.h"


class Engine
{
public:
	static constexpr int WIDTH = 1600;
	static constexpr int HEIGHT = 1200;

	Engine();
	~Engine() {};

	Engine(const Engine&) = delete;
	Engine& operator=(const Engine&) = delete;

	void run();

private:

	Window window{ WIDTH, HEIGHT, "vulkan engine" };
	Device device{ window };
	AssetManager assetManager{};
	ObjectManager objectManager{ device, assetManager };
	Renderer renderer{ window, device, assetManager, objectManager };
	Input input{ window.getGLFWwindow() };
};
