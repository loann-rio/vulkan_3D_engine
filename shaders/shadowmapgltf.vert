#version 450

#define MAX_NUM_SPOT_LIGHT 4
#define MAX_NUM_JOINTS 64

struct SpotLight {
	vec4 position;
	vec4 color;
	vec4 orientation;
	mat4 lightMatrix;
};

struct ObjectData { mat4 model; };
layout(std430, set = 0, binding = 1) readonly buffer Objects { ObjectData objects[]; };

layout(set = 1, binding = 0) uniform SpotLightUbo {
	SpotLight spotLight[MAX_NUM_SPOT_LIGHT];
	int numLights;
} spotLightUbo;

layout(push_constant) uniform Push {
        uint matrixIndex;
        uint lightIndex;
        uint nodeIndex;
        uint jointOffset;
        uint jointCount;
} push;

layout(std430, set = 3, binding = 0) readonly buffer Pose {
        mat4 m[];
} pose;


layout(location = 0) in vec3 inPos;
layout(location = 1) in uvec4 inJoint0;
layout(location = 2) in vec4 inWeight0;

layout(location = 3) in mat4 instanceTransform; 

void main()
{
    mat4 model = objects[push.matrixIndex].model * instanceTransform;
    
    mat4 local;
    if (push.jointCount > 0) {
            local = inWeight0.x * pose.m[push.jointOffset + inJoint0.x]
                    + inWeight0.y * pose.m[push.jointOffset + inJoint0.y]
                    + inWeight0.z * pose.m[push.jointOffset + inJoint0.z]
                    + inWeight0.w * pose.m[push.jointOffset + inJoint0.w];
    } else {
            local = pose.m[push.nodeIndex];
    }

    vec4 worldPos = model * local * vec4(inPos, 1.0);
    gl_Position = spotLightUbo.spotLight[push.lightIndex].lightMatrix * worldPos;
}  