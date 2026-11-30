#include "ModelManager.h"

#include "../model/ModelAsset.h"
#include "../model/ModelBuilder.h"
#include "ThreadPool.h"

#include <mutex>
#include <memory>
#include <utility>
#include <unordered_map>
#include <queue>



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

    pool.enqueue([pending] {
        if (pending->builder.decodeModel())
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

std::unique_ptr<ModelManager::UploadedModel> ModelManager::uploadPendingModels()
{
    if (modelsToBeUploaded.empty()) return nullptr;


    // grab val
    std::shared_ptr<ModelToBeUploaded> pending;
    {
        std::lock_guard<std::mutex> lock(mutex);
        pending = std::move(modelsToBeUploaded.front());
        modelsToBeUploaded.pop();
    }
    
    // failed
    if (pending->buildFailed.load(std::memory_order_acquire))
    {
        std::lock_guard<std::mutex> lock(mutex);
        cache.erase(pending->key);
        return nullptr;
    }

    // not finished
    if (!pending->isDecoded.load(std::memory_order_acquire))
    {
        std::lock_guard<std::mutex> lock(mutex);
        modelsToBeUploaded.push(std::move(pending));
        return nullptr;
    }

    // upload
    if (auto asset = get(pending->key))
    {
        pending->builder.uploadModel(asset, pending->targetScene);
        return std::make_unique<ModelManager::UploadedModel>(ModelManager::UploadedModel{ asset, pending->targetScene, pending->key });
    }

    return nullptr;
}
