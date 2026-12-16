#include "Input.h"
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/fwd.hpp>

#include <imgui.h>
#include <imgui_impl_glfw.h>

#include <unordered_map>
#include <cstdint>
#include <stdexcept>
#include <string>

std::unordered_map<GLFWwindow*, Input*> Input::instances;

Input::Input(GLFWwindow* window) : window{ window }
{
	instances[window] = this;

	glfwSetKeyCallback(window, keyCallback);
	glfwSetMouseButtonCallback(window, mouseButtonCallback);
	glfwSetCursorPosCallback(window, cursorPosCallback);
	glfwSetScrollCallback(window, scrollCallback);
	glfwSetCharCallback(window, charCallback);
	glfwSetWindowFocusCallback(window, focusCallback);
	glfwSetCursorEnterCallback(window, cursorEnterCallback);
}

Input::~Input()
{
	glfwSetKeyCallback(window, nullptr);
	glfwSetMouseButtonCallback(window, nullptr);
	glfwSetCursorPosCallback(window, nullptr);
	glfwSetScrollCallback(window, nullptr);
	glfwSetCharCallback(window, nullptr);
	glfwSetWindowFocusCallback(window, nullptr);
	glfwSetCursorEnterCallback(window, nullptr);
}

void Input::beginFrame(float dt)
{
	deltaTime = dt;

	for (auto& k : keys) k.pressed = k.released = false;
	for (auto& b : mouseButtons) b.pressed = b.released = false;

	mouseDeltaAcc = glm::vec2{ 0.f };
	scrollAcc = glm::vec2{ 0.f };
	text.clear();
}

Input::ButtonState Input::getKeyState(uint16_t key)
{
	if (key < 0 || key >= KEY_COUNT)
		throw std::runtime_error("key does not exist");

	return keys[key];
}

Input::ButtonState Input::getButtonState(uint16_t button)
{
	if (button < 0 || button >= MOUSE_COUNT)
		throw std::runtime_error("button does not exist");

	return mouseButtons[button];
}

glm::vec2 Input::getMousePos()
{
	return mousePos;
}

glm::vec2 Input::getMousescroll()
{
	return scrollAcc;
}

std::u32string Input::getText()
{
	return text;
}

bool Input::imguiReady()
{
	return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().BackendPlatformUserData != nullptr;
}

void Input::saveButtonState(ButtonState& currentState, bool action)
{
	currentState.pressed = (!currentState.down && action == GLFW_PRESS);
	currentState.released = (currentState.down && action == GLFW_RELEASE);
	currentState.down = (action == GLFW_PRESS);
}

void Input::keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods)
{
	if (imguiReady()) ImGui_ImplGlfw_KeyCallback(window, key, scancode, action, mods);

	Input* input = fromWindow(window);
	if (!input) return;

	if (action == GLFW_REPEAT || key < 0 || key >= KEY_COUNT) return;

	Input::saveButtonState(input->keys[key], action);
	
}

void Input::mouseButtonCallback(GLFWwindow* window, int button, int action, int mods)
{
	if (imguiReady()) ImGui_ImplGlfw_MouseButtonCallback(window, button, action, mods);

	Input* input = fromWindow(window);
	if (!input) return;

	if (button < 0 || button >= MOUSE_COUNT) return;

	Input::saveButtonState(input->mouseButtons[button], action);
}

void Input::cursorPosCallback(GLFWwindow* window, double x, double y)
{
	if (imguiReady()) ImGui_ImplGlfw_CursorPosCallback(window, x, y);

	Input* input = fromWindow(window);
	if (!input) return;

	const glm::vec2 pos{ static_cast<float>(x), static_cast<float>(y) };
	if (input->firstMouseEvent) 
		input->firstMouseEvent = false;
	else 
		input->mouseDeltaAcc += pos - input->mousePos;
	input->mousePos = pos;
}

void Input::scrollCallback(GLFWwindow* window, double xoffset, double yoffset)
{
	if (imguiReady()) ImGui_ImplGlfw_ScrollCallback(window, xoffset, yoffset);

	Input* input = fromWindow(window);
	if (!input) return;

	input->scrollAcc += glm::vec2{ static_cast<float>(xoffset), static_cast<float>(yoffset) };

}

void Input::charCallback(GLFWwindow* window, unsigned int codepoint)
{
	if (imguiReady()) ImGui_ImplGlfw_CharCallback(window, codepoint);

	Input* input = fromWindow(window);
	if (!input) return;

	input->text.push_back(static_cast<char32_t>(codepoint));
}

void Input::focusCallback(GLFWwindow* window, int focused)
{
	if (imguiReady()) ImGui_ImplGlfw_WindowFocusCallback(window, focused);

	Input* input = fromWindow(window);
	if (!input) return;

	//if (!input->focused) input->releaseAll();
	//input->firstMouseEvent = true;
}

void Input::cursorEnterCallback(GLFWwindow* window, int entered)
{
	if (imguiReady()) ImGui_ImplGlfw_CursorEnterCallback(window, entered);

	Input* input = fromWindow(window);
	if (!input) return;

	if (entered) input->firstMouseEvent = true;
}

Input* Input::fromWindow(GLFWwindow* window)
{
	auto it = instances.find(window);
	return it != instances.end() ? it->second : nullptr;
}