#version 450
#extension GL_EXT_nonuniform_qualifier : require

#define MAX_NUM_SPOT_LIGHT 4

layout( location = 0 ) in vec3 fragColor;
layout( location = 1 ) in vec3 fragPositionWorld;
layout( location = 2 ) in vec3 fragNormalWorld;
layout( location = 3 ) in vec2 fragTexCoord0;
layout( location = 4 ) in vec2 fragTexCoord1;
layout( location = 5 ) in vec4 fragPosShadow[MAX_NUM_SPOT_LIGHT]; 

layout( location = 0 ) out vec4 outColor;
layout( location = 1 ) out vec4 outEmissive;

struct ShaderMaterial {
	vec4 baseColorFactor;
	vec4 emissiveFactor;
	vec4 diffuseFactor;
	vec4 specularFactor;
	float workflow;
	int baseColorTextureSet;
	int physicalDescriptorTextureSet;
	int normalTextureSet;
	int occlusionTextureSet;
	int emissiveTextureSet;

	int baseColorTextureIndex;
	int metallicRoughnessTextureIndex;
	int normalTextureIndex;
	int occlusionTextureIndex;
	int emissiveTextureIndex;

	float metallicFactor;
	float roughnessFactor;
	float alphaMask;
	float alphaMaskCutoff;
	float emissiveStrength;
};

struct PBRInfo 
{
	float NdotL;                  // cos angle between normal and light direction
	float NdotV;                  // cos angle between normal and view direction
	float NdotH;                  // cos angle between normal and half vector
	float LdotH;                  // cos angle between light direction and half vector
	float VdotH;                  // cos angle between view direction and half vector
	float perceptualRoughness;    // roughness value, as authored by the model creator (input to shader)
	float metalness;              // metallic value at the surface
	vec3 reflectance0;            // full reflectance color (normal incidence angle)
	vec3 reflectance90;           // reflectance color at grazing angle
	float alphaRoughness;         // roughness mapped to a more linear change in the roughness (proposed by [2])
	vec3 diffuseColor;            // color contribution from diffuse lighting
	vec3 specularColor;           // color contribution from specular lighting
};

const float M_PI = 3.141592653589793;
const float c_MinRoughness = 0.04;

const float PBR_WORKFLOW_METALLIC_ROUGHNESS = 0.0;
const float PBR_WORKFLOW_SPECULAR_GLOSSINESS = 1.0;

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

layout(push_constant) uniform Push {
        uint matrixIndex;
        uint materialIndex;
        uint nodeIndex;
        uint jointOffset;
        uint jointCount;
} push;

layout(set = 1, binding = 0) uniform SpotLightUbo {
	SpotLight spotLight[MAX_NUM_SPOT_LIGHT];
	int numLights;
} spotLightUbo;

layout(set = 1, binding = 1) uniform sampler2DShadow shadowMap[MAX_NUM_SPOT_LIGHT];

layout(set = 3, binding = 0) uniform sampler2D textures[];

layout(std430, set = 3, binding = 1) readonly buffer SSBO {
	ShaderMaterial materials[];
};

layout(set = 2, binding = 0) uniform samplerCube skybox;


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

// Perturb normal with the normal map, tangent frame built from screen space derivatives
// see http://www.thetenthplanet.de/archives/1180
vec3 getNormal(ShaderMaterial material, vec3 N)
{
	vec3 tangentNormal = texture(textures[material.normalTextureIndex], fragTexCoord0).xyz * 2.0 - 1.0;

	vec3 dp1 = dFdx(fragPositionWorld);
	vec3 dp2 = dFdy(fragPositionWorld);
	vec2 duv1 = dFdx(fragTexCoord0);
	vec2 duv2 = dFdy(fragTexCoord0);

	vec3 dp2perp = cross(dp2, N);
	vec3 dp1perp = cross(N, dp1);
	vec3 T = dp2perp * duv1.x + dp1perp * duv2.x;
	vec3 B = dp2perp * duv1.y + dp1perp * duv2.y;

	float invmax = inversesqrt(max(dot(T, T), dot(B, B)));

	// gltf uv origin is top left, the bitangent points toward -v
	mat3 TBN = mat3(T * invmax, -B * invmax, N);

	return normalize(TBN * tangentNormal);
}

float convertMetallic(vec3 diffuse, vec3 specular, float maxSpecular) {
	float perceivedDiffuse = sqrt(0.299 * diffuse.r * diffuse.r + 0.587 * diffuse.g * diffuse.g + 0.114 * diffuse.b * diffuse.b);
	float perceivedSpecular = sqrt(0.299 * specular.r * specular.r + 0.587 * specular.g * specular.g + 0.114 * specular.b * specular.b);
	if (perceivedSpecular < c_MinRoughness) {
		return 0.0;
	}
	float a = c_MinRoughness;
	float b = perceivedDiffuse * (1.0 - maxSpecular) / (1.0 - c_MinRoughness) + perceivedSpecular - 2.0 * c_MinRoughness;
	float c = c_MinRoughness - perceivedSpecular;
	float D = max(b * b - 4.0 * a * c, 0.0);
	return clamp((-b + sqrt(D)) / (2.0 * a), 0.0, 1.0);
}

