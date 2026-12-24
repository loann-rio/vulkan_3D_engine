#version 450

#define MAX_NUM_SPOT_LIGHT 4

layout( location = 0 ) in vec3 fragColor;
layout( location = 1 ) in vec3 fragPositionWorld;
layout( location = 2 ) in vec3 fragNormalWorld;
layout( location = 3 ) in vec2 fragTexCoord;
layout( location = 4 ) in vec4 fragPosShadow[MAX_NUM_SPOT_LIGHT]; 

layout( location = 0 ) out vec4 outColor;
layout( location = 1 ) out vec4 outEmissive;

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

// Define the texture sampler 
layout(set = 2, binding = 0) uniform sampler2D texSampler;
layout(set = 1, binding = 1) uniform sampler2DShadow shadowMap[MAX_NUM_SPOT_LIGHT];

layout(set = 1, binding = 0) uniform SpotLightUbo {
	SpotLight spotLight[MAX_NUM_SPOT_LIGHT];
	int numLights;
} spotLightUbo;


float compute_shadow_factor(vec4 light_space_pos, uint indexSpotLight, vec3 surfaceNormal)
{
    vec3 shadowUV = light_space_pos.xyz / light_space_pos.w;

	if (dot(shadowUV.xy, shadowUV.xy) > 1.0) return 0.0;

	vec3 directionToLight = normalize(spotLightUbo.spotLight[indexSpotLight].position.xyz - fragPositionWorld);
	float cosAngOfIncidence = max(dot(surfaceNormal, directionToLight), 0);

	float depth = shadowUV.z - max(0.0005 * (1.0 - cosAngOfIncidence), 0.00005);
    shadowUV = shadowUV * 0.5 + 0.5;  // Convert to [0,1]

	vec2 texel = 1.0 / vec2(textureSize(shadowMap[indexSpotLight], 0));
    float shadow = 0.0;

	shadow += texture(shadowMap[indexSpotLight], vec3(shadowUV.xy + vec2(0.5, 0.5) * texel, depth));
	shadow += texture(shadowMap[indexSpotLight], vec3(shadowUV.xy + vec2(0.5, -0.5) * texel, depth));
	shadow += texture(shadowMap[indexSpotLight], vec3(shadowUV.xy + vec2(-0.5, 0.5) * texel, depth));
	shadow += texture(shadowMap[indexSpotLight], vec3(shadowUV.xy + vec2(-0.5, -0.5) * texel, depth));

    return shadow / 4.0;
}

void main() {

	vec3 surfaceNormal = normalize(fragNormalWorld);
	vec3 viewDirection = normalize(ubo.camPos - fragPositionWorld);

	vec3 diffuseLight = ubo.ambientLightColor.xyz * ubo.ambientLightColor.w;
	vec3 specularLight = vec3(0.0);

	// apply points light
	for (int i = 0; i < ubo.numLights; i++) 
	{
		PointLight light = ubo.pointLight[i];

		vec3 directionToLight = light.position.xyz - fragPositionWorld;
		float attenuation = 1.0 / dot(directionToLight, directionToLight);
		directionToLight = normalize(directionToLight);

		float cosAngOfIncidence = max(dot(surfaceNormal, directionToLight), 0); 
		vec3 intencity = light.color.xyz * light.color.w * attenuation;

		diffuseLight += intencity * cosAngOfIncidence;

		// specular lighting
		vec3 halfAngle = normalize(directionToLight + viewDirection);
		float blinnTerm = dot(surfaceNormal, halfAngle);
		blinnTerm = clamp(blinnTerm, 0, 1);
		blinnTerm = pow(blinnTerm, 32.0);
		specularLight += intencity * blinnTerm;
	}

	// global light

	vec3 directionToLight = normalize(ubo.globalLightDir.xyz);

	float cosAngOfIncidence = max(dot(surfaceNormal, directionToLight), 0);
	vec3 intencity = ubo.ambientLightColor.xyz * ubo.globalLightDir.w;

	// specular lighting
	/*vec3 halfAngle = normalize(directionToLight + viewDirection);
	float blinnTerm = dot(surfaceNormal, halfAngle);
	blinnTerm = clamp(blinnTerm, 0, 1);
	blinnTerm = pow(blinnTerm, 32.0);
	specularLight += intencity * blinnTerm;*/


	// get texture color
	vec4 color = texture(texSampler, fragTexCoord);

	if (color.a < 0.9)
		discard;

	color = color * vec4(fragColor, 1.0);


	// spot light mapping
	vec4 spotLightLight = {0.0, 0.0, 0.0 , 0.0};

	for (uint indexSpotLight = 0; indexSpotLight < spotLightUbo.numLights && indexSpotLight < MAX_NUM_SPOT_LIGHT; ++indexSpotLight) {
		SpotLight light = spotLightUbo.spotLight[indexSpotLight];

		vec3 toLight = normalize(light.position.xyz - fragPositionWorld);
		vec4 radiance = vec4(light.color.rgb * light.color.w * 2, 0.0);

		float shadow = compute_shadow_factor(fragPosShadow[indexSpotLight], indexSpotLight, surfaceNormal);
		spotLightLight += shadow * max(dot(surfaceNormal, toLight), 0) * radiance;
	}

	// sum colors
	outColor = ((vec4(diffuseLight, 1.0) + vec4(specularLight, 1.0) + cosAngOfIncidence * ubo.globalLightDir.w + spotLightLight) * color);
	outEmissive = vec4(0.0, 0.0, 0.0, 1.0);

}