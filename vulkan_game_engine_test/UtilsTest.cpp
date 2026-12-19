#include "pch.h"

#include "../src/model/BoundingBox.h"
#include "../src/base/Utils.h"
#include "../src/base/FrameRateCounter.h"
#include "../src/Textures/Decoder/ImageDecoder.h"
#include "../src/model/Decoder/IModelDecoder.h"

#include <glm/gtc/matrix_transform.hpp>


TEST(BoundingBox, DefaultIsInvalid) {
    EXPECT_FALSE(BoundingBox().valid);
    EXPECT_TRUE(BoundingBox({ 0.f, 0.f, 0.f }, { 1.f, 1.f, 1.f }).valid);
}

TEST(BoundingBox, CenterAndRadius) {
    BoundingBox box({ -1.f, 0.f, 2.f }, { 3.f, 4.f, 2.f });

    EXPECT_EQ(box.Center(), glm::vec3(1.f, 2.f, 2.f));
    EXPECT_FLOAT_EQ(box.Radius(), glm::length(glm::vec3(4.f, 4.f, 0.f)) * 0.5f);
}

TEST(BoundingBox, TransformWithTranslationAndScale) {
    BoundingBox box({ -1.f, -1.f, -1.f }, { 1.f, 1.f, 1.f });
    glm::mat4 transform = glm::translate(glm::mat4(1.f), glm::vec3(10.f, 0.f, 0.f));
    transform = glm::scale(transform, glm::vec3(2.f, 1.f, 3.f));

    BoundingBox result = box.getAABB(transform);

    EXPECT_EQ(result.min, glm::vec3(8.f, -1.f, -3.f));
    EXPECT_EQ(result.max, glm::vec3(12.f, 1.f, 3.f));
}

TEST(BoundingBox, TransformWithRotationSwapsAxes) {
    BoundingBox box({ 0.f, 0.f, 0.f }, { 2.f, 1.f, 1.f });
    glm::mat4 transform = glm::rotate(glm::mat4(1.f), glm::radians(90.f), glm::vec3(0.f, 0.f, 1.f));

    BoundingBox result = box.getAABB(transform);

    EXPECT_NEAR(result.min.x, -1.f, 1e-5f);
    EXPECT_NEAR(result.max.x, 0.f, 1e-5f);
    EXPECT_NEAR(result.min.y, 0.f, 1e-5f);
    EXPECT_NEAR(result.max.y, 2.f, 1e-5f);
}


TEST(HashCombine, IsStableAndOrderDependent) {
    size_t a = 0;
    size_t b = 0;
    size_t c = 0;

    hashCombine(a, 1, 2.f, std::string("x"));
    hashCombine(b, 1, 2.f, std::string("x"));
    hashCombine(c, 2.f, 1, std::string("x"));

    EXPECT_EQ(a, b);
    EXPECT_NE(a, c);
}


TEST(FrameRateCounter, IgnoresInvalidFrameTimes) {
    FrameRateCounter counter(4, 1.f);

    counter.update(0.f);
    counter.update(-1.f);

    EXPECT_FLOAT_EQ(counter.get(), 0.f);
}

TEST(FrameRateCounter, AveragesOverWindow) {
    FrameRateCounter counter(4, 1.f);

    counter.update(8.f);
    EXPECT_FLOAT_EQ(counter.get(), 2.f);

    for (int i = 0; i < 3; i++)
        counter.update(8.f);
    EXPECT_FLOAT_EQ(counter.get(), 8.f);

    for (int i = 0; i < 4; i++)
        counter.update(4.f);
    EXPECT_FLOAT_EQ(counter.get(), 4.f);
}

TEST(FrameRateCounter, SmoothsValues) {
    FrameRateCounter counter(1, 0.5f);

    counter.update(10.f);
    EXPECT_FLOAT_EQ(counter.get(), 5.f);

    counter.update(10.f);
    EXPECT_FLOAT_EQ(counter.get(), 7.5f);
}


TEST(GetExtension, IsLowercaseWithoutDot) {
    EXPECT_EQ(imDecoder::getExtension("textures/Image.PNG"), "png");
    EXPECT_EQ(imDecoder::getExtension("archive.tar.KTX2"), "ktx2");
    EXPECT_EQ(imDecoder::getExtension("no_extension"), "");

    EXPECT_EQ(moDecoder::getExtension("models/Box.GLTF"), "gltf");
    EXPECT_EQ(moDecoder::getExtension("no_extension"), "");
}