vec3 specularReflection(PBRInfo pbrInputs)
{
	return pbrInputs.reflectance0 + (pbrInputs.reflectance90 - pbrInputs.reflectance0) * pow(clamp(1.0 - pbrInputs.VdotH, 0.0, 1.0), 5.0);
}

float geometricOcclusion(PBRInfo pbrInputs)
{
	float NdotL = pbrInputs.NdotL;
	float NdotV = pbrInputs.NdotV;
	float r = pbrInputs.alphaRoughness;

	float attenuationL = 2.0 * NdotL / (NdotL + sqrt(r * r + (1.0 - r * r) * (NdotL * NdotL)));
	float attenuationV = 2.0 * NdotV / (NdotV + sqrt(r * r + (1.0 - r * r) * (NdotV * NdotV)));
	return attenuationL * attenuationV;
}

float microfacetDistribution(PBRInfo pbrInputs)
{
	float roughnessSq = pbrInputs.alphaRoughness * pbrInputs.alphaRoughness;
	float f = (pbrInputs.NdotH * roughnessSq - pbrInputs.NdotH) * pbrInputs.NdotH + 1.0;
	return roughnessSq / (M_PI * f * f);
}

vec3 computeLight(PBRInfo pbrInputs, vec3 n, vec3 v, vec3 l, vec3 radiance)
{
	if (dot(n, l) <= 0.0) return vec3(0.0);

	vec3 h = normalize(l + v);

	pbrInputs.NdotL = clamp(dot(n, l), 0.001, 1.0);
	pbrInputs.NdotH = clamp(dot(n, h), 0.0, 1.0);
	pbrInputs.LdotH = clamp(dot(l, h), 0.0, 1.0);
	pbrInputs.VdotH = clamp(dot(v, h), 0.0, 1.0);

	vec3 F = specularReflection(pbrInputs);
	float G = geometricOcclusion(pbrInputs);
	float D = microfacetDistribution(pbrInputs);

	vec3 diffuseContrib = (1.0 - F) * pbrInputs.diffuseColor / M_PI;
	vec3 specContrib = F * G * D / (4.0 * pbrInputs.NdotL * pbrInputs.NdotV);

	return pbrInputs.NdotL * radiance * (diffuseContrib + specContrib);
}

