#include "Cache.hpp"

#include "core/engine/Engine.hpp"
#include "core/offsets/Dumper.hpp"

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
    next.globals.Update();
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
        const uint64_t local_bit = 1ULL << next.local.index;
        for (auto& pl : next.players) {
            pl.spotted = (pl.spotted_mask & local_bit) != 0;
        }
    }

    {
        std::lock_guard<std::mutex> lock(mtx);
        published = std::move(next);
    }

    last = now;
    return true;
}
