#include "pch.h"

#include "../src/model/Animation/Animation.h"
#include "../src/model/Decoder/GlTFModelDecoder.h"

#include <glm/gtc/matrix_transform.hpp>


static AnimationClip translationClip(AnimationSampler::InterpolationType interpolation) {
    AnimationSampler sampler;
    sampler.interpolation = interpolation;
    sampler.inputs  = { 0.f, 1.f, 2.f };
    sampler.outputs = { glm::vec4(0.f), glm::vec4(10.f, 0.f, 0.f, 0.f), glm::vec4(20.f, 0.f, 0.f, 0.f) };

    AnimationClip clip;
    clip.samplers.push_back(sampler);
    clip.channels.push_back({ AnimationChannel::TRANSLATION, 0, 0 });
    clip.start = 0.f;
    clip.end   = 2.f;
    return clip;
}

static Skeleton singleNodeSkeleton() {
    Skeleton skeleton;
    skeleton.nodes.resize(1);
    skeleton.evalOrder   = { 0 };
    skeleton.matrixCount = 1;
    skeleton.clips.push_back(translationClip(AnimationSampler::LINEAR));
    return skeleton;
}


TEST(Animation, LinearInterpolatesBetweenKeys) {
    AnimationClip clip = translationClip(AnimationSampler::LINEAR);
    std::vector<NodePose> pose(1);

    animation::sampleClip(clip, 0.5f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 5.f);

    animation::sampleClip(clip, 1.75f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 17.5f);
}

TEST(Animation, ClampsOutsideOfKeys) {
    AnimationClip clip = translationClip(AnimationSampler::LINEAR);
    std::vector<NodePose> pose(1);

    animation::sampleClip(clip, -1.f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 0.f);

    animation::sampleClip(clip, 5.f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 20.f);
}

TEST(Animation, StepKeepsPreviousKey) {
    AnimationClip clip = translationClip(AnimationSampler::STEP);
    std::vector<NodePose> pose(1);

    animation::sampleClip(clip, 1.9f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 10.f);
}

TEST(Animation, CubicSplineWithFlatTangentsHitsMidpoint) {
    AnimationClip clip;
    AnimationSampler sampler;
    sampler.interpolation = AnimationSampler::CUBICSPLINE;
    sampler.inputs  = { 0.f, 1.f };
    sampler.outputs = {
        glm::vec4(0.f), glm::vec4(0.f), glm::vec4(0.f),
        glm::vec4(0.f), glm::vec4(10.f, 0.f, 0.f, 0.f), glm::vec4(0.f)
    };
    clip.samplers.push_back(sampler);
    clip.channels.push_back({ AnimationChannel::TRANSLATION, 0, 0 });

    std::vector<NodePose> pose(1);

    animation::sampleClip(clip, 0.5f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 5.f);

    animation::sampleClip(clip, 1.f, pose);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 10.f);
}

TEST(Animation, LinearRotationUsesSlerp) {
    glm::quat end = glm::angleAxis(glm::radians(90.f), glm::vec3(0.f, 1.f, 0.f));

    AnimationClip clip;
    AnimationSampler sampler;
    sampler.inputs  = { 0.f, 1.f };
    sampler.outputs = { glm::vec4(0.f, 0.f, 0.f, 1.f), glm::vec4(end.x, end.y, end.z, end.w) };
    clip.samplers.push_back(sampler);
    clip.channels.push_back({ AnimationChannel::ROTATION, 0, 0 });

    std::vector<NodePose> pose(1);
    animation::sampleClip(clip, 0.5f, pose);

    EXPECT_NEAR(glm::degrees(glm::angle(pose[0].rotation)), 45.f, 1e-3f);
    EXPECT_NEAR(glm::length(pose[0].rotation), 1.f, 1e-5f);
}

TEST(Animation, ScaleChannelWritesScale) {
    AnimationClip clip = translationClip(AnimationSampler::LINEAR);
    clip.channels[0].path = AnimationChannel::SCALE;

    std::vector<NodePose> pose(1);
    animation::sampleClip(clip, 1.f, pose);

    EXPECT_FLOAT_EQ(pose[0].scale.x, 10.f);
    EXPECT_FLOAT_EQ(pose[0].translation.x, 0.f);
}

