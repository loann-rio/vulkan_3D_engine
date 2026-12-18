#pragma once


#define GLFW_INCLUDE_VULKAN
#include <GLFW/glfw3.h>

#include <string>
#include <vulkan/vulkan_core.h>

#pragma comment (lib, "User32.lib")
#pragma comment (lib, "Shell32.lib")
#pragma comment (lib, "Gdi32.lib")


class Window
{
private:

	void initWindow();
	static void frameBufferResizeCallBack(GLFWwindow *window, int width, int height);

	int width;
	int height;
	bool frameBufferResized = false;

	std::string windowName;
	GLFWwindow* window;

	std::string windowConfigPath = "config/windowConfig.json";

public:
	Window(int w, int h, std::string n);
	~Window();

	Window(const Window&) = delete;
	Window& operator=(const Window&) = delete;

	bool shouldClose() { return glfwWindowShouldClose(window); }
	VkExtent2D getExtent() { return { static_cast<uint32_t>(width),  static_cast<uint32_t>(height) }; }

	void createWindowSurface(VkInstance instance, VkSurfaceKHR* surface);

	bool wasWindowResized() const { return frameBufferResized; }
	void resetWindowResizedFlag() { frameBufferResized = false; }
	GLFWwindow* getGLFWwindow() const { return window; }
};

