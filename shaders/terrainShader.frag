#version 450

#define MAX_NUM_SPOT_LIGHT 4

layout( location = 0 ) in vec3 fragColor;
layout( location = 1 ) in vec3 fragPositionWorld;
layout( location = 2 ) in vec3 fragNormalWorld;
layout( location = 3 ) in vec2 fragTexCoord;
layout( location = 4 ) in vec4 fragPosShadow[MAX_NUM_SPOT_LIGHT]; 

layout( location = 0 ) out vec4 outColor;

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

layout(set = 2, binding = 0) uniform TerrainUbo {
	float clif_slop;
	float height_grass;
	float slope_snow;
	float height_grass_with_slope;
	float height_dirt_with_slope;
	float height_snow;
} terrainUbo;

// Define the texture sampler 
layout(set = 3, binding = 0) uniform sampler2D texSampler;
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

	// global light

	vec3 directionToLight = normalize(ubo.globalLightDir.xyz);
		
	float cosAngOfIncidence = max(dot(surfaceNormal, directionToLight), 0);
	vec3 intencity = ubo.ambientLightColor.xyz * ubo.globalLightDir.w;


	// get texture color
	vec3 color = vec3(0.0);

	// spot light mapping
	vec4 spotLightLight = {0.0, 0.0, 0.0 , 0.0};

	for (uint indexSpotLight = 0; indexSpotLight < spotLightUbo.numLights && indexSpotLight < MAX_NUM_SPOT_LIGHT; ++indexSpotLight) {
		SpotLight light = spotLightUbo.spotLight[indexSpotLight];

		vec3 toLight = normalize(light.position.xyz - fragPositionWorld);
		vec4 radiance = vec4(light.color.rgb * light.color.w, 0.0);

		float shadow = compute_shadow_factor(fragPosShadow[indexSpotLight], indexSpotLight, surfaceNormal);
		spotLightLight += shadow * max(dot(surfaceNormal, toLight), 0) * radiance;
	}

	outColor = vec4(texture(texSampler, fragTexCoord).rgb, 1.0);

	/*float slope = abs(normalize(fragNormalWorld).y);
	float height = -fragPositionWorld.y;

	color = vec3(0, 0, 1);


	if (slope > terrainUbo.clif_slop) {
		// flat terrain
		color = vec3(0.1, 0.7, 0.2 );

		if (height < terrainUbo.height_grass)
		{
			// grass
			color = vec3(0.1, 0.7, 0.2 );
		}
		else
		{
			// dirt
			color = vec3( 0.2, 0.5, 0.1 );
		}

		if (height < terrainUbo.height_grass_with_slope && slope < terrainUbo.slope_snow)
		{
			// grass
			color = vec3( 0.2, 0.7, 0.2 );
		}
		else if (height < terrainUbo.height_dirt_with_slope && slope < terrainUbo.slope_snow)
		{
			// dirt
			color = vec3( 0.2, 0.5, 0.2 );
		}
		else if (height > terrainUbo.height_snow)
		{
			// snow
			color = vec3( 0.78, 0.78, 0.9 );
		}
	} 
	else 
	{
		// rock cliff
		color = vec3( 0.25, 0.239, 0.219 );
	}


	// sum colors
	outColor = (vec4(diffuseLight, 1.0) +  cosAngOfIncidence * ubo.globalLightDir.w + spotLightLight) * vec4(color, 255);*/
}