TEST(Animation, InvalidChannelIsIgnored) {
    AnimationClip clip = translationClip(AnimationSampler::LINEAR);
    clip.channels.push_back({ AnimationChannel::TRANSLATION, 5, 0 });
    clip.channels.push_back({ AnimationChannel::TRANSLATION, 0, 3 });

    std::vector<NodePose> pose(1);
    animation::sampleClip(clip, 1.f, pose);

    EXPECT_FLOAT_EQ(pose[0].translation.x, 10.f);
}

TEST(Animation, GlobalMatricesFollowParents) {
    Skeleton skeleton;
    skeleton.nodes.resize(2);
    skeleton.nodes[1].parent = 0;
    skeleton.evalOrder = { 0, 1 };

    std::vector<NodePose> pose(2);
    pose[0].translation = { 1.f, 0.f, 0.f };
    pose[1].translation = { 0.f, 2.f, 0.f };

    glm::mat4 globals[2];
    animation::computeGlobalMatrices(skeleton, pose, globals);

    EXPECT_FLOAT_EQ(globals[0][3].x, 1.f);
    EXPECT_FLOAT_EQ(globals[1][3].x, 1.f);
    EXPECT_FLOAT_EQ(globals[1][3].y, 2.f);
}

TEST(Animation, JointMatricesApplyInverseBind) {
    Skin skin;
    skin.joints = { 1 };
    skin.inverseBindMatrices = { glm::translate(glm::mat4(1.f), glm::vec3(-3.f, 0.f, 0.f)) };

    glm::mat4 globals[2] = { glm::mat4(1.f), glm::translate(glm::mat4(1.f), glm::vec3(3.f, 0.f, 0.f)) };
    glm::mat4 joints[1];

    animation::computeJointMatrices(skin, globals, joints);

    EXPECT_EQ(joints[0], glm::mat4(1.f));
}


TEST(Animator, DoesNothingUntilPlayed) {
    Skeleton skeleton = singleNodeSkeleton();
    Animator animator;
    animator.init(skeleton);

    EXPECT_FALSE(animator.isPlaying());
    EXPECT_FALSE(animator.update(0.5f, skeleton));
    EXPECT_EQ(animator.matrices().size(), 1u);
    EXPECT_EQ(animator.matrices()[0], glm::mat4(1.f));
}

TEST(Animator, PlaysOnceAndStopsAtEnd) {
    Skeleton skeleton = singleNodeSkeleton();
    Animator animator;
    animator.init(skeleton);
    animator.play(0, false);

    EXPECT_TRUE(animator.update(0.5f, skeleton));
    EXPECT_FLOAT_EQ(animator.matrices()[0][3].x, 0.f);

    EXPECT_TRUE(animator.update(0.5f, skeleton));
    EXPECT_FLOAT_EQ(animator.matrices()[0][3].x, 5.f);

    EXPECT_TRUE(animator.update(5.f, skeleton));
    EXPECT_FLOAT_EQ(animator.matrices()[0][3].x, 20.f);
    EXPECT_FALSE(animator.isPlaying());
}

TEST(Animator, LoopWrapsTime) {
    Skeleton skeleton = singleNodeSkeleton();
    Animator animator;
    animator.init(skeleton);
    animator.play(0, true);

    animator.update(0.f, skeleton);
    animator.update(2.5f, skeleton);

    EXPECT_FLOAT_EQ(animator.matrices()[0][3].x, 5.f);
    EXPECT_TRUE(animator.isPlaying());
}

TEST(Animator, StopAndInvalidClip) {
    Skeleton skeleton = singleNodeSkeleton();
    Animator animator;
    animator.init(skeleton);

    animator.play(0);
    animator.stop();
    EXPECT_FALSE(animator.update(0.1f, skeleton));

    animator.play(7);
    EXPECT_FALSE(animator.update(0.1f, skeleton));
    EXPECT_FALSE(animator.isPlaying());
}

TEST(Animator, AnimatesGltfSkeleton) {
    DecodedModel model = GlTFModelDecoder().decode("assets/model/2.0/Fox/glTF/Fox.gltf");

    Animator animator;
    animator.init(model.skeleton);
    std::vector<glm::mat4> restMatrices = animator.matrices();

    animator.play(0);
    animator.update(0.f, model.skeleton);
    animator.update(0.3f, model.skeleton);

    EXPECT_EQ(animator.matrices().size(), model.skeleton.matrixCount);
    EXPECT_NE(animator.matrices(), restMatrices);
}
