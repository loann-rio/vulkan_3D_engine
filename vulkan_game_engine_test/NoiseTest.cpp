#include "pch.h"

#include "../src/base/PerlinNoise.h"
#include "../src/base/VoronoiNoise.h"


TEST(PerlinNoise, IsHalfOnLatticePoints) {
    PerlinNoise noise;

    EXPECT_DOUBLE_EQ(noise.noise(0.0, 0.0), 0.5);
    EXPECT_DOUBLE_EQ(noise.noise(3.0, 7.0, 2.0), 0.5);
}

TEST(PerlinNoise, StaysInUnitRange) {
    PerlinNoise noise(42);

    for (int i = 0; i < 1000; i++) {
        double value = noise.noise(i * 0.37, i * 0.13, i * 0.71);
        EXPECT_GE(value, 0.0);
        EXPECT_LE(value, 1.0);
    }
}

TEST(PerlinNoise, SameSeedGivesSameNoise) {
    PerlinNoise a(7);
    PerlinNoise b(7);
    PerlinNoise c(8);

    EXPECT_DOUBLE_EQ(a.noise(1.3, 2.7), b.noise(1.3, 2.7));
    EXPECT_NE(a.noise(1.3, 2.7), c.noise(1.3, 2.7));
}

TEST(PerlinNoise, NoiseMapIsNormalized) {
    PerlinNoise noise(3);
    auto map = noise.Generate2DnoiseMap(32, 16, 10.f, 4, 0.5f, 2.f, 0.f, 0.f);

    ASSERT_EQ(map.size(), 32u);
    ASSERT_EQ(map[0].size(), 16u);

    float minValue = 1.f;
    float maxValue = 0.f;
    for (const auto& column : map) {
        for (float value : column) {
            minValue = std::min(minValue, value);
            maxValue = std::max(maxValue, value);
        }
    }

    EXPECT_FLOAT_EQ(minValue, 0.f);
    EXPECT_FLOAT_EQ(maxValue, 1.f);
}

TEST(PerlinNoise, GradientNoiseMapIsDeterministic) {
    PerlinNoise a(5);
    PerlinNoise b(5);

    auto mapA = a.GenerateGradientTrick2DnoiseMap(16, 8, 10.f, 3, 0.5f, 2.f, 4.f, 2.f, 1.f, 3.f);
    auto mapB = b.GenerateGradientTrick2DnoiseMap(16, 8, 10.f, 3, 0.5f, 2.f, 4.f, 2.f, 1.f, 3.f);

    ASSERT_EQ(mapA.size(), 16u);
    ASSERT_EQ(mapA[0].size(), 8u);
    EXPECT_EQ(mapA, mapB);
}


TEST(VoronoiNoise, HashIsInUnitRange) {
    for (int i = 0; i < 100; i++) {
        glm::vec2 h = VoronoiNoise::hash({ i * 1.7f, i * -3.1f }, 1.f);
        EXPECT_GE(h.x, 0.f);
        EXPECT_LT(h.x, 1.f);
        EXPECT_GE(h.y, 0.f);
        EXPECT_LT(h.y, 1.f);
    }
}

TEST(VoronoiNoise, ReturnsNineSortedCells) {
    auto cells = VoronoiNoise::voronoi({ 12.3f, 45.6f }, 4.f);

    ASSERT_EQ(cells.size(), 9u);
    for (size_t i = 0; i < cells.size(); i++) {
        EXPECT_GE(cells[i].x, 0.f);
        EXPECT_LE(cells[i].x, 1.f);
        if (i > 0)
            EXPECT_LE(cells[i].x, cells[i - 1].x);
    }
}

TEST(VoronoiNoise, MapHasRequestedSizeAndRange) {
    auto map = VoronoiNoise::generate2DVornoiMap(10, 20, 16, 16, 4.f);

    ASSERT_EQ(map.size(), 16u);
    ASSERT_EQ(map[0].size(), 16u);
    for (const auto& row : map) {
        for (const glm::vec2& value : row) {
            EXPECT_GE(value.x, 0.f);
            EXPECT_LE(value.x, 1.f);
        }
    }
}
