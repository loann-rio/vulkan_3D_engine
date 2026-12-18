#pragma once

#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <string>
#include <array>
#include <unordered_map>
#include <cstdint>

class Input
{
public:
	struct ButtonState {
		bool down = false;
		bool pressed = false;
		bool released = false;
	};

	Input(GLFWwindow* window);
	~Input();

	void beginFrame(float dt);

	ButtonState getKeyState(uint16_t key);
	ButtonState getButtonState(uint16_t button);
	glm::vec2 getMousePos();
	glm::vec2 getMousescroll();
	std::u32string getText();

	Input(const Input&) = delete;
	Input& operator=(const Input&) = delete;

	float deltaTime = 0.0f;
	
private:

	static constexpr int KEY_COUNT = GLFW_KEY_LAST + 1;
	static constexpr int MOUSE_COUNT = GLFW_MOUSE_BUTTON_LAST + 1;

	glm::vec2 mousePos{ 0.f };
	glm::vec2 mouseDeltaAcc{ 0.f };
	glm::vec2 scrollAcc{ 0.f };

	std::u32string text;

	std::array<ButtonState, KEY_COUNT> keys{};
	std::array<ButtonState, MOUSE_COUNT> mouseButtons{};

	bool firstMouseEvent = false;

	static void saveButtonState(ButtonState& currentState, bool action);

	static void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
	static void mouseButtonCallback(GLFWwindow* window, int button, int action, int mods);
	static void cursorPosCallback(GLFWwindow* window, double x, double y);
	static void scrollCallback(GLFWwindow* window, double xoffset, double yoffset);
	static void charCallback(GLFWwindow* window, unsigned int codepoint);
	static void focusCallback(GLFWwindow* window, int focused);
	static void cursorEnterCallback(GLFWwindow* window, int entered);

	static Input* fromWindow(GLFWwindow* window);

	static bool imguiReady();

	GLFWwindow* window;
	static std::unordered_map<GLFWwindow*, Input*> instances;
};