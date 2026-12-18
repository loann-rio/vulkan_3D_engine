#include "pch.h"

#include <stdexcept>

#include "../src/Textures/Decoder/STBDecoder.h"
#include "../src/Textures/Decoder/HDRDecoder.h"
#include "../src/Textures/Decoder/KTXDecoder.h"
#include "../src/Textures/Decoder/KTX2Decoder.h"
#include "../src/model/Decoder/ObjModelDecoder.h"
#include "../src/model/Decoder/GlTFModelDecoder.h"


TEST(TextureLoading, CanDecodeMatchesExtension) {
    EXPECT_TRUE(STBDecoder().canDecode("image.PNG"));
    EXPECT_TRUE(STBDecoder().canDecode("image.jpg"));
    EXPECT_TRUE(HDRDecoder().canDecode("sky.hdr"));
    EXPECT_TRUE(KTXDecoder().canDecode("texture.ktx"));
    EXPECT_TRUE(KTX2Decoder().canDecode("texture.ktx2"));

    EXPECT_FALSE(STBDecoder().canDecode("sky.hdr"));
    EXPECT_FALSE(KTXDecoder().canDecode("texture.ktx2"));
    EXPECT_FALSE(KTX2Decoder().canDecode("texture.ktx"));
}

TEST(TextureLoading, LoadsPng) {
    DecodedImage img = STBDecoder().decode("assets/textures/viking_room.png");

    EXPECT_GT(img.width, 0);
    EXPECT_GT(img.height, 0);
    EXPECT_EQ(img.channels, 4);
    EXPECT_FALSE(img.isFloat);
    EXPECT_EQ(img.pixels8.size(), static_cast<size_t>(img.width) * img.height * 4);
}

TEST(TextureLoading, LoadsJpgAndTga) {
    DecodedImage jpg = STBDecoder().decode("assets/textures/floor.jpg");
    DecodedImage tga = STBDecoder().decode("assets/textures/shuttle.tga");

    EXPECT_EQ(jpg.pixels8.size(), static_cast<size_t>(jpg.width) * jpg.height * 4);
    EXPECT_EQ(tga.pixels8.size(), static_cast<size_t>(tga.width) * tga.height * 4);
}

TEST(TextureLoading, LoadsHdr) {
    DecodedImage img = HDRDecoder().decode("assets/skybox/citrus_orchard_puresky_4k.hdr");

    EXPECT_TRUE(img.isFloat);
    EXPECT_EQ(img.channels, 4);
    EXPECT_EQ(img.pixels32.size(), static_cast<size_t>(img.width) * img.height * 4);
}

TEST(TextureLoading, LoadsKtx) {
    DecodedImage img = KTXDecoder().decode("assets/skybox/colored_glass_rgba.ktx");

    EXPECT_GT(img.width, 0);
    EXPECT_GT(img.height, 0);
    EXPECT_NE(img.format, VK_FORMAT_UNDEFINED);
    EXPECT_GE(img.mipLevels, 1u);
}

TEST(TextureLoading, LoadsKtx2) {
    DecodedImage img = KTX2Decoder().decode("assets/textures/KTX2-Samples-main/ktx2/2d_bc7.ktx2");

    EXPECT_GT(img.width, 0);
    EXPECT_GT(img.height, 0);
    EXPECT_TRUE(img.isCompressed);
    EXPECT_FALSE(img.compressedData.empty());
    EXPECT_EQ(img.mipSizes.size(), img.mipLevels);
}

TEST(TextureLoading, MissingFileThrows) {
    EXPECT_THROW(STBDecoder().decode("assets/textures/missing.png"), std::runtime_error);
    EXPECT_THROW(HDRDecoder().decode("assets/textures/missing.hdr"), std::runtime_error);
    EXPECT_THROW(KTXDecoder().decode("assets/textures/missing.ktx"), std::runtime_error);
    EXPECT_THROW(KTX2Decoder().decode("assets/textures/missing.ktx2"), std::runtime_error);
}


TEST(ModelLoading, CanDecodeMatchesExtension) {
    EXPECT_TRUE(ObjModelDecoder().canDecode("model.obj"));
    EXPECT_TRUE(GlTFModelDecoder().canDecode("model.gltf"));
    EXPECT_TRUE(GlTFModelDecoder().canDecode("model.GLB"));

    EXPECT_FALSE(ObjModelDecoder().canDecode("model.gltf"));
    EXPECT_FALSE(GlTFModelDecoder().canDecode("model.obj"));
}

TEST(ModelLoading, LoadsObj) {
    DecodedModel model = ObjModelDecoder().decode("assets/model/cube.obj");

    ASSERT_NE(model.vertices, nullptr);
    EXPECT_GT(model.vertices->vertexCount(), 0u);
    EXPECT_EQ(model.indices.size(), 36u);
    EXPECT_FALSE(model.primitives.empty());

    EXPECT_TRUE(model.aabb.valid);
    EXPECT_FLOAT_EQ(model.aabb.min.x, -1.f);
    EXPECT_FLOAT_EQ(model.aabb.max.x, 1.f);
}

TEST(ModelLoading, LoadsGltf) {
    DecodedModel model = GlTFModelDecoder().decode("assets/model/2.0/Box/glTF/Box.gltf");

    ASSERT_NE(model.vertices, nullptr);
    EXPECT_EQ(model.vertices->vertexCount(), 24u);
    EXPECT_EQ(model.indices.size(), 36u);
    EXPECT_EQ(model.primitives.size(), 1u);
    EXPECT_EQ(model.materials.size(), 1u);
    EXPECT_TRUE(model.aabb.valid);
    EXPECT_TRUE(model.skeleton.clips.empty());
}

TEST(ModelLoading, LoadsGltfTexture) {
    DecodedModel model = GlTFModelDecoder().decode("assets/model/2.0/BoxTextured/glTF/BoxTextured.gltf");

    ASSERT_EQ(model.materials.size(), 1u);

    const DecodedTexture& albedo = model.materials[0].albedoTexture;
    EXPECT_FALSE(albedo.empty());
    EXPECT_GT(albedo.width, 0u);
    EXPECT_EQ(albedo.pixels.size(), static_cast<size_t>(albedo.width) * albedo.height * 4);
}

TEST(ModelLoading, LoadsGltfAnimation) {
    DecodedModel model = GlTFModelDecoder().decode("assets/model/2.0/Fox/glTF/Fox.gltf");

    EXPECT_FALSE(model.skeleton.clips.empty());
    EXPECT_FALSE(model.skeleton.nodes.empty());
}

TEST(ModelLoading, MissingFileThrows) {
    EXPECT_THROW(ObjModelDecoder().decode("assets/model/missing.obj"), std::runtime_error);
    EXPECT_THROW(GlTFModelDecoder().decode("assets/model/missing.gltf"), std::runtime_error);
}
