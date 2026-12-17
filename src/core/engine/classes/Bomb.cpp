#include "Bomb.hpp"

#include "core/engine/Engine.hpp"
#include "core/offsets/Dumper.hpp"

bool Bomb::Update() {

	auto p = Engine::GetProcess();

	if (!p)
		return false;

	auto client = Engine::GetClient();

	auto c4_ptr = p->read<uintptr_t>(client.base + offsets::weaponC4);
	if (c4_ptr) {
		if (auto e = p->read<uintptr_t>(c4_ptr))
			carrier = static_cast<uintptr_t>(p->read<int>(e + 0x520));
	}

	this->address = offsets::plantedC4 ? p->read<uintptr_t>(client.base + offsets::plantedC4) : 0;
	this->is_planted = (this->address != 0);

	if (!this->is_planted) {
		Bomb::prev_is_planted = false;
		return true;
	}

	auto site = p->read<uint32_t>(this->address + offsets::bomb::m_nBombSite);
	this->site = (site == 1) ? BombSite::B : BombSite::A;

	auto node = p->read<uintptr_t>(this->address + offsets::pawn::m_pGameSceneNode);

	if (node)
		this->pos = p->read<Vec3_t>(node + offsets::bomb::m_vecAbsOrigin);

	if (!Bomb::prev_is_planted)
		plant_time = std::time(nullptr);

	this->time_left = std::max(0.0f, 41.0f - static_cast<float>(std::time(nullptr) - plant_time));

	Bomb::prev_is_planted = true;
	return true;
}

std::time_t Bomb::plant_time{};
bool Bomb::prev_is_planted = false;
