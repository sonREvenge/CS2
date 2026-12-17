#include "Esp.hpp"

#include "gui/renderer/Renderer.hpp"
#include "core/features/aimbot/Aimbot.hpp"
#include "assets/fonts/WeaponIcons.h"
#include "assets/fonts/Icons.h"

bool Esp::Init() {
	return GetInstance().InitImpl();
}

void Esp::Render() {
    return GetInstance().RenderImpl();
}

bool Esp::InitImpl() {
	auto& io = ImGui::GetIO();

	ImFontConfig cfg{};
	cfg.FontDataOwnedByAtlas = false;

	this->font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consola.ttf", 12.0f, &cfg);

	static const ImWchar weapon_ranges[] = { 0xE000, 0xE046, 0 };
	static const ImWchar general_ranges[] = { 0xE100, 0xE108, 0 };

	this->font_merged_icons = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consola.ttf", 16.0f, &cfg);

	ImFontConfig merge_cfg{};
	merge_cfg.FontDataOwnedByAtlas = false;
	merge_cfg.MergeMode = true;

	io.Fonts->AddFontFromMemoryTTF(
		weapon_icon_font,
		weapon_icon_font_len,
		16.0f,
		&merge_cfg,
		weapon_ranges
	);

	io.Fonts->AddFontFromMemoryTTF(
		icons_font,
		icons_font_len,
		16.0f,
		&merge_cfg,
		general_ranges
	);

	return true;
}

void Esp::RenderImpl() {
	if (!cfg::enabled)
		return;

	auto snapshot = Cache::CopySnapshot();
	auto& game = snapshot.game;
	auto& bomb = snapshot.bomb;
	auto& local = snapshot.local;
	auto& globals = snapshot.globals;
	auto& players = snapshot.players;

	ImGui::PushFont(this->font);

	displaySize = ImGui::GetIO().DisplaySize;
	this->d = ImGui::GetBackgroundDrawList();

	this->matrix = game.view_matrix;

	const auto now = std::chrono::steady_clock::now();
	constexpr uint32_t kFlagOnGround = 1u << 0;

	if (cfg::esp::sound || cfg::esp::hit_markers) {
		for (const auto& player : players) {
			if (player.localplayer || player.index < 0 || player.index >= 64)
				continue;

			auto& track = tracks[player.index];
			if (!player.alive) {
				track.seen_alive = false;
				track.last_health = -1;
				track.last_ammo = -1;
				track.was_reloading = false;
				continue;
			}

			const bool mate = player.team == local.team;
			if (!mate) {
				if (cfg::esp::sound) {
					if (cfg::esp::sound_footsteps && (player.flags & kFlagOnGround) != 0) {
						if (player.vel.length_2d() > 135.0f) {
							const float elapsed = std::chrono::duration<float>(now - track.last_footstep).count();
							if (elapsed > 0.35f) {
								track.last_footstep = now;
								if (sound_markers.size() < 64)
									sound_markers.push_back({ player.pos, now, 0 });
							}
						}
					}
					if (cfg::esp::sound_gunfire) {
						if (track.seen_alive && player.ammo >= 0 && track.last_ammo >= 0 && player.ammo < track.last_ammo && sound_markers.size() < 64)
							sound_markers.push_back({ player.pos, now, 1 });
						if (track.seen_alive && player.is_reloading && !track.was_reloading && sound_markers.size() < 64)
							sound_markers.push_back({ player.pos, now, 2 });
					}
				}

				if (cfg::esp::hit_markers && track.seen_alive && track.last_health > 0 && player.health < track.last_health) {
					const int dmg = track.last_health - player.health;
					if (dmg > 0 && dmg <= 200 && hit_markers.size() < 64) {
						const Vec3_t hit_pos = player.has_bones
							? player.bone_list[bone_index::chest].pos
							: (player.pos + Vec3_t(0.0f, 0.0f, 45.0f));
						hit_markers.push_back({ hit_pos, now, dmg });
					}
				}
			}

			track.seen_alive = true;
			track.last_health = player.health;
			track.last_ammo = player.ammo;
			track.was_reloading = player.is_reloading;
		}
	}

	RenderSoundAndHitMarkers(now);

	for (auto& player : players) {
		if (!player.alive)
			continue;

		if (player.localplayer)
			continue;

		bool mate = player.team == local.team;

		if (!cfg::esp::team && mate)
			continue;

		if (cfg::esp::spotted && !player.spotted)
			continue;

		if (
			local.observer_services.target == player.pawn_controller_addr
			&& local.observer_services.mode == ObserverMode::First
		)
			continue;

		RenderPlayerTracers(local, player, mate);
		RenderPlayer(local, player, mate);
	}

	RenderCrosshair(local);
	RenderRecoilCrosshair(local);
	RenderBombBox(bomb);

	if (cfg::aimbot::enabled && cfg::aimbot::draw_fov && local.alive && Aimbot::IsValidWeapon(local.weapon.item_index)) {
		const bool sniper_hidden = cfg::aimbot::sniper_scoped_only && Aimbot::IsSniper(local.weapon.item_index) && !local.scoped;
		if (!sniper_hidden) {
			const auto cat = Aimbot::GetWeaponCategory(local.weapon.item_index);
			const float fov_deg = cfg::aimbot::categories[cat].fov;
			const float radius = Aimbot::GetFovPixelRadius(Vec2_t(displaySize.x, displaySize.y), fov_deg);
			if (radius > 1.0f) {
				d->AddCircle(
					ImVec2(displaySize.x * 0.5f, displaySize.y * 0.5f),
					radius,
					ImColor(cfg::aimbot::fov_color),
					64,
					1.0f
				);
			}
		}
	}
	ImGui::PopFont();
}

