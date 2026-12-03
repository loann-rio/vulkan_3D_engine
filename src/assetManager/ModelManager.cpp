#include "ModelManager.h"

#include "../model/ModelAsset.h"
#include "../model/ModelBuilder.h"
#include "ThreadPool.h"

#include <mutex>
#include <memory>
#include <utility>
#include <unordered_map>
#include <queue>
#include <string>



ModelManager::ModelManager()
{
    cache = std::unordered_map<size_t, CacheEntry>{};
}

ModelManager::ModelID ModelManager::create(ModelBuilder& builder, ThreadPool& pool)
{
    ModelManager::ModelID key = builder.hash();

    {
        std::lock_guard<std::mutex> lock(mutex);
        auto it = cache.find(key);
        if (it != cache.end()) {
            it->second.refCount++;
            return key;
        }
    }

    auto pending = std::make_shared<ModelToBeUploaded>(std::move(builder), currentTargetScene, key);

    {
        std::lock_guard<std::mutex> lock(mutex);
        cache[key] = { std::make_unique<ModelAsset>(), 1 };
        modelsToBeUploaded.push(pending);
    }

    std::string targetScene = currentTargetScene;
    pool.enqueue([pending, targetScene] {
        if (pending->builder.decodeModel(targetScene))
            pending->isDecoded.store(true, std::memory_order_release);
        else
            pending->buildFailed.store(true, std::memory_order_release);
    }, TaskPriority::Normal);

    return key;
}

ModelAsset* ModelManager::get(const ModelID id) const
{
    std::lock_guard<std::mutex> lock(mutex);
    auto it = cache.find(id);
    return (it != cache.end()) ? it->second.model.get() : nullptr;
}

void ModelManager::remove(const ModelID id)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto it = cache.find(id);
    if (it == cache.end())
        return; // unknown ID

    it->second.refCount--;
    if (it->second.refCount == 0)
        cache.erase(it);
       
}

void ModelManager::removeAll()
{
    std::lock_guard<std::mutex> lock(mutex);
    cache.clear();
}

void ModelManager::uploadPendingModels(std::vector<std::unique_ptr<UploadedModel>>& uploaded)
{
    // grab val
    std::queue<std::shared_ptr<ModelToBeUploaded>> pendings;
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::swap(pendings, modelsToBeUploaded);
    }

    int uploadCount = 0;

    while (!pendings.empty())
    {
        std::shared_ptr<ModelToBeUploaded> pending = std::move(pendings.front());
        pendings.pop();

        // failed
        if (pending->buildFailed.load(std::memory_order_acquire))
        {
            std::lock_guard<std::mutex> lock(mutex);
            cache.erase(pending->key);
            continue;
        }

        // not finished or upload limit reached
        if (!pending->isDecoded.load(std::memory_order_acquire) || uploadCount == maxUploadsPerFrame)
        {
            std::lock_guard<std::mutex> lock(mutex);
            modelsToBeUploaded.push(std::move(pending));
            continue;
        }

        // upload
        if (auto asset = get(pending->key))
        {
            pending->builder.uploadModel(asset, pending->targetScene);
            uploadCount++;

            uploaded.push_back(std::make_unique<UploadedModel>(UploadedModel{ asset, pending->targetScene, pending->key }));
        }
    }
}
