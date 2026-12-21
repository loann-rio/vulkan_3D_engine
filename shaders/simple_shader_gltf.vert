#version 450

#define MAX_NUM_SPOT_LIGHT 4 

layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
layout(location = 2) in vec3 normal;
layout(location = 3) in vec2 uv0;
layout(location = 4) in vec2 uv1;
layout(location = 5) in uvec4 joint0;
layout(location = 6) in vec4 weight0; 

layout(location = 7) in mat4 instanceTransform; 


layout(location = 0) out vec3 fragColor;
layout(location = 1) out vec3 fragPosWorld;
layout(location = 2) out vec3 fragNormalWorld;
layout(location = 3) out vec2 texCoord0;
layout(location = 4) out vec2 texCoord1;
layout(location = 5) out vec4 fragPosShadow[MAX_NUM_SPOT_LIGHT];

struct PointLight {
	vec4 position;
	vec4 color;
};

struct SpotLight {
	vec4 position;
	vec4 color;
	vec4 orientation;
	mat4 lightMatrix;
};

layout(set = 0, binding = 0) uniform GlobalUbo {
	mat4 projection;
	mat4 view;

	vec4 ambientLightColor;
	vec4 globalLightDir;

	vec3 camPos;

	int numLights; 

	PointLight pointLight[10]; 
} ubo;

struct ObjectData {
    mat4 model;
};

layout(push_constant) uniform Push {
        uint matrixIndex;
        uint materialIndex;
        uint nodeIndex;
        uint jointOffset;
        uint jointCount;
} push;


layout(std430, set = 0, binding = 1) readonly buffer Objects { ObjectData objects[]; };

layout(set = 1, binding = 0) uniform SpotLightUbo {
	SpotLight spotLight[MAX_NUM_SPOT_LIGHT];
	int numLights;
} spotLightUbo;

layout(std430, set = 4, binding = 0) readonly buffer Pose {
        mat4 m[];
} pose;

mat4 localMatrix() {
        if (push.jointCount == 0) return pose.m[push.nodeIndex];

        return weight0.x * pose.m[push.jointOffset + joint0.x]
             + weight0.y * pose.m[push.jointOffset + joint0.y]
             + weight0.z * pose.m[push.jointOffset + joint0.z]
             + weight0.w * pose.m[push.jointOffset + joint0.w];
}

void main() {
    mat4 model = objects[push.matrixIndex].model * instanceTransform;

    mat4 world = model * localMatrix();
    vec4 positionWorld = world * vec4(position, 1.0);

    for (uint indexSpotLight = 0; indexSpotLight < spotLightUbo.numLights && indexSpotLight < MAX_NUM_SPOT_LIGHT; ++indexSpotLight) {
        fragPosShadow[indexSpotLight] = spotLightUbo.spotLight[indexSpotLight].lightMatrix * positionWorld;
    }

    gl_Position = ubo.projection * ubo.view * positionWorld;
    fragNormalWorld = normalize(transpose(inverse(mat3(world))) * normal);
    fragPosWorld = positionWorld.xyz;
    fragColor = color;
    texCoord0 = uv0;
    texCoord1 = uv1;
}