void Esp::RenderPlayer(const Player& local, const Player& player, bool mate) {
	if (!player.alive)
		return;

	std::pair<Vec2_t, Vec2_t> bounds;
	if (!player.GetBounds(matrix, displaySize, bounds)) {
		if (!mate && cfg::esp::offscreen_arrows)
			RenderOffscreenArrow(local, player);
		return;
	}

	if (bounds.second.x < 0.0f || bounds.first.x > displaySize.x ||
		bounds.second.y < 0.0f || bounds.first.y > displaySize.y) {
		if (!mate && cfg::esp::offscreen_arrows)
			RenderOffscreenArrow(local, player);
		return;
	}

	if (cfg::esp::box) {
		const auto color = mate
			? cfg::esp::colors::box_team
			: (player.spotted ? cfg::esp::colors::box_enemy_visible : cfg::esp::colors::box_enemy);

		const float x1 = bounds.first.x;
		const float y1 = bounds.first.y;
		const float x2 = bounds.second.x;
		const float y2 = bounds.second.y;

		if (cfg::esp::box_style == 2) {
			RenderPlayerBox3D(player, color);
		}
		else {
			if (cfg::esp::box_filled) {
				d->AddRectFilled(
					ImVec2(x1, y1),
					ImVec2(x2, y2),
					ImColor(color.r, color.g, color.b, color.a * 0.22f)
				);
			}

			if (cfg::esp::box_style == 1) {
				const float cw = (x2 - x1) * 0.25f;
				const float ch = (y2 - y1) * 0.25f;
				const ImU32 col = ImColor(color);
				const ImU32 outline = IM_COL32(0, 0, 0, 180);

				auto draw_corner = [&](ImVec2 a, ImVec2 b) {
					d->AddLine(a, b, outline, 3.0f);
					d->AddLine(a, b, col, 1.0f);
				};

				draw_corner(ImVec2(x1, y1), ImVec2(x1 + cw, y1));
				draw_corner(ImVec2(x1, y1), ImVec2(x1, y1 + ch));

				draw_corner(ImVec2(x2, y1), ImVec2(x2 - cw, y1));
				draw_corner(ImVec2(x2, y1), ImVec2(x2, y1 + ch));

				draw_corner(ImVec2(x1, y2), ImVec2(x1 + cw, y2));
				draw_corner(ImVec2(x1, y2), ImVec2(x1, y2 - ch));

				draw_corner(ImVec2(x2, y2), ImVec2(x2 - cw, y2));
				draw_corner(ImVec2(x2, y2), ImVec2(x2, y2 - ch));
			}
			else {
				d->AddRect(
					ImVec2(x1 - 1.0f, y1 - 1.0f),
					ImVec2(x2 + 1.0f, y2 + 1.0f),
					IM_COL32(0, 0, 0, 160)
				);
				d->AddRect(
					ImVec2(x1, y1),
					ImVec2(x2, y2),
					ImColor(color)
				);
			}
		}
	}

	if (cfg::esp::skeleton)
		RenderPlayerBones(player, mate);

	if (cfg::esp::head_tracker)
		RenderPlayerTracker(player, bounds, mate);

	RenderPlayerBars(player, bounds);
	RenderPlayerFlags(local, player, bounds, mate);
}

