#include "Cache.hpp"

#include "core/engine/Engine.hpp"
#include "core/offsets/Dumper.hpp"
#include "core/vischeck/VisCheckManager.hpp"

#define MAX_CLIENTS 64

bool Cache::Refresh() {
    return Get().RefreshImpl();
}

Snapshot Cache::CopySnapshot() {
    std::lock_guard<std::mutex> lock(Get().mtx);
    return Get().published;
}

bool Cache::RefreshImpl() {
    auto p = Engine::GetProcess();

    if (!p)
        return false;

    auto now = steady_clock::now();

    Game game{};
    if (!game.Update())
        return false;

    auto interval = 5ms;
#ifdef _DEBUG
    {
        std::lock_guard lock(cfg::mutex);
        interval = cfg::dev::cache_refresh_rate * 1ms;
    }
#endif
    if (now - last < interval) {
        std::lock_guard lock(mtx);
        published.game.view_matrix = game.view_matrix;
        return true;
    }

    Snapshot next{};
    const bool has_entities = game.UpdateEntityList();
    next.game = game;
    if (next.globals.Update() && next.globals.in_match)
        VisCheckManager::OnMapChanged(next.globals.map_name);
    next.bomb.Update();

    if (has_entities) {
        next.players.reserve(MAX_CLIENTS);
        for (int i = 0; i < MAX_CLIENTS; i++) {
            auto player = Player(i, game.entity_list, game.list_entry);

            if (!player.Update())
                continue;

            if (player.localplayer)
                next.local = player;

            player.has_c4 = (next.bomb.carrier != 0 && static_cast<uintptr_t>(player.pawn_controller_addr) == next.bomb.carrier);

            next.players.push_back(std::move(player));
        }
    }

    if (next.local.index >= 0 && next.local.index < 64) {
        static std::array<uint8_t, MAX_CLIENTS> vis_hold{};
        const uint64_t local_bit = 1ULL << next.local.index;
        const bool vis_ready = VisCheckManager::IsReady() && next.local.alive;
        const Vec3_t eye_pos = next.local.has_bones
            ? next.local.bone_list[bone_index::head].pos
            : next.local.pos + Vec3_t(0.0f, 0.0f, 64.0f);

        for (auto& pl : next.players) {
            bool is_vis = (pl.spotted_mask & local_bit) != 0;
            if (vis_ready && pl.alive && !pl.localplayer) {
                if (pl.has_bones) {
                    is_vis = VisCheckManager::IsVisible(eye_pos, pl.bone_list[bone_index::head].pos)
                        || VisCheckManager::IsVisible(eye_pos, pl.bone_list[bone_index::chest].pos)
                        || VisCheckManager::IsVisible(eye_pos, pl.bone_list[bone_index::shoulder_L].pos)
                        || VisCheckManager::IsVisible(eye_pos, pl.bone_list[bone_index::shoulder_R].pos)
                        || VisCheckManager::IsVisible(eye_pos, pl.bone_list[bone_index::pelvis].pos);
                }
                else {
                    is_vis = VisCheckManager::IsVisible(eye_pos, pl.pos + Vec3_t(0.0f, 0.0f, 64.0f))
                        || VisCheckManager::IsVisible(eye_pos, pl.pos + Vec3_t(0.0f, 0.0f, 45.0f));
                }

                if (pl.index >= 0 && pl.index < MAX_CLIENTS) {
                    auto& hold = vis_hold[pl.index];
                    if (is_vis)
                        hold = 6;
                    else if (hold > 0)
                        --hold;
                    is_vis = hold > 0;
                }
            }
            else if (pl.index >= 0 && pl.index < MAX_CLIENTS) {
                vis_hold[pl.index] = 0;
            }
            pl.spotted = is_vis;
        }
    }

    {
        std::lock_guard<std::mutex> lock(mtx);
        published = std::move(next);
    }

    last = now;
    return true;
}
