#include "GameObjectManager.h"

#include <stdexcept>
#include <string>
#include <memory>

#include "../objects/GameObject.h"
#include "../base/Input.h"
#include "ThreadPool.h"


GameObject* GameObjectManager::add(std::unique_ptr<GameObject> object)
{
    if (!object) {
        throw std::invalid_argument("Cannot add a null GameObject");
    }

    const ObjectId id = object->getId();
    if (objects_.find(id) != objects_.end()) {
        throw std::invalid_argument("A GameObject with this ID is already managed");
    }

    const std::string name = object->getName();
    if (!name.empty() && idsByName_.find(name) != idsByName_.end()) {
        throw std::invalid_argument("A GameObject with this name is already managed");
    }

    auto [objectIt, inserted] = objects_.emplace(id, std::move(object));
    if (!inserted) {
        throw std::invalid_argument("A GameObject with this ID is already managed");
    }

    try {
        indexObject(*objectIt->second);
    }
    catch (...) {
        objects_.erase(objectIt);
        throw;
    }

    return objectIt->second.get();
}

GameObject* GameObjectManager::find(ObjectId id) noexcept
{
	auto it = objects_.find(id);
	return (it != objects_.end()) ? it->second.get() : nullptr;
}

GameObject* GameObjectManager::findByName(const std::string& name) noexcept
{
	auto it = idsByName_.find(name);
    if (it == idsByName_.end())
        return nullptr;
	return find(it->second);
}

bool GameObjectManager::remove(ObjectId id) noexcept
{
    const auto it = objects_.find(id);
    if (it == objects_.end()) {
        return false;
    }

    unindexObject(*it->second);
    objects_.erase(it);
    return true;
}

bool GameObjectManager::removeByName(const std::string& name) noexcept
{
    const auto it = idsByName_.find(name);
    return it != idsByName_.end() && remove(it->second);
}

void GameObjectManager::update(ThreadPool& threadPool, Input& input, float deltaTime)
{
    std::vector<GameObject::id_t> toRemove;

    for (auto obj : getByType<GameObject>()) {
        if (!obj->toBeRemoved) {
            obj->loop(input);
            continue;
        }

        // Handle removal
        if (obj->getType() == GameObjectType::MODEL) {
            auto* modelObj = dynamic_cast<GameObjectModel*>(obj);
            if (modelObj->show) {
                modelObj->show = false; // Hide first to avoid descriptor issues
                continue;
            }
        }

        toRemove.push_back(obj->getId());
    }

    // Remove after iteration
    for (auto id : toRemove) {
        remove(id);
    }

    // update GLTF game objects
    {
        std::vector<GameObjectModel*> objects = getByType<GameObjectModel>();
        const size_t batchSize = objects.size() / (threadPool.size() + 1) + 1;

        for (size_t start = 0; start < objects.size(); start += batchSize) {
            const size_t end = std::min(start + batchSize, objects.size());

            threadPool.enqueue([&objects, start, end, deltaTime]() {
                for (size_t i = start; i < end; ++i) {
                    objects[i]->update(deltaTime);
                }
            }, TaskPriority::High, "GameObjectUpdate");
        }

        threadPool.join("GameObjectUpdate");
    }
}

void GameObjectManager::indexObject(GameObject& object)
{
    const std::string name = object.getName();
    if (name.empty()) {
        return;
    }

    const auto [it, inserted] = idsByName_.emplace(name, object.getId());
    if (!inserted) {
        throw std::invalid_argument("A GameObject with this name is already managed");
    }
}

void GameObjectManager::unindexObject(GameObject& object)
{
    for (auto it = idsByName_.begin(); it != idsByName_.end();) {
        if (it->second == object.getId()) {
            it = idsByName_.erase(it);
        }
        else {
            ++it;
        }
    }
}