void Esp::RenderPlayerBones(const Player& player, bool mate) {
	if (!player.has_bones)
		return;

	const auto color = mate
		? cfg::esp::colors::skeleton_team
		: (player.spotted ? cfg::esp::colors::skeleton_enemy_visible : cfg::esp::colors::skeleton_enemy);

	const auto bone_count = player.bone_list.size();
	for (const auto& bone : connections) {
		int first = bone[0], second = bone[1];

		if (bone_count <= static_cast<size_t>(first) || bone_count <= static_cast<size_t>(second))
			continue;

		const auto& bone1 = player.bone_list[first];
		const auto& bone2 = player.bone_list[second];

		Vec2_t scb1;
		if (!matrix.wts(bone1.pos, displaySize, scb1))
			continue;

		Vec2_t scb2;
		if (!matrix.wts(bone2.pos, displaySize, scb2))
			continue;

		d->AddLine(
			scb1,
			scb2,
			ImColor(color),
			1.5f
		);
	}
}

void Esp::RenderPlayerTracker(const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds, bool mate) {
	if (!player.has_bones)
		return;

	const auto& head_bone = player.bone_list[bone_index::head];

	Vec2_t head;
	if (!matrix.wts(head_bone.pos, displaySize, head))
		return;

	auto width = bounds.second.x - bounds.first.x;
	auto color = mate ? cfg::esp::colors::tracker_team : cfg::esp::colors::tracker_enemy;

	d->AddCircle(
		head,
		width / 6,
		ImColor(color),
		15
	);
}

void Esp::RenderPlayerBars(const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds) {
	if (cfg::esp::health) {
		auto x_start = bounds.first.x - 4;
		auto x_end = x_start - 2;

		auto y_start = bounds.first.y;
		auto y_end = bounds.second.y;

		float height = y_end - y_start;
		float hp_frac = std::clamp(player.health, 0, 100) / 100.0f;
		float filled_height = height * hp_frac;

		int hp_r = static_cast<int>(std::clamp((1.0f - hp_frac) * 2.0f, 0.0f, 1.0f) * 255.0f);
		int hp_g = static_cast<int>(std::clamp(hp_frac * 2.0f, 0.0f, 1.0f) * 255.0f);

		d->AddRectFilled(
			ImVec2(x_end, y_start),
			ImVec2(x_start, y_end),
			IM_COL32(0, 0, 0, 120)
		);

		d->AddRectFilled(
			ImVec2(x_end, y_end - filled_height),
			ImVec2(x_start, y_end),
			IM_COL32(hp_r, hp_g, 40, 255)
		);

		d->AddRect(
			ImVec2(x_end, y_start),
			ImVec2(x_start, y_end),
			IM_COL32(0, 0, 0, 180)
		);

		if (cfg::esp::health_number && player.health < 100) {
			auto txt = std::to_string(player.health);
			auto sz = ImGui::CalcTextSize(txt.c_str());

			d->AddText(
				Vec2_t(
					(x_start + x_end) * 0.5f - sz.x * 0.5f,
					y_end - filled_height - sz.y * 0.5f
				),
				IM_COL32(255, 255, 255, 255),
				txt.c_str()
			);
		}
	}

	if (cfg::esp::armor) {
		auto y_start = bounds.second.y + 4;
		auto y_end = y_start + 2;

		auto x_start = bounds.first.x;
		auto x_end = bounds.second.x;

		float width = x_end - x_start;
		float filled_width = width * (std::clamp(player.armor, 0, 100) / 100.0f);

		d->AddRectFilled(
			ImVec2(x_start, y_start),
			ImVec2(x_start + filled_width, y_end),
			IM_COL32(150, 150, 255, 255)
		);

		d->AddRect(
			ImVec2(x_start, y_start),
			ImVec2(x_end, y_end),
			IM_COL32(0, 0, 0, 50)
		);
	}
}

