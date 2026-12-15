#pragma once

#include "../objects/objectManager.h"
#include "../objects/GameObject.h"
#include "../base/Frame_info.h"
#include "../base/Device.h"

#define _CRT_SECURE_NO_WARNINGS 
#include <vector>
#include <string>
#include <GLFW/glfw3.h>
#include <vulkan/vulkan_core.h>

class BasicUI
{
public:
	BasicUI(Device& device, AssetManager& assets, GLFWwindow* window, VkRenderPass renderPass);
	~BasicUI();

	void drawUI(VkCommandBuffer commandBuffer, ObjectManager* manager, float frameTime);

	bool isWindowSelected = false; 
private:

	void gameObjectWindow(GameObject* gameObject, ObjectManager* manager); 
	void objectSelectionWindow(std::vector<std::string> listObjectsName, ObjectManager* manager, float frameTime);
	void terrainUboWindow(TerrainUbo& terrainUbo);

	void createObjWindow(ObjectManager* manager);
	void createGLTFWindow(ObjectManager* manager);
	void createSkyboxWindow(ObjectManager* manager);
	void createCameraWindow(ObjectManager* manager, bool isSpotLight);
	void createEmptyObjectWindow(ObjectManager* manager);

	std::string openFileDialog(const char* filter, const char* defaultPath = nullptr);

	VkDescriptorPool imguiPool; 
	Device& device;
	AssetManager& assets;

	std::string selected_object = "";
	std::string selectedScene = "";

	bool show_create_go_window = true; 
	bool show_create_terrain_window = true;
	int selected = -1;


};
