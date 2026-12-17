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
private:
    Esp() {};

    static Esp& GetInstance()
    {
        static Esp i{};
        return i;
    }

    bool InitImpl();
    void RenderImpl();

    void RenderPlayer(const Player& player, bool mate = false);
    void RenderPlayerBones(const Player& player, bool mate = false);
    void RenderPlayerBars(const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds);
    void RenderPlayerFlags(const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds, bool mate = false);
    void RenderBombBox(const Bomb& bomb);
    void RenderPlayerTracker(const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds, bool mate = false);
    void RenderPlayerTracers(const Player& source, const Player& player, bool mate = false);

	void RenderCrosshair(const Player& local);
};
