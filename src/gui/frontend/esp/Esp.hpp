#pragma once

#include "core/engine/cache/Cache.hpp"

class Esp {
public:
    ~Esp() = default;
    Esp(const Esp&) = delete;
    Esp(Esp&&) = delete;
    Esp& operator=(const Esp&) = delete;
    Esp& operator=(Esp&&) = delete;

    static bool Init();
    static void Render();

private:
    ImVec2 displaySize{};
    ImFont* font;
    ImFont* font_merged_icons;
    ImDrawList* d;

    view_matrix_t matrix;

    struct SoundMarker {
        Vec3_t pos{};
        std::chrono::steady_clock::time_point birth{};
        int kind = 0;
    };

    struct HitMarker {
        Vec3_t pos{};
        std::chrono::steady_clock::time_point birth{};
        int damage = 0;
    };

    struct PlayerTrack {
        int last_health = -1;
        int last_ammo = -1;
        bool was_reloading = false;
        bool seen_alive = false;
        std::chrono::steady_clock::time_point last_footstep{};
    };

    std::array<PlayerTrack, 64> tracks{};
    std::vector<SoundMarker> sound_markers{};
    std::vector<HitMarker> hit_markers{};
private:
    Esp() {};

    static Esp& GetInstance()
    {
        static Esp i{};
        return i;
    }

    bool InitImpl();
    void RenderImpl();

    void RenderPlayer(const Player& local, const Player& player, bool mate = false);
    void RenderPlayerBox3D(const Player& player, const color_t& color);
    void RenderPlayerBones(const Player& player, bool mate = false);
    void RenderPlayerBars(const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds);
    void RenderPlayerFlags(const Player& local, const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds, bool mate = false);
    void RenderOffscreenArrow(const Player& local, const Player& player);
    void RenderSoundAndHitMarkers(const std::chrono::steady_clock::time_point& now);
    void RenderBombBox(const Bomb& bomb);
    void RenderPlayerTracker(const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds, bool mate = false);
    void RenderPlayerTracers(const Player& source, const Player& player, bool mate = false);

	void RenderCrosshair(const Player& local);
	void RenderRecoilCrosshair(const Player& local);
};