void main() {
	float perceptualRoughness;
	float metallic;
	vec3 diffuseColor;
	vec4 baseColor;
	vec3 surfaceNormal = normalize(fragNormalWorld);

	ShaderMaterial material = materials[push.materialIndex];

	float ao = 1.0f;
	if (material.occlusionTextureSet > -1) {
		ao = texture(textures[nonuniformEXT(material.occlusionTextureIndex)], (material.occlusionTextureSet == 0 ? fragTexCoord0 : fragTexCoord1)).r;
	}

	if (material.alphaMask == 1.0f) {
		if (material.baseColorTextureSet > -1) {
			baseColor = texture(textures[nonuniformEXT(material.baseColorTextureIndex)], material.baseColorTextureSet == 0 ? fragTexCoord0 : fragTexCoord1) * material.baseColorFactor; 
		} else {
			baseColor = material.baseColorFactor;
		}
		if (baseColor.a < material.alphaMaskCutoff) {
			discard;
		}
	}

	if (material.workflow == PBR_WORKFLOW_METALLIC_ROUGHNESS) { 

		perceptualRoughness = material.roughnessFactor;
		metallic = material.metallicFactor; 

		if (material.physicalDescriptorTextureSet > -1) { 
			vec4 mrSample = texture(textures[nonuniformEXT(material.metallicRoughnessTextureIndex)], material.physicalDescriptorTextureSet == 0 ? fragTexCoord0 : fragTexCoord1);
			perceptualRoughness = mrSample.g * perceptualRoughness;
			metallic = mrSample.b * metallic;
		}

		perceptualRoughness = clamp(perceptualRoughness, c_MinRoughness, 1.0);
		metallic = clamp(metallic, 0.0, 1.0);
		
		if (material.baseColorTextureSet > -1) {
			baseColor = texture(textures[nonuniformEXT(material.baseColorTextureIndex)], material.baseColorTextureSet == 0 ? fragTexCoord0 : fragTexCoord1) * material.baseColorFactor;
		} else {
			baseColor = material.baseColorFactor;
		}
	}

	if (material.workflow == PBR_WORKFLOW_SPECULAR_GLOSSINESS) {
		if (material.physicalDescriptorTextureSet > -1) {
			perceptualRoughness = 1.0 - texture(textures[nonuniformEXT(material.metallicRoughnessTextureIndex)], material.physicalDescriptorTextureSet == 0 ? fragTexCoord0 : fragTexCoord1).a;
		} else {
			perceptualRoughness = clamp(perceptualRoughness, c_MinRoughness, 1.0);
		}

		const float epsilon = 1e-6;

		vec4 diffuse = texture(textures[nonuniformEXT(material.baseColorTextureIndex)], fragTexCoord0);
		vec3 specular = texture(textures[nonuniformEXT(material.metallicRoughnessTextureIndex)], fragTexCoord0).rgb;

		float maxSpecular = max(max(specular.r, specular.g), specular.b);

		metallic = convertMetallic(diffuse.rgb, specular, maxSpecular);

		vec3 baseColorDiffusePart = diffuse.rgb * ((1.0 - maxSpecular) / (1 - c_MinRoughness) / max(1 - metallic, epsilon)) * material.diffuseFactor.rgb;
		vec3 baseColorSpecularPart = specular - (vec3(c_MinRoughness) * (1 - metallic) * (1 / max(metallic, epsilon))) * material.specularFactor.rgb;
		baseColor = vec4(mix(baseColorDiffusePart, baseColorSpecularPart, metallic * metallic), diffuse.a);
	}

	vec3 f0 = vec3(0.04);
	baseColor *= vec4(fragColor, 1.0);

	diffuseColor = baseColor.rgb * (vec3(1.0) - f0) * (1.0 - metallic);

	float alphaRoughness = perceptualRoughness * perceptualRoughness;
	vec3 specularColor = mix(f0, baseColor.rgb, metallic);
	float reflectance = max(max(specularColor.r, specularColor.g), specularColor.b);


	float reflectance90 = clamp(reflectance * 25.0, 0.0, 1.0);
	vec3 specularEnvironmentR0 = specularColor.rgb;
	vec3 specularEnvironmentR90 = vec3(1.0, 1.0, 1.0) * reflectance90;

	vec3 n = (material.normalTextureSet > -1) ? getNormal(material, surfaceNormal) : surfaceNormal;

	vec3 v = normalize(ubo.camPos - fragPositionWorld);    // Vector from surface point to camera
	vec3 l = normalize(-ubo.globalLightDir.xyz);     // Vector from surface point to light

	float NdotV = clamp(abs(dot(n, v)), 0.001, 1.0);

	PBRInfo pbrInputs = PBRInfo(
		0.0,
		NdotV,
		0.0,
		0.0,
		0.0,
		perceptualRoughness,
		metallic,
		specularEnvironmentR0,
		specularEnvironmentR90,
		alphaRoughness,
		diffuseColor,
		specularColor
	);

	vec3 color = computeLight(pbrInputs, n, v, l, vec3(1.0));

	vec3 emissive = material.emissiveFactor.rgb * material.emissiveStrength;
	if (material.emissiveTextureSet > -1) {
		emissive *= texture(textures[nonuniformEXT(material.emissiveTextureIndex)], material.emissiveTextureSet == 0 ? fragTexCoord0 : fragTexCoord1).rgb;
	}

	for (uint i = 0; i < spotLightUbo.numLights && i < MAX_NUM_SPOT_LIGHT; ++i) {
        SpotLight light = spotLightUbo.spotLight[i];

        vec3 toLight = light.position.xyz - fragPositionWorld;
        //float attenuation = 1.0 / dot(toLight, toLight);
        vec3 radiance = light.color.rgb * light.color.w ;//* attenuation;

        float shadow = compute_shadow_factor(fragPosShadow[i], i, n);
        color += shadow * computeLight(pbrInputs, n, v, normalize(toLight), radiance);
	}

	// skybox reflexion
	vec3 R = reflect(-v, n);
	float maxMip = float(textureQueryLevels(skybox) - 1);

	vec3 F_ibl = specularColor + (max(vec3(1.0 - perceptualRoughness), specularColor) - specularColor) * pow(1.0 - NdotV, 5.0);
	vec3 specIBL = textureLod(skybox, R, perceptualRoughness * maxMip).rgb * F_ibl;
	vec3 diffIBL = textureLod(skybox, n, maxMip).rgb * diffuseColor;

	color += emissive;
	color += (specIBL + diffIBL) * ao * 0.5;

	const float exposure = 1.0;
	color *= exposure;

	outColor = vec4(color, baseColor.a);
	outEmissive = vec4(emissive, 1.0);

	// apply points light
	// for (int i = 0; i < ubo.numLights; i++) 
	// {
	// 	PointLight light = ubo.pointLight[i];

	// 	vec3 directionToLight = light.position.xyz - fragPositionWorld;
	// 	float attenuation = 1.0 / dot(directionToLight, directionToLight);
	// 	directionToLight = normalize(directionToLight);

	// 	float cosAngOfIncidence = max(dot(surfaceNormal, directionToLight), 0); 
	// 	vec3 intencity = light.color.xyz * light.color.w * attenuation;

	// 	diffuseLight += intencity * cosAngOfIncidence;

	// 	// specular lighting
	// 	vec3 halfAngle = normalize(directionToLight + viewDirection);
	// 	float blinnTerm = dot(surfaceNormal, halfAngle);
	// 	blinnTerm = clamp(blinnTerm, 0, 1);
	// 	blinnTerm = pow(blinnTerm, 32.0);
	// 	specularLight += intencity * blinnTerm;
	// }
}