void Esp::RenderPlayerFlags(const Player& local, const Player& player, const std::pair<Vec2_t, Vec2_t>& bounds, bool mate) {
	if (cfg::esp::flags::name) {
		auto sanitized_name = std::format("{}{}", player.name, (player.bot ? " (Bot)" : ""));
		auto name_size = ImGui::CalcTextSize(sanitized_name.data());

		d->AddText(
			Vec2_t(
				(bounds.first.x + bounds.second.x) / 2 - name_size.x / 2,
				bounds.first.y - 20
			),
			IM_COL32(255, 255, 255, 255),
			sanitized_name.data()
		);
	}

	if (cfg::esp::flags::ammo && player.ammo != -1) {
		auto txt = std::to_string(player.ammo);
		auto ammo_size = ImGui::CalcTextSize(txt.c_str());

		d->AddText(
			Vec2_t(
				(bounds.first.x + bounds.second.x) / 2 - ammo_size.x / 2,
				bounds.second.y + 20
			),
			IM_COL32(255, 255, 255, 255),
			txt.data()
		);
	}

	float offset = 0.0f;
	static constexpr float offset_mult = 15.0f;

	if (cfg::esp::flags::distance) {
		const int dist_m = static_cast<int>(local.pos.dist_to_3d(player.pos) * 0.0254f);
		d->AddText(
			bounds.first - Vec2_t((bounds.first.x - bounds.second.x) - 10, offset),
			IM_COL32(220, 220, 220, 255),
			std::format("{}m", dist_m).c_str()
		);

		offset -= offset_mult;
	}

	if (cfg::esp::flags::money && player.money) {
		d->AddText(
			bounds.first - Vec2_t((bounds.first.x - bounds.second.x) - 10, offset),
			IM_COL32(255, 255, 255, 255),
			std::format("{}$", player.money).c_str()
		);

		offset -= offset_mult;
	}

	if (cfg::esp::flags::ping && player.ping) {
		d->AddText(
			bounds.first - Vec2_t((bounds.first.x - bounds.second.x) - 10, offset),
			IM_COL32(255, 255, 255, 255),
			std::format("{}ms", player.ping).c_str()
		);

		offset -= offset_mult;
	}

	ImGui::PushFont(this->font_merged_icons);

	if (cfg::esp::flags::flashed && player.flashed || cfg::dev::force_show_flags) {
		auto color = mate ? cfg::esp::colors::flags::flashed_team : cfg::esp::colors::flags::flashed_enemy;

		d->AddText(
			bounds.first - Vec2_t((bounds.first.x - bounds.second.x) - 10, offset),
			ImColor(color),
			Icons::BLIND
		);

		offset -= offset_mult;
	}

	if (cfg::esp::flags::reloading && player.is_reloading || cfg::dev::force_show_flags) {
		auto color = mate ? cfg::esp::colors::flags::reloading_team : cfg::esp::colors::flags::reloading_enemy;

		d->AddText(
			bounds.first - Vec2_t((bounds.first.x - bounds.second.x) - 10, offset),
			ImColor(color),
			Icons::RELOAD
		);

		offset -= offset_mult;
	}

	if (cfg::esp::flags::defusing && player.defusing || cfg::dev::force_show_flags) {
		auto color = mate ? cfg::esp::colors::flags::defusing_team : cfg::esp::colors::flags::defusing_enemy;

		d->AddText(
			bounds.first - Vec2_t((bounds.first.x - bounds.second.x) - 10, offset),
			ImColor(color),
			WeaponIcons::CUTTERS
		);

		offset -= offset_mult;
	}

	if (cfg::esp::flags::scoped && player.scoped || cfg::dev::force_show_flags) {
		auto color = mate ? cfg::esp::colors::flags::scoped_team : cfg::esp::colors::flags::scoped_enemy;

		d->AddText(
			bounds.first - Vec2_t((bounds.first.x - bounds.second.x) - 10, offset),
			ImColor(color),
			WeaponIcons::SCOPE
		);

		offset -= offset_mult;
	}

	if (cfg::esp::flags::weapon) {
		auto weapon_size = ImGui::CalcTextSize(player.weapon.icon);

		d->AddText(
			Vec2_t(
				(bounds.first.x + bounds.second.x) / 2 - weapon_size.x / 2,
				bounds.second.y + 6
			),
			IM_COL32(255, 255, 255, 255),
			player.weapon.icon
		);
	}

	if (cfg::esp::flags::has_c4 && player.has_c4 || cfg::dev::force_show_flags) {
		auto color = mate ? cfg::esp::colors::flags::c4_team : cfg::esp::colors::flags::c4_enemy;

		auto icon_size = ImGui::CalcTextSize(WeaponIcons::C4);

		ImColor draw_color = ImColor(color);
		if (player.weapon.item_index == weapon_c4) {
			float alpha = 0.5f + 0.5f * sinf((float)ImGui::GetTime() * 8.0f);
			draw_color = ImColor(color.r, color.g, color.b, alpha);
		}

		d->AddText(
			this->font_merged_icons,
			16.0f,
			Vec2_t(
				(bounds.first.x + bounds.second.x) / 2 - icon_size.x / 2,
				bounds.first.y - 20 - icon_size.y - 2
			),
			draw_color,
			WeaponIcons::C4
		);

		offset -= offset_mult;
	}

	ImGui::PopFont();
}

