#include "TextureManager.h"

#include <memory>
#include <mutex>
#include <unordered_map>
#include <utility>

#include "../Textures/TextureBuilder.h"
#include "../Textures/TextureObject.h"
#include "ThreadPool.h"

TextureManager::TextureManager()
{
	cache = std::unordered_map<size_t, CacheEntry>{};
}

TextureManager::TextureID TextureManager::create(TextureBuilder& builder, ThreadPool& pool)
{
    TextureManager::TextureID key = builder.hash();

	{
        std::lock_guard<std::mutex> lock(mutex);
        auto it = cache.find(key);
        if (it != cache.end()) {
            it->second.refCount++;
            return key;
        }
    }

    auto pending = std::make_shared<TextureToBeUploaded>(std::move(builder), key);

    {
        std::lock_guard<std::mutex> lock(mutex);
        cache[key] = { nullptr, 1 };
        texturesToBeUploaded.push(pending);
    }

    pool.enqueue([pending] {
        if (pending->builder.build())
            pending->isDecoded.store(true, std::memory_order_release);
        else
            pending->buildFailed.store(true, std::memory_order_release);
    }, TaskPriority::Normal);

    return key;
}

TextureManager::TextureID TextureManager::createNow(TextureBuilder& builder)
{
    std::lock_guard<std::mutex> lock(mutex);

    TextureManager::TextureID key = builder.hash();

    auto it = cache.find(key);
    if (it != cache.end()) {
        it->second.refCount++;
        return key;
    }

    builder.build();
    std::unique_ptr<TextureObject> texture = builder.uploadTexture();

    if (!texture)
        return 0;

    cache[key] = { std::move(texture), 1 };

    return key;
}

void TextureManager::uploadPendingTextures()
{
    // grab val
    std::queue<std::shared_ptr<TextureToBeUploaded>> pendings;
    {
        std::lock_guard<std::mutex> lock(mutex);
        std::swap(pendings, texturesToBeUploaded);
    }

    int uploadCount = 0;

    while (!pendings.empty())
    {
        std::shared_ptr<TextureToBeUploaded> pending = std::move(pendings.front());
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
            texturesToBeUploaded.push(std::move(pending));
            continue;
        }

        // upload
        std::lock_guard<std::mutex> lock(mutex);
        auto it = cache.find(pending->key);
        if (it == cache.end())
            continue;

        it->second.texture = pending->builder.uploadTexture();
        uploadCount++;

        if (!it->second.texture)
            cache.erase(it);
    }
}

TextureObject* TextureManager::get(const TextureID id) const
{
    std::lock_guard<std::mutex> lock(mutex);
    auto it = cache.find(id);
    return (it != cache.end()) ? it->second.texture.get() : nullptr;
}

bool TextureManager::isPending(const TextureID id) const
{
    std::lock_guard<std::mutex> lock(mutex);
    auto it = cache.find(id);
    return it != cache.end() && !it->second.texture;
}

void TextureManager::remove(const TextureID id)
{
    std::lock_guard<std::mutex> lock(mutex);
    auto it = cache.find(id);
    if (it == cache.end())
        return; // unknown ID

    it->second.refCount--;
    if (it->second.refCount == 0)
        cache.erase(it);
            
}

void TextureManager::removeAll()
{
    std::lock_guard<std::mutex> lock(mutex);
    cache.clear();
}
