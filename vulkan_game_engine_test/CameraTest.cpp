#include "pch.h"

#include "../src/render/Camera.h"


TEST(Camera, PerspectiveMapsNearAndFarToDepthRange) {
    Camera camera;
    camera.setPerspectiveProjection(glm::radians(90.f), 1.f, 0.1f, 100.f);

    glm::vec4 nearPoint = camera.getProjection() * glm::vec4(0.f, 0.f, 0.1f, 1.f);
    glm::vec4 farPoint  = camera.getProjection() * glm::vec4(0.f, 0.f, 100.f, 1.f);

    EXPECT_NEAR(nearPoint.z / nearPoint.w, 0.f, 1e-5f);
    EXPECT_NEAR(farPoint.z / farPoint.w, 1.f, 1e-5f);
}

TEST(Camera, PerspectiveWithOnlyAspectKeepsOtherParameters) {
    Camera camera;
    camera.setPerspectiveProjection(glm::radians(60.f), 1.f, 0.5f, 50.f);
    camera.setPerspectiveProjection(2.f);

    EXPECT_FLOAT_EQ(camera.aspectRatio, 2.f);
    EXPECT_FLOAT_EQ(camera._fov, glm::radians(60.f));
    EXPECT_FLOAT_EQ(camera._near, 0.5f);
    EXPECT_FLOAT_EQ(camera._far, 50.f);
    EXPECT_FLOAT_EQ(camera.getProjection()[0][0] * 2.f, camera.getProjection()[1][1]);
}

TEST(Camera, OrthographicMapsBoundsToClipSpace) {
    Camera camera;
    camera.setOrthographicProjection(-2.f, 2.f, -1.f, 1.f, 0.f, 10.f);

    glm::vec4 minCorner = camera.getProjection() * glm::vec4(-2.f, -1.f, 0.f, 1.f);
    glm::vec4 maxCorner = camera.getProjection() * glm::vec4(2.f, 1.f, 10.f, 1.f);

    EXPECT_NEAR(minCorner.x, -1.f, 1e-5f);
    EXPECT_NEAR(minCorner.y, -1.f, 1e-5f);
    EXPECT_NEAR(minCorner.z, 0.f, 1e-5f);

    EXPECT_NEAR(maxCorner.x, 1.f, 1e-5f);
    EXPECT_NEAR(maxCorner.y, 1.f, 1e-5f);
    EXPECT_NEAR(maxCorner.z, 1.f, 1e-5f);
}

TEST(Camera, ViewTargetPutsTargetInFront) {
    Camera camera;
    camera.setViewTarget({ 5.f, 2.f, -3.f }, { 0.f, 0.f, 0.f });

    glm::vec4 target = camera.getView() * glm::vec4(0.f, 0.f, 0.f, 1.f);

    EXPECT_NEAR(target.x, 0.f, 1e-5f);
    EXPECT_NEAR(target.y, 0.f, 1e-5f);
    EXPECT_NEAR(target.z, glm::length(glm::vec3(5.f, 2.f, -3.f)), 1e-5f);
}

TEST(Camera, ViewYXZWithoutRotationOnlyTranslates) {
    Camera camera;
    camera.setViewYXZ({ 1.f, 2.f, 3.f }, { 0.f, 0.f, 0.f });

    glm::vec4 origin = camera.getView() * glm::vec4(0.f, 0.f, 0.f, 1.f);

    EXPECT_NEAR(origin.x, -1.f, 1e-5f);
    EXPECT_NEAR(origin.y, -2.f, 1e-5f);
    EXPECT_NEAR(origin.z, -3.f, 1e-5f);
}

TEST(Camera, ViewYXZMatchesViewDirection) {
    Camera yxz;
    Camera direction;

    yxz.setViewYXZ({ 0.f, 0.f, 0.f }, { 0.f, glm::radians(90.f), 0.f });
    direction.setViewDirection({ 0.f, 0.f, 0.f }, { 1.f, 0.f, 0.f });

    glm::vec4 point = glm::vec4(4.f, 0.f, 0.f, 1.f);
    glm::vec4 a = yxz.getView() * point;
    glm::vec4 b = direction.getView() * point;

    EXPECT_NEAR(a.z, 4.f, 1e-5f);
    EXPECT_NEAR(b.z, 4.f, 1e-5f);
}

TEST(Camera, GetPositionReturnsViewPosition) {
    Camera camera;
    camera.setViewTarget({ 5.f, 2.f, -3.f }, { 0.f, 0.f, 0.f });

    glm::vec3 position = camera.getPosition();

    EXPECT_NEAR(position.x, 5.f, 1e-5f);
    EXPECT_NEAR(position.y, 2.f, 1e-5f);
    EXPECT_NEAR(position.z, -3.f, 1e-5f);
}


class CameraFrustum : public ::testing::Test {
protected:
    void SetUp() override {
        camera.setPerspectiveProjection(glm::radians(90.f), 1.f, 0.1f, 100.f);
        camera.setViewDirection({ 0.f, 0.f, 0.f }, { 0.f, 0.f, 1.f });
        camera.updateFrustrumPlanes();
    }

    bool isVisible(glm::vec3 center, float halfSize = 0.5f) {
        BoundingBox box(center - glm::vec3(halfSize), center + glm::vec3(halfSize));
        return Camera::isAABBinFrustrum(box, camera.getFrustum());
    }

    Camera camera;
};

TEST_F(CameraFrustum, PlanesAreNormalized) {
    for (const FrustumPlane& plane : camera.getFrustum())
        EXPECT_NEAR(glm::length(glm::vec3(plane.equation)), 1.f, 1e-5f);
}

TEST_F(CameraFrustum, BoxInFrontIsVisible) {
    EXPECT_TRUE(isVisible({ 0.f, 0.f, 10.f }));
    EXPECT_TRUE(isVisible({ 5.f, 5.f, 10.f }));
}

TEST_F(CameraFrustum, BoxBehindIsCulled) {
    EXPECT_FALSE(isVisible({ 0.f, 0.f, -10.f }));
}

TEST_F(CameraFrustum, BoxOnTheSidesIsCulled) {
    EXPECT_FALSE(isVisible({ 50.f, 0.f, 10.f }));
    EXPECT_FALSE(isVisible({ -50.f, 0.f, 10.f }));
    EXPECT_FALSE(isVisible({ 0.f, 50.f, 10.f }));
    EXPECT_FALSE(isVisible({ 0.f, -50.f, 10.f }));
}

TEST_F(CameraFrustum, BoxBeyondFarIsCulled) {
    EXPECT_FALSE(isVisible({ 0.f, 0.f, 200.f }));
}

TEST_F(CameraFrustum, BoxCrossingAPlaneIsVisible) {
    EXPECT_TRUE(isVisible({ 10.f, 0.f, 10.f }, 1.f));
    EXPECT_TRUE(isVisible({ 0.f, 0.f, 0.f }, 1.f));
}
