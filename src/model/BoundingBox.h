#pragma once

#define GLM_FORCE_RADIANS
#define GLM_FORCE_DEPTH_ZERO_TO_ONE
#include <glm/glm.hpp>

class BoundingBox {
public:
	bool valid = false;
	BoundingBox() {};
	BoundingBox(glm::vec3 min, glm::vec3 max) : min{ min }, max{ max } { valid = true; };
	inline BoundingBox getAABB(glm::mat4 m);
	glm::vec3 min{};
	glm::vec3 max{};

	glm::vec3 Center() const { return (min + max) * 0.5f; }
	float Radius() const { return glm::length(max - min) * 0.5f; }
};

BoundingBox BoundingBox::getAABB(glm::mat4 m) 
{
	glm::vec3 min = glm::vec3(m[3]);
	glm::vec3 max = min;
	glm::vec3 v0, v1;

	glm::vec3 right = glm::vec3(m[0]);
	v0 = right * this->min.x;
	v1 = right * this->max.x;
	min += glm::min(v0, v1);
	max += glm::max(v0, v1);

	glm::vec3 up = glm::vec3(m[1]);
	v0 = up * this->min.y;
	v1 = up * this->max.y;
	min += glm::min(v0, v1);
	max += glm::max(v0, v1);

	glm::vec3 back = glm::vec3(m[2]);
	v0 = back * this->min.z;
	v1 = back * this->max.z;
	min += glm::min(v0, v1);
	max += glm::max(v0, v1);

	return BoundingBox(min, max);
}