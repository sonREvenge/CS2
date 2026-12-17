#pragma once
#include "core/engine/classes/Bones.hpp"
#include "core/engine/classes/Weapon.hpp"
#include "core/engine/classes/ObserverServices.hpp"

class Player {
public:
    Player() {}
    Player(int index, uintptr_t el, uintptr_t le)
        : index(index), entity_list(el), list_entry(le){}

    bool Update();
    bool GetBounds(view_matrix_t matrix, Vec2_t size, std::pair<Vec2_t, Vec2_t>& bounds) const;
public:
    int8_t index = -1;

    Vec3_t pos{};
    Vec3_t vel{};
    Vec3_t aim_punch{};

    int ping = 0;
    int team = 0;
    int health = 0;
    int armor = 0;
    int money = 0;
    int shots_fired = 0;
    int crosshair_entity_id = -1;
    uint32_t flags = 0;
    uint64_t spotted_mask = 0;

    bool bot = true;
    bool alive = false;
    bool scoped = false;
    bool flashed = false;
    bool spotted = false;
    bool defusing = false;
    bool localplayer = false;
    bool has_c4 = false;

    char name[32]{};

    uint64_t steam_id{};

    Weapon weapon;
    int32_t ammo{};
    bool is_reloading{};

    std::array<bone_pos, 30> bone_list{};
    bool has_bones = false;

    int pawn_controller_addr{};
    ObserverServices observer_services;

    uintptr_t GetPawnAddress() const { return pawn; }
private:
    uintptr_t list_entry{};
    uintptr_t entity_list{};

    uintptr_t pawn{};
    uintptr_t controller{};
private:
    bool GetPawn();
    bool GetController();

    bool UpdatePawn();
    bool UpdateWeapon();
    bool UpdateSkeleton();
    bool UpdateController();
    bool UpdateObserverServices();
};
