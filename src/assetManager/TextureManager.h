#pragma once

#include "../Textures/TextureBuilder.h"
#include "../Textures/TextureObject.h"

#include <unordered_map>
#include <mutex>
#include <atomic>
#include <queue>

class ThreadPool;

class TextureManager {

    struct CacheEntry {
        std::unique_ptr<TextureObject> texture;
		size_t refCount = 0;
	};

public:

    using TextureID = uint64_t;
    static const uint16_t InvalidTextureID = 0;

    explicit TextureManager();

    TextureID create(TextureBuilder& builder, ThreadPool& pool);
    TextureID createNow(TextureBuilder& builder);
    void uploadPendingTextures();

    TextureObject* get(const TextureID id) const;
    bool isPending(const TextureID id) const;

    void remove(const TextureID id);
    void removeAll();

    void setCurrentTargetScene(const std::string& sceneName) { currentTargetScene = sceneName; }

private:
    struct TextureToBeUploaded {
        TextureToBeUploaded(TextureBuilder&& builder, TextureID key)
            : builder(std::move(builder)), key(key) {}

        TextureBuilder builder;
        TextureManager::TextureID key;

        std::atomic<bool> isDecoded{ false };
        std::atomic<bool> buildFailed{ false };
    };

    static const int maxUploadsPerFrame = 5;

    mutable std::mutex mutex;
    std::unordered_map<size_t, CacheEntry> cache;

    std::queue<std::shared_ptr<TextureToBeUploaded>> texturesToBeUploaded{};

    std::string currentTargetScene = "default";
};
