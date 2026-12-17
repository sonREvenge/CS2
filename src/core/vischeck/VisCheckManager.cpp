#include "VisCheckManager.hpp"

#include "core/logger/LogHelper.hpp"

#include <cctype>
#include <filesystem>

namespace {
    std::string TrimMapName(const char* mapName) {
        if (!mapName)
            return {};
        std::string map(mapName);
        if (const auto nul = map.find('\0'); nul != std::string::npos)
            map.resize(nul);
        if (map.starts_with("maps/"))
            map.erase(0, 5);
        if (map.size() > 4 && map.ends_with(".vpk"))
            map.resize(map.size() - 4);
        return map;
    }

    bool IsValidMap(const std::string& map) {
        if (map.empty() || map.front() == '<' || map == "lobby")
            return false;
        for (unsigned char c : map) {
            if (!std::isalnum(c) && c != '_')
                return false;
        }
        return true;
    }

    std::filesystem::path ExeDir() {
        char buf[MAX_PATH]{};
        GetModuleFileNameA(nullptr, buf, sizeof(buf));
        return std::filesystem::path(buf).parent_path();
    }

    std::filesystem::path FindMapTriPath(const std::string& map) {
        const std::string file = map + ".tri";
        const auto exePath = ExeDir() / "maps" / file;
        if (std::filesystem::exists(exePath))
            return exePath;
        const auto cwdPath = std::filesystem::current_path() / "maps" / file;
        if (std::filesystem::exists(cwdPath))
            return cwdPath;
        return {};
    }
}

VisCheckManager::~VisCheckManager() {
    if (worker_.joinable())
        worker_.join();
}

VisCheckManager& VisCheckManager::Get() {
    static VisCheckManager inst;
    return inst;
}

void VisCheckManager::Shutdown() {
    auto& self = Get();
    if (self.worker_.joinable())
        self.worker_.join();
}

void VisCheckManager::OnMapChanged(const char* mapName) {
    const auto map = TrimMapName(mapName);
    if (!IsValidMap(map))
        return;
    Get().LoadAsync(map);
}

bool VisCheckManager::IsReady() {
    auto& self = Get();
    std::lock_guard lock(self.mtx_);
    return self.vis_ && self.vis_->IsReady();
}

std::string VisCheckManager::GetLoadedMap() {
    auto& self = Get();
    std::lock_guard lock(self.mtx_);
    return self.loadedMap_;
}

bool VisCheckManager::IsVisible(const Vec3_t& from, const Vec3_t& to) {
    std::shared_ptr<VisCheck> vis;
    {
        auto& self = Get();
        std::lock_guard lock(self.mtx_);
        vis = self.vis_;
    }
    if (!vis || !vis->IsReady())
        return false;

    return vis->IsPointVisible(
        { from.x, from.y, from.z },
        { to.x, to.y, to.z }
    );
}

void VisCheckManager::LoadAsync(std::string map) {
    {
        std::lock_guard lock(mtx_);
        if (loadedMap_ == map || (pendingMap_ == map && loading_.load()))
            return;
        pendingMap_ = map;
    }

    if (worker_.joinable())
        worker_.join();

    loading_.store(true);
    worker_ = std::jthread([this, map = std::move(map)]() {
        const auto triPath = FindMapTriPath(map);
        if (!triPath.empty()) {
            auto vis = std::make_shared<VisCheck>(triPath.string());
            if (vis->IsReady()) {
                const auto triCount = vis->TriangleCount();
                {
                    std::lock_guard lock(mtx_);
                    vis_ = std::move(vis);
                    loadedMap_ = map;
                }
                LOGF(INFO, "VisCheck: loaded '{}' ({} triangles)", map, triCount);
            } else {
                std::lock_guard lock(mtx_);
                vis_.reset();
                loadedMap_.clear();
                LOGF(WARNING, "VisCheck: invalid tri file for '{}'", map);
            }
        } else {
            std::lock_guard lock(mtx_);
            vis_.reset();
            loadedMap_.clear();
            LOGF(VERBOSE, "VisCheck: no maps/{}.tri found, falling back to spotted mask", map);
        }
        loading_.store(false);
    });
}
