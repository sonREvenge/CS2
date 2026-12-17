#pragma once

#include "VisCheck.hpp"
#include "core/engine/types/Vec3.hpp"

#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

class VisCheckManager {
public:
    static void OnMapChanged(const char* mapName);
    static void Shutdown();
    static bool IsReady();
    static std::string GetLoadedMap();
    static bool IsVisible(const Vec3_t& from, const Vec3_t& to);

private:
    VisCheckManager() = default;
    ~VisCheckManager();

    static VisCheckManager& Get();

    void LoadAsync(std::string map);

    std::mutex mtx_;
    std::shared_ptr<VisCheck> vis_;
    std::string loadedMap_;
    std::string pendingMap_;
    std::atomic<bool> loading_{ false };
    std::jthread worker_;
};