void Esp::RenderBombBox(const Bomb& bomb) {
	if (!cfg::esp::bomb)
		return;

	if (!bomb.is_planted)
		return;

	float w = 10.f, l = 5.f, h = 10.f;
	Vec3_t half_size = { w / 2.f, h / 2.f, l / 2.f };

	Vec3_t corners[8] = {
		{ bomb.pos.x - half_size.x, bomb.pos.y - half_size.y, bomb.pos.z - half_size.z },
		{ bomb.pos.x + half_size.x, bomb.pos.y - half_size.y, bomb.pos.z - half_size.z },
		{ bomb.pos.x + half_size.x, bomb.pos.y - half_size.y, bomb.pos.z + half_size.z },
		{ bomb.pos.x - half_size.x, bomb.pos.y - half_size.y, bomb.pos.z + half_size.z },
		{ bomb.pos.x - half_size.x, bomb.pos.y + half_size.y, bomb.pos.z - half_size.z },
		{ bomb.pos.x + half_size.x, bomb.pos.y + half_size.y, bomb.pos.z - half_size.z },
		{ bomb.pos.x + half_size.x, bomb.pos.y + half_size.y, bomb.pos.z + half_size.z },
		{ bomb.pos.x - half_size.x, bomb.pos.y + half_size.y, bomb.pos.z + half_size.z },
	};

	Vec2_t projected[8];
	bool visible[8] = { false };
	int visible_count = 0;

	for (int i = 0; i < 8; ++i) {
		if (matrix.wts(corners[i], displaySize, projected[i])) {
			visible[i] = true;
			visible_count++;
		}
	}

	if (visible_count == 0)
		return;

	auto color = cfg::esp::bomb_color;

	int edges[12][2] = {
		{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
		{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
		{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
	};

	for (auto& edge : edges) {
		int i = edge[0];
		int j = edge[1];
		if (visible[i] && visible[j]) {
			d->AddLine(projected[i], projected[j], ImColor(color), 1.0f);
		}
	}

	Vec2_t screen;
	if (!matrix.wts(bomb.pos + Vec3_t(0, 0, 8), displaySize, screen))
		return;

	ImGui::PushFont(this->font_merged_icons);
	d->AddText(
		this->font_merged_icons,
		16.0f,
		Vec2_t(
			screen.x - 8,
			screen.y
		),
		ImColor(255, 255, 255),
		WeaponIcons::C4
	);
	ImGui::PopFont();
}

void Esp::RenderCrosshair(const Player& local)
{
	if (!cfg::world::crosshair::enabled)
		return;

	if (local.scoped)
		return;

	if (!Aimbot::IsSniper(local.weapon.item_index))
		return;

	ImVec2 center(
		floorf(displaySize.x * 0.5f),
		floorf(displaySize.y * 0.5f));

	constexpr float size = 6.f;
	constexpr float thickness = 1.0f;

	d->AddLine(
		ImVec2(center.x - size, center.y),
		ImVec2(center.x + size + 1, center.y),
		IM_COL32(255, 255, 255, 255),

		thickness);
	d->AddLine(
		ImVec2(center.x, center.y - size),
		ImVec2(center.x, center.y + size + 1),
		IM_COL32(255, 255, 255, 255),
		thickness);
}

void Esp::RenderRecoilCrosshair(const Player& local)
{
	if (!cfg::world::crosshair::recoil || !local.alive || local.shots_fired <= 0)
		return;

	if (!std::isfinite(local.aim_punch.x) || !std::isfinite(local.aim_punch.y))
		return;

	const float cx = floorf(displaySize.x * 0.5f - (displaySize.x / 90.0f) * local.aim_punch.y);
	const float cy = floorf(displaySize.y * 0.5f + (displaySize.y / 90.0f) * local.aim_punch.x);

	constexpr float size = 5.0f;
	const ImU32 col = ImColor(cfg::world::crosshair::recoil_color);
	const ImU32 outline = IM_COL32(0, 0, 0, 180);

	d->AddLine(ImVec2(cx - size, cy), ImVec2(cx + size + 1.0f, cy), outline, 3.0f);
	d->AddLine(ImVec2(cx, cy - size), ImVec2(cx, cy + size + 1.0f), outline, 3.0f);
	d->AddLine(ImVec2(cx - size, cy), ImVec2(cx + size + 1.0f, cy), col, 1.0f);
	d->AddLine(ImVec2(cx, cy - size), ImVec2(cx, cy + size + 1.0f), col, 1.0f);
}

void Esp::RenderOffscreenArrow(const Player& local, const Player& player)
{
	const Vec3_t dir = player.pos - local.pos;
	const float rx = matrix[0][0] * dir.x + matrix[0][1] * dir.y + matrix[0][2] * dir.z;
	const float ry = matrix[1][0] * dir.x + matrix[1][1] * dir.y + matrix[1][2] * dir.z;
	const float len = std::hypot(rx, ry);
	if (len < 0.001f)
		return;

	const float dx = rx / len;
	const float dy = -ry / len;
	const float radius = std::clamp(cfg::esp::offscreen_radius, 60.0f, 400.0f);
	const float cx = displaySize.x * 0.5f;
	const float cy = displaySize.y * 0.5f;

	const ImVec2 tip(cx + dx * (radius + 10.0f), cy + dy * (radius + 10.0f));
	const ImVec2 base(cx + dx * (radius - 2.0f), cy + dy * (radius - 2.0f));
	const ImVec2 left(base.x - dy * 6.0f, base.y + dx * 6.0f);
	const ImVec2 right(base.x + dy * 6.0f, base.y - dx * 6.0f);

	d->AddTriangleFilled(tip, left, right, ImColor(cfg::esp::colors::offscreen_enemy));
	d->AddTriangle(tip, left, right, IM_COL32(0, 0, 0, 180), 1.0f);
}

void Esp::RenderPlayerBox3D(const Player& player, const color_t& color)
{
	const float height = player.has_bones
		? std::clamp((player.bone_list[bone_index::head].pos.z - player.pos.z) + 10.0f, 45.0f, 76.0f)
		: 72.0f;
	constexpr float half = 16.0f;

	const Vec3_t base = player.pos;
	const Vec3_t top = base + Vec3_t(0.0f, 0.0f, height);

	const Vec3_t corners[8] = {
		{ base.x - half, base.y - half, base.z },
		{ base.x + half, base.y - half, base.z },
		{ base.x + half, base.y + half, base.z },
		{ base.x - half, base.y + half, base.z },
		{ top.x - half,  top.y - half,  top.z },
		{ top.x + half,  top.y - half,  top.z },
		{ top.x + half,  top.y + half,  top.z },
		{ top.x - half,  top.y + half,  top.z },
	};

	Vec2_t projected[8];
	for (int i = 0; i < 8; ++i) {
		if (!matrix.wts(corners[i], displaySize, projected[i]))
			return;
	}

	static constexpr int edges[12][2] = {
		{ 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 },
		{ 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 4 },
		{ 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }
	};

	const ImU32 col = ImColor(color);
	for (const auto& e : edges)
		d->AddLine(projected[e[0]], projected[e[1]], col, 1.2f);
}

void Esp::RenderSoundAndHitMarkers(const std::chrono::steady_clock::time_point& now)
{
	if (cfg::esp::sound && !sound_markers.empty()) {
		const float fade = std::max(0.3f, cfg::esp::sound_fade);
		for (auto it = sound_markers.begin(); it != sound_markers.end(); ) {
			const float age = std::chrono::duration<float>(now - it->birth).count();
			if (age >= fade) {
				it = sound_markers.erase(it);
				continue;
			}

			Vec2_t screen;
			if (matrix.wts(it->pos, displaySize, screen)) {
				const float alpha_ratio = 1.0f - (age / fade);
				color_t base = cfg::esp::colors::sound::footstep_enemy;
				const char* label = "step";
				if (it->kind == 1) {
					base = cfg::esp::colors::sound::gunfire_enemy;
					label = "fire";
				}
				else if (it->kind == 2) {
					base = cfg::esp::colors::sound::reload_enemy;
					label = "reload";
				}

				const ImColor col(base.r, base.g, base.b, base.a * alpha_ratio);
				const float radius = 8.0f + (1.0f - alpha_ratio) * 18.0f;
				d->AddCircle(screen, radius, col, 20, 1.5f);
				d->AddCircle(screen, radius * 0.6f, col, 16, 1.0f);

				const auto txt_sz = ImGui::CalcTextSize(label);
				d->AddText(
					Vec2_t(screen.x - txt_sz.x * 0.5f, screen.y - radius - txt_sz.y - 2.0f),
					ImColor(1.0f, 1.0f, 1.0f, alpha_ratio),
					label
				);
			}
			++it;
		}
	}
	else if (!cfg::esp::sound && !sound_markers.empty()) {
		sound_markers.clear();
	}

	if (cfg::esp::hit_markers && !hit_markers.empty()) {
		const float fade = std::max(0.3f, cfg::esp::hit_marker_fade);
		for (auto it = hit_markers.begin(); it != hit_markers.end(); ) {
			const float age = std::chrono::duration<float>(now - it->birth).count();
			if (age >= fade) {
				it = hit_markers.erase(it);
				continue;
			}

			Vec2_t screen;
			if (matrix.wts(it->pos, displaySize, screen)) {
				const float alpha = 1.0f - (age / fade);
				const float rise = (1.0f - alpha) * 14.0f;
				const auto& base = cfg::esp::colors::hit_marker;
				const ImColor col(base.r, base.g, base.b, base.a * alpha);
				constexpr float sz = 5.0f;

				d->AddLine(Vec2_t(screen.x - sz, screen.y - sz), Vec2_t(screen.x + sz, screen.y + sz), col, 1.5f);
				d->AddLine(Vec2_t(screen.x + sz, screen.y - sz), Vec2_t(screen.x - sz, screen.y + sz), col, 1.5f);

				const auto txt = std::format("-{}", it->damage);
				const auto txt_sz = ImGui::CalcTextSize(txt.c_str());
				d->AddText(
					Vec2_t(screen.x - txt_sz.x * 0.5f, screen.y - sz - txt_sz.y - 2.0f - rise),
					ImColor(1.0f, 1.0f, 1.0f, alpha),
					txt.c_str()
				);
			}
			++it;
		}
	}
	else if (!cfg::esp::hit_markers && !hit_markers.empty()) {
		hit_markers.clear();
	}
}

void Esp::RenderPlayerTracers(const Player& source, const Player& player, bool mate) {
	if (!cfg::esp::tracers)
		return;

	Vec2_t screenPos;
	bool projected = matrix.wts(player.pos, displaySize, screenPos, false);

	if (!projected)
	{
		Vec3_t camPos = source.pos;
		Vec3_t dir = player.pos - camPos;

		Vec3_t viewDir;
		viewDir.x = matrix[0][0] * dir.x + matrix[0][1] * dir.y + matrix[0][2] * dir.z;
		viewDir.y = matrix[1][0] * dir.x + matrix[1][1] * dir.y + matrix[1][2] * dir.z;
		viewDir.z = matrix[2][0] * dir.x + matrix[2][1] * dir.y + matrix[2][2] * dir.z;

		if (viewDir.z > 0.0f)
		{
			viewDir.x = -viewDir.x;
			viewDir.y = -viewDir.y;
		}

		float len = sqrt(viewDir.x * viewDir.x + viewDir.y * viewDir.y);
		if (len > 0.001f)
		{
			viewDir.x /= len;
			viewDir.y /= len;
		}

		screenPos.x = displaySize.x * 0.5f + viewDir.x * displaySize.x * 0.5f;
		screenPos.y = displaySize.y * 0.5f - viewDir.y * displaySize.y * 0.5f;

		float margin = 10.f;
		screenPos.x = std::clamp(screenPos.x, margin, displaySize.x - margin);
		screenPos.y = std::clamp(screenPos.y, margin, displaySize.y - margin);
	}

	auto color = mate ? cfg::esp::colors::tracer_team : cfg::esp::colors::tracer_enemy;

	d->AddLine(
		Vec2_t(displaySize.x * 0.5f, displaySize.y * 0.5f),
		screenPos,
		ImColor(color),
		1.0f
	);
}
