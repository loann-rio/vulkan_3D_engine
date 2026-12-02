#pragma once

#include <unordered_map>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <queue>
#include <vector>
#include <utility>
#include <memory>
#include <string>
#include <glm/fwd.hpp>


#include "../model/ModelAsset.h"
#include "../model/ModelBuilder.h"


struct ModelInstance {
    glm::vec4 position;
    glm::vec4 rotation;
    glm::vec4 scale;
};

class ThreadPool;

class ModelManager {

    struct CacheEntry {
        std::unique_ptr<ModelAsset> model;
        size_t refCount = 0;
    };

public:
    using ModelID = uint64_t;

    struct UploadedModel {
        ModelAsset* model;
        std::string targetScene;
        ModelID key;
    };

    explicit ModelManager();

    ModelID create(ModelBuilder& builder, ThreadPool& pool);
    ModelAsset* get(const ModelID id) const;

    void remove(const ModelID id);
    void removeAll();

    void setCurrentTargetScene(const std::string& sceneName) { currentTargetScene = sceneName; }

    void uploadPendingModels(std::vector<std::unique_ptr<UploadedModel>>& uploaded);

private:

    struct ModelToBeUploaded {
        ModelToBeUploaded(ModelBuilder&& builder, std::string targetScene, ModelID key)
            : builder(std::move(builder)), targetScene(std::move(targetScene)), key(key) {}

        ModelBuilder builder;
        std::string targetScene;
        ModelManager::ModelID key;

        std::atomic<bool> isDecoded{ false };
        std::atomic<bool> buildFailed{ false };
    };

    static const int maxUploadsPerFrame = 5;

    mutable std::mutex mutex;
    std::unordered_map<size_t, CacheEntry> cache;

    std::queue<std::shared_ptr<ModelToBeUploaded>> modelsToBeUploaded{};

    std::string currentTargetScene = "default";
};
