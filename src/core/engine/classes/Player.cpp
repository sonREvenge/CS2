#include "Player.hpp"

#include "Weapon.hpp"
#include "core/engine/Engine.hpp"
#include "core/offsets/Dumper.hpp"

#include "core/engine/classes/ObserverServices.hpp"

bool Player::Update() {
	if (!Engine::GetProcess())
		return false;

	if (!GetController())
		return false;

	if (!GetPawn())
		return false;

	if (!UpdateController())
		return false;

	if (!UpdatePawn())
		return false;

	return true;
}

bool Player::GetController() {
	auto p = Engine::GetProcess();
	this->controller = p->read<DWORD64>(list_entry + (index + 1) * 0x70);

	return this->controller != 0;
}

bool Player::GetPawn() {
	auto p = Engine::GetProcess();
	auto entity_pawn_address = p->read<uintptr_t>(controller + offsets::controller::m_hPawn);

	if (!entity_pawn_address)
		return false;

	this->pawn_controller_addr = static_cast<int>(entity_pawn_address);

	auto entity_pawn_list_entry = p->read<uintptr_t>(this->entity_list + 0x10 + 0x8 * ((entity_pawn_address & 0x7FFF) >> 9));

	if (!entity_pawn_list_entry)
		return false;

	this->pawn = p->read<uintptr_t>(entity_pawn_list_entry + 0x70 * (entity_pawn_address & 0x1FF));

	return this->pawn != 0;
}

bool Player::UpdateController() {
	auto p = Engine::GetProcess();

	this->steam_id = p->read<uint64_t>(controller + offsets::controller::m_steamID);
	this->bot = this->steam_id == 0;

	if (!p->read_raw(controller + offsets::controller::m_iszPlayerName, this->name, sizeof(this->name) - 1))
		return false;
	this->name[sizeof(this->name) - 1] = '\0';

	this->localplayer = p->read<bool>(controller + offsets::controller::m_bIsLocalPlayerController);
	this->ping = p->read<int>(controller + offsets::controller::m_iPing);

	auto money_services = p->read<uintptr_t>(controller + offsets::controller::m_pInGameMoneyServices);

	if (money_services)
		this->money = p->read<int>(money_services + offsets::controller::m_iAccount);

	return true;
}

bool Player::UpdatePawn() {
	auto p = Engine::GetProcess();

	this->health = p->read<int>(pawn + offsets::pawn::m_iHealth);
	this->alive = health != 0;

	UpdateObserverServices();

	if (!alive)
		return true;

	this->team = p->read<uint8_t>(pawn + offsets::pawn::m_iTeamNum);
	if (this->team < 2 || this->team > 3) {
		LOGF(FATAL,
			"Invalid player team ({}) for entity index({}) (under 2 or over 3); game structures may have changed",
			this->team, index
		);
		return false;
	}

	this->pos = p->read<Vec3_t>(pawn + offsets::pawn::m_vOldOrigin);

	if (this->pos.zero())
		return false;

	this->vel = p->read<Vec3_t>(pawn + offsets::pawn::m_vecAbsVelocity);

	this->armor = p->read<int>(pawn + offsets::pawn::m_ArmorValue);
	this->defusing = p->read<bool>(pawn + offsets::pawn::m_bIsDefusing);
	this->spotted_mask = p->read<uint64_t>(pawn + offsets::pawn::m_entitySpottedState + offsets::pawn::m_bSpottedByMask);
	this->spotted = this->spotted_mask != 0;
	this->flashed = p->read<float>(pawn + offsets::pawn::m_flFlashOverlayAlpha) > 0;
	this->scoped = p->read<bool>(pawn + offsets::pawn::m_bIsScoped);
	this->flags = p->read<uint32_t>(pawn + offsets::pawn::m_fFlags);

	if (this->localplayer) {
		this->shots_fired = p->read<int>(pawn + offsets::pawn::m_iShotsFired);
		this->crosshair_entity_id = p->read<int>(pawn + offsets::pawn::m_iIDEntIndex);

		if (auto punch_services = p->read<uintptr_t>(pawn + offsets::pawn::m_pAimPunchServices)) {
			const Vec3_t pred = p->read<Vec3_t>(punch_services + offsets::pawn::m_predictableBaseAngle);
			const Vec3_t unpred = p->read<Vec3_t>(punch_services + offsets::pawn::m_unpredictableBaseAngle);
			this->aim_punch = pred + unpred;
		}
		else {
			this->aim_punch = {};
		}
	}

	if (!UpdateSkeleton()) {
		LOGF(FATAL, "Failed to update skeleton");
		return false;
	}

	if (!UpdateWeapon())
		return false;

	return true;
}

bool Player::UpdateSkeleton() {
	auto p = Engine::GetProcess();

	auto game_scene = p->read<DWORD64>(this->pawn + offsets::pawn::m_pGameSceneNode);

	if (!game_scene)
		return false;

	auto bone_array = p->read<DWORD64>(game_scene + (offsets::bone::m_modelState + 0x80));

	if (!bone_array)
		return false;

	bone_data raw_bones[30]{};
	if (!p->read_raw(bone_array, raw_bones, sizeof(raw_bones)))
		return false;

	for (size_t i = 0; i < bone_list.size(); ++i)
		this->bone_list[i].pos = raw_bones[i].pos;

	this->has_bones = true;
	return true;
}

bool Player::UpdateWeapon() {
	auto p = Engine::GetProcess();

	auto weapon_services = p->read<uintptr_t>(this->pawn + offsets::pawn::m_pWeaponServices);

	if (!weapon_services)
		return false;

	auto active_weapon_index = p->read<int>(weapon_services + offsets::pawn::m_hActiveWeapon);

	if (!active_weapon_index)
		return false;

	auto weapon = Weapon(this->entity_list, active_weapon_index);

	if (!weapon.Update())
		return false;

	this->weapon = weapon;
	this->ammo = weapon.ammo;
	this->is_reloading = weapon.is_reloading;

	return true;
}

bool Player::GetBounds(view_matrix_t matrix, Vec2_t size, std::pair<Vec2_t, Vec2_t>& bounds) const {
	Vec2_t origin;
	if (!matrix.wts(this->pos, size, origin, false))
		return false;

	const Vec3_t pos_top = this->has_bones
		? this->bone_list[bone_index::head].pos
		: (this->pos + Vec3_t(0.0f, 0.0f, 65.0f));

	Vec2_t top;
	if (!matrix.wts(pos_top, size, top, false))
		return false;

	const float height = origin.y - top.y;
	if (height <= 1.0f)
		return false;

	const float width = height / 2.4f;

	top.x -= width * 0.5f;
	origin.x += width * 0.5f;
	top.y -= width * 0.25f;

	bounds = { top, origin };
	return true;
}

bool Player::UpdateObserverServices() {
	auto p = Engine::GetProcess();
	if (!p)
		return false;

	DWORD64 address = p->read<DWORD64>(this->pawn + offsets::pawn::m_pObserverServices);
	if (!address)
		return false;

	this->observer_services.SetAddress(address);
	return this->observer_services.Update();
}
