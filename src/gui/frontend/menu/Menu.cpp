#include "Menu.hpp"
#include <cstring>
#include "core/scripting/Scripting.hpp"
#include "core/engine/cache/Cache.hpp"
#include "core/features/aimbot/Aimbot.hpp"
#include "core/vischeck/VisCheckManager.hpp"
#include "gui/renderer/Renderer.hpp"
#include "gui/renderer/window/Window.hpp"
#include "assets/fonts/Icons.h"

bool Menu::Init() {
	return GetInstance().InitImpl();
}

void Menu::Render() {
	return GetInstance().RenderImpl();
}

void Menu::RenderStartupHelp() {
	return GetInstance().RenderStartupHelpImpl();
}

ImVec2 Menu::GetPos() {
	return GetInstance().pos;
}

ImVec2 Menu::GetSize() {
	return GetInstance().size;
}

bool Menu::InitImpl() {
	SetupStyles();
	theme::ThemeManager::Get().Init();

	LOGF(INFO, "Successfully initialized menu...");
	return true;
}

void Menu::RenderImpl() {
	std::unique_lock settings_lock(cfg::mutex);
	if (!isSetup)
		return;

	const auto screen = ImGui::GetIO().DisplaySize;
	static auto color_flags = ImGuiColorEditFlags_NoInputs | ImGuiColorEditFlags_NoLabel | ImGuiColorEditFlags_None;

	ImGui::SetNextWindowSize(ImVec2(640, 440), ImGuiCond_FirstUseEver);
	ImGui::SetNextWindowPos(ImVec2(screen.x / 2 - 320, screen.y / 2 - 220), ImGuiCond_FirstUseEver);

	if (ImGui::Begin("Overlay", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
		this->pos = ImGui::GetWindowPos();
		this->size = ImGui::GetWindowSize();

		static int active_tab = 0;

		if (ImGui::BeginChild("##main_split"))
		{
			auto size = ImGui::GetContentRegionAvail();

			ImGui::BeginChild("##tab_buttons", ImVec2(120, size.y), true);
			{
				ImGui::PushStyleVar(ImGuiStyleVar_ButtonTextAlign, ImVec2(0.1f, 0.5f));
				for (const auto& tab : tabs)
				{
					bool is_active = (active_tab == tab.id);

					if (is_active)
					{
						const ImGuiStyle& style = ImGui::GetStyle();
						const ImVec4& active_tab_color = style.Colors[ImGuiCol_TabActive];
						ImGui::PushStyleColor(ImGuiCol_Button, active_tab_color);
						ImGui::PushStyleColor(ImGuiCol_ButtonHovered, active_tab_color);
						ImGui::PushStyleColor(ImGuiCol_ButtonActive, active_tab_color);
					}

					if (ImGui::Button((tab.icon + " " + tab.label).c_str(), ImVec2(-1, 28)))
						active_tab = tab.id;

					if (is_active)
						ImGui::PopStyleColor(3);
				}
				ImGui::PopStyleVar(1);

				ImGui::Checkbox("Enable", &cfg::enabled);
			}
			ImGui::EndChild();

			ImGui::SameLine();

			ImGui::BeginChild("##tab_content", ImVec2(0, size.y), true);
			{
				if (active_tab == Tab::PLAYER)
				{
					ImGui::Text("Visuals");
					ImGui::Separator();

					ImGui::BeginGroup();
					{
						ImGui::Checkbox("Box", &cfg::esp::box);
						ImGui::BeginDisabled(!cfg::esp::box);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team box color", cfg::esp::colors::box_team.data(), color_flags);
							ImGui::SetItemTooltip("Team");
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy box color", cfg::esp::colors::box_enemy.data(), color_flags);
							ImGui::SetItemTooltip("Enemy (Hidden)");
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy visible box color", cfg::esp::colors::box_enemy_visible.data(), color_flags);
							ImGui::SetItemTooltip("Enemy (Visible)");

							ImGui::Indent(16.0f);
							static const char* box_styles[] = { "Full", "Corner", "3D" };
							ImGui::SetNextItemWidth(90.0f);
							ImGui::Combo("Style##box", &cfg::esp::box_style, box_styles, IM_ARRAYSIZE(box_styles));
							if (cfg::esp::box_style != 2) {
								ImGui::SameLine();
								ImGui::Checkbox("Filled##box", &cfg::esp::box_filled);
							}
							ImGui::Unindent(16.0f);
						}
						ImGui::EndDisabled();

						ImGui::Checkbox("Skeleton", &cfg::esp::skeleton);
						ImGui::BeginDisabled(!cfg::esp::skeleton);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team skeleton color", cfg::esp::colors::skeleton_team.data(), color_flags);
							ImGui::SetItemTooltip("Team");
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy skeleton color", cfg::esp::colors::skeleton_enemy.data(), color_flags);
							ImGui::SetItemTooltip("Enemy (Hidden)");
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy visible skeleton color", cfg::esp::colors::skeleton_enemy_visible.data(), color_flags);
							ImGui::SetItemTooltip("Enemy (Visible)");
						}
						ImGui::EndDisabled();

						ImGui::Checkbox("Head Tracker", &cfg::esp::head_tracker);
						ImGui::BeginDisabled(!cfg::esp::head_tracker);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team head tracker color", cfg::esp::colors::tracker_team.data(), color_flags);
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy head tracker color", cfg::esp::colors::tracker_enemy.data(), color_flags);
						}
						ImGui::EndDisabled();

						ImGui::Checkbox("Tracers", &cfg::esp::tracers);
						ImGui::BeginDisabled(!cfg::esp::tracers);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team tracer color", cfg::esp::colors::tracer_team.data(), color_flags);
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy tracer color", cfg::esp::colors::tracer_enemy.data(), color_flags);
						}
						ImGui::EndDisabled();
					}
					ImGui::EndGroup();

					ImGui::SameLine();

					ImGui::BeginGroup();
					{
						ImGui::Checkbox("Health", &cfg::esp::health);
						if (cfg::esp::health)
							ImGui::Checkbox("Health Number", &cfg::esp::health_number);
						ImGui::Checkbox("Armor", &cfg::esp::armor);

						ImGui::Checkbox("Spotted", &cfg::esp::spotted);
						ImGui::SetItemTooltip("Esp will only be visible if the player has been spotted by you");

						ImGui::Checkbox("Show Team", &cfg::esp::team);

						ImGui::Checkbox("Offscreen Arrows", &cfg::esp::offscreen_arrows);
						ImGui::BeginDisabled(!cfg::esp::offscreen_arrows);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Offscreen enemy color", cfg::esp::colors::offscreen_enemy.data(), color_flags);
							ImGui::SetNextItemWidth(110.0f);
							ImGui::SliderFloat("Radius##oof", &cfg::esp::offscreen_radius, 60.0f, 400.0f, "%.0f px");
						}
						ImGui::EndDisabled();
					}
					ImGui::EndGroup();

					ImGui::Spacing();

					ImGui::Text("Flags");
					ImGui::Separator();

					ImGui::BeginGroup();
					{
						ImGui::Checkbox("Flashed", &cfg::esp::flags::flashed);
						ImGui::BeginDisabled(!cfg::esp::flags::flashed);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team flashed color", cfg::esp::colors::flags::flashed_team.data(), color_flags);
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy flashed color", cfg::esp::colors::flags::flashed_enemy.data(), color_flags);
						}
						ImGui::EndDisabled();

						ImGui::Checkbox("Reloading", &cfg::esp::flags::reloading);
						ImGui::BeginDisabled(!cfg::esp::flags::reloading);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team reloading color", cfg::esp::colors::flags::reloading_team.data(), color_flags);
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy reloading color", cfg::esp::colors::flags::reloading_enemy.data(), color_flags);
						}
						ImGui::EndDisabled();

						ImGui::Checkbox("Defusing", &cfg::esp::flags::defusing);
						ImGui::BeginDisabled(!cfg::esp::flags::defusing);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team defusing color", cfg::esp::colors::flags::defusing_team.data(), color_flags);
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy defusing color", cfg::esp::colors::flags::defusing_enemy.data(), color_flags);
						}
						ImGui::EndDisabled();

						ImGui::Checkbox("Scoped", &cfg::esp::flags::scoped);
						ImGui::BeginDisabled(!cfg::esp::flags::scoped);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team scoped color", cfg::esp::colors::flags::scoped_team.data(), color_flags);
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy scoped color", cfg::esp::colors::flags::scoped_enemy.data(), color_flags);
						}
						ImGui::EndDisabled();

						ImGui::Checkbox("Has C4", &cfg::esp::flags::has_c4);
						ImGui::BeginDisabled(!cfg::esp::flags::has_c4);
						{
							ImGui::SameLine();
							ImGui::ColorEdit4("Team C4 color", cfg::esp::colors::flags::c4_team.data(), color_flags);
							ImGui::SameLine();
							ImGui::ColorEdit4("Enemy C4 color", cfg::esp::colors::flags::c4_enemy.data(), color_flags);
						}
						ImGui::EndDisabled();
					}
					ImGui::EndGroup();

					ImGui::SameLine();

					ImGui::BeginGroup();
					{
						ImGui::Checkbox("Name", &cfg::esp::flags::name);
						ImGui::Checkbox("Money", &cfg::esp::flags::money);
						ImGui::Checkbox("Weapon", &cfg::esp::flags::weapon);
						ImGui::Checkbox("Ammo", &cfg::esp::flags::ammo);
						ImGui::Checkbox("Ping", &cfg::esp::flags::ping);
						ImGui::Checkbox("Distance", &cfg::esp::flags::distance);
					}
					ImGui::EndGroup();

					ImGui::Spacing();

					ImGui::Text("Effects");
					ImGui::Separator();

					ImGui::Checkbox("Sound ESP", &cfg::esp::sound);
					ImGui::SetItemTooltip("Shows 3D rings on enemy footsteps, gunfire, and reloads");
					ImGui::BeginDisabled(!cfg::esp::sound);
					{
						ImGui::SameLine();
						ImGui::ColorEdit4("Footstep color", cfg::esp::colors::sound::footstep_enemy.data(), color_flags);
						ImGui::SetItemTooltip("Footsteps");
						ImGui::SameLine();
						ImGui::ColorEdit4("Gunfire color", cfg::esp::colors::sound::gunfire_enemy.data(), color_flags);
						ImGui::SetItemTooltip("Gunfire");
						ImGui::SameLine();
						ImGui::ColorEdit4("Reload color", cfg::esp::colors::sound::reload_enemy.data(), color_flags);
						ImGui::SetItemTooltip("Reload");

						ImGui::Indent(16.0f);
						ImGui::Checkbox("Footsteps##snd", &cfg::esp::sound_footsteps);
						ImGui::SameLine();
						ImGui::Checkbox("Gunfire & Reload##snd", &cfg::esp::sound_gunfire);
						ImGui::SetNextItemWidth(160.0f);
						ImGui::SliderFloat("Fade##snd", &cfg::esp::sound_fade, 0.3f, 4.0f, "%.1f s");
						ImGui::Unindent(16.0f);
					}
					ImGui::EndDisabled();

					ImGui::Checkbox("Hit Markers 3D", &cfg::esp::hit_markers);
					ImGui::SetItemTooltip("Shows floating 3D hit markers and damage dealt on enemies");
					ImGui::BeginDisabled(!cfg::esp::hit_markers);
					{
						ImGui::SameLine();
						ImGui::ColorEdit4("Hit marker color", cfg::esp::colors::hit_marker.data(), color_flags);
						ImGui::Indent(16.0f);
						ImGui::SetNextItemWidth(160.0f);
						ImGui::SliderFloat("Fade##hm", &cfg::esp::hit_marker_fade, 0.3f, 3.0f, "%.1f s");
						ImGui::Unindent(16.0f);
					}
					ImGui::EndDisabled();
				}
				else if (active_tab == Tab::AIMBOT)
				{
					auto key_name = [](int vk) -> std::string {
						switch (vk) {
						case VK_LBUTTON: return "Mouse 1";
						case VK_RBUTTON: return "Mouse 2";
						case VK_MBUTTON: return "Mouse 3";
						case VK_XBUTTON1: return "Mouse 4";
						case VK_XBUTTON2: return "Mouse 5";
						case VK_SHIFT:
						case VK_LSHIFT: return "Left Shift";
						case VK_RSHIFT: return "Right Shift";
						case VK_CONTROL:
						case VK_LCONTROL: return "Left Ctrl";
						case VK_MENU:
						case VK_LMENU: return "Left Alt";
						case VK_CAPITAL: return "Caps Lock";
						default: {
							UINT sc = MapVirtualKeyA(static_cast<UINT>(vk), MAPVK_VK_TO_VSC);
							char buf[64]{};
							if (sc && GetKeyNameTextA(static_cast<LONG>(sc << 16), buf, sizeof(buf)) > 0)
								return std::string(buf);
							return std::format("VK 0x{:02X}", vk);
						}
						}
					};

					static int waiting_key_slot = 0;
					static bool wait_release = false;

					auto render_key_picker = [&](const char* label, int& target_key, int slot) {
						std::string btn_label = (waiting_key_slot == slot)
							? "Press a key... (ESC to cancel)"
							: std::format("{}: {}", label, key_name(target_key));

						ImGui::PushID(slot);
						if (ImGui::Button(btn_label.c_str(), ImVec2(220, 0))) {
							waiting_key_slot = slot;
							wait_release = true;
						}
						ImGui::PopID();

						if (waiting_key_slot == slot) {
							if (wait_release) {
								if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0)
									wait_release = false;
							}
							else if (GetAsyncKeyState(VK_ESCAPE) & 0x8000) {
								waiting_key_slot = 0;
							}
							else {
								for (int vk = 1; vk < 255; ++vk) {
									if (vk == VK_INSERT || vk == VK_END)
										continue;
									if (GetAsyncKeyState(vk) & 0x8000) {
										target_key = vk;
										waiting_key_slot = 0;
										break;
									}
								}
							}
						}
					};

					ImGui::Text("Aimbot");
					ImGui::Separator();

					ImGui::Checkbox("Enable Aimbot", &cfg::aimbot::enabled);
					ImGui::BeginDisabled(!cfg::aimbot::enabled);
					{
						render_key_picker("Aim Key", cfg::aimbot::key, 1);

						ImGui::Spacing();
						ImGui::Text("Weapon Category");
						ImGui::Separator();

						static int selected_cat = 0;
						static short last_weapon_id = -1;
						static const char* cat_names[cfg::aimbot::CAT_COUNT] = {
							"Rifle", "Pistol", "Sniper", "SMG", "Shotgun"
						};

						const auto snap = Cache::CopySnapshot();
						const short cur_weapon = snap.local.alive ? snap.local.weapon.item_index : -1;
						if (cur_weapon != last_weapon_id && Aimbot::IsValidWeapon(cur_weapon)) {
							selected_cat = static_cast<int>(Aimbot::GetWeaponCategory(cur_weapon));
							last_weapon_id = cur_weapon;
						}

						ImGui::Combo("Category", &selected_cat, cat_names, cfg::aimbot::CAT_COUNT);
						if (Aimbot::IsValidWeapon(cur_weapon)) {
							ImGui::SameLine();
							ImGui::TextDisabled("Active: %s (%s)",
								snap.local.weapon.name,
								cat_names[static_cast<int>(Aimbot::GetWeaponCategory(cur_weapon))]);
						}

						auto& wcfg = cfg::aimbot::categories[selected_cat];
						static const char* bone_items[] = { "Head", "Neck", "Chest", "Nearest" };
						ImGui::Combo("Target Bone", &wcfg.bone, bone_items, IM_ARRAYSIZE(bone_items));
						ImGui::SliderFloat("FOV", &wcfg.fov, 0.5f, 20.0f, "%.1f deg");
						ImGui::SliderFloat("Smoothing", &wcfg.smooth, 1.0f, 35.0f, "%.1f");
						ImGui::SliderFloat("Deadzone", &wcfg.deadzone, 0.0f, 10.0f, "%.1f px");

						ImGui::Spacing();
						ImGui::Text("Recoil Control (RCS)");
						ImGui::Separator();

						ImGui::Checkbox("Enable RCS", &cfg::aimbot::rcs_enabled);
						ImGui::BeginDisabled(!cfg::aimbot::rcs_enabled);
						{
							ImGui::SameLine();
							ImGui::Checkbox("Standalone", &cfg::aimbot::rcs_standalone);
							ImGui::SetItemTooltip("Also compensate recoil on Mouse 1 even without aim key held");
							ImGui::SliderFloat("RCS Pitch (Y)", &wcfg.rcs_y, 0.0f, 1.0f, "%.2f");
							ImGui::SliderFloat("RCS Yaw (X)", &wcfg.rcs_x, 0.0f, 1.0f, "%.2f");
							ImGui::SliderFloat("RCS Smooth", &cfg::aimbot::rcs_smooth, 0.0f, 5.0f, "%.2f");
							ImGui::SliderFloat("In-Game Sensitivity", &cfg::aimbot::rcs_sensitivity, 0.1f, 15.0f, "%.2f");
							ImGui::SetItemTooltip("Match your CS2 sensitivity for accurate recoil compensation");
							ImGui::SliderInt("Start After Shot", &cfg::aimbot::rcs_start_shot, 1, 5, "%d");
						}
						ImGui::EndDisabled();

						ImGui::Spacing();
						ImGui::Text("Humanization & Physics");
						ImGui::Separator();

						ImGui::SliderFloat("Curve", &cfg::aimbot::curve, 0.0f, 1.0f, "%.2f");
						ImGui::SetItemTooltip("Per-target decaying arc bias");
						ImGui::SliderFloat("Micro-Tremor", &cfg::aimbot::jitter, 0.0f, 1.0f, "%.2f");
						ImGui::SetItemTooltip("Organic multi-frequency hand tremor");
						ImGui::SliderFloat("Aim Error", &cfg::aimbot::aim_error_px, 0.0f, 8.0f, "%.1f px");
						ImGui::SetItemTooltip("Fixed per-target human aim offset");
						ImGui::SliderFloat("Flick Overshoot", &cfg::aimbot::overshoot, 0.0f, 1.0f, "%.2f");
						ImGui::SetItemTooltip("Spring-damper underdamping on fast flicks");
						ImGui::SliderFloat("Velocity Comp", &cfg::aimbot::velocity_comp, 0.0f, 0.15f, "%.3f s");
						ImGui::SetItemTooltip("Relative target velocity lead compensation");
						ImGui::SliderInt("Reaction Delay", &cfg::aimbot::reaction_delay, 0, 250, "%d ms");
						ImGui::SliderInt("Target Switch Delay", &cfg::aimbot::switch_delay, 0, 600, "%d ms");

						ImGui::Spacing();
						ImGui::Text("Checks & Visuals");
						ImGui::Separator();

						ImGui::Checkbox("Visible Only", &cfg::aimbot::visible_only);
						ImGui::SameLine();
						ImGui::Checkbox("Exposed Bones Only", &cfg::aimbot::exposed_bones_only);
						ImGui::SetItemTooltip("Uses map BVH raycasting (maps/<map>.tri) to only aim at bones not behind walls");

						const auto vis_map = VisCheckManager::GetLoadedMap();
						if (!vis_map.empty())
							ImGui::TextDisabled("VisCheck BVH: active (%s)", vis_map.c_str());
						else
							ImGui::TextDisabled("VisCheck BVH: fallback to spotted mask (put .tri in maps/)");

						ImGui::Checkbox("Flash Check", &cfg::aimbot::flash_check);
						ImGui::SameLine();
						ImGui::Checkbox("Sniper Scoped Only", &cfg::aimbot::sniper_scoped_only);
						ImGui::SameLine();
						ImGui::Checkbox("Jump Check", &cfg::aimbot::jump_check);

						ImGui::Checkbox("Target Team", &cfg::aimbot::team);
						ImGui::SameLine();
						ImGui::Checkbox("Draw FOV Circle", &cfg::aimbot::draw_fov);
						if (cfg::aimbot::draw_fov) {
							ImGui::SameLine();
							ImGui::ColorEdit4("FOV Color", cfg::aimbot::fov_color.data(), color_flags);
						}
					}
					ImGui::EndDisabled();

					ImGui::Spacing();
					ImGui::Text("Triggerbot");
					ImGui::Separator();

					ImGui::Checkbox("Enable Triggerbot", &cfg::aimbot::trigger::enabled);
					ImGui::BeginDisabled(!cfg::aimbot::trigger::enabled);
					{
						ImGui::SameLine();
						ImGui::Checkbox("Always On", &cfg::aimbot::trigger::always_on);
						if (!cfg::aimbot::trigger::always_on) {
							render_key_picker("Trigger Key", cfg::aimbot::trigger::key, 2);
						}

						if (ImGui::SliderInt("Delay Min", &cfg::aimbot::trigger::delay_min, 0, 400, "%d ms")) {
							if (cfg::aimbot::trigger::delay_max < cfg::aimbot::trigger::delay_min)
								cfg::aimbot::trigger::delay_max = cfg::aimbot::trigger::delay_min;
						}
						if (ImGui::SliderInt("Delay Max", &cfg::aimbot::trigger::delay_max, 0, 500, "%d ms")) {
							if (cfg::aimbot::trigger::delay_min > cfg::aimbot::trigger::delay_max)
								cfg::aimbot::trigger::delay_min = cfg::aimbot::trigger::delay_max;
						}
						ImGui::SliderInt("Click Hold", &cfg::aimbot::trigger::hold_ms, 10, 120, "%d ms");

						ImGui::Checkbox("Flash Check##trig", &cfg::aimbot::trigger::flash_check);
						ImGui::SameLine();
						ImGui::Checkbox("Sniper Scoped Only##trig", &cfg::aimbot::trigger::scoped_only);

						ImGui::Checkbox("Jump Check##trig", &cfg::aimbot::trigger::jump_check);
						ImGui::SameLine();
						ImGui::Checkbox("Target Team##trig", &cfg::aimbot::trigger::team);
					}
					ImGui::EndDisabled();
				}
				else if (active_tab == Tab::WORLD)
				{
					ImGui::Text("Bomb");
					ImGui::Separator();
					{
						ImGui::Checkbox("Bomb ESP", &cfg::esp::bomb);
						ImGui::SameLine();
						ImGui::ColorEdit4("Bomb color", cfg::esp::bomb_color.data(), color_flags);
					}
					ImGui::Checkbox("Bomb Location", &cfg::world::bomb::location);
					ImGui::Checkbox("Bomb Timer", &cfg::world::bomb::timer);

					ImGui::Spacing();

					ImGui::Text("Spectator list");
					ImGui::Separator();

					ImGui::Checkbox("Enable", &cfg::world::spectators::enabled);
					if (cfg::world::spectators::enabled) {
						ImGui::Checkbox("Detailed", &cfg::world::spectators::detailed);
						ImGui::Checkbox("Only Self", &cfg::world::spectators::self_only);
						ImGui::SetItemTooltip("Only display users spectating you");
					}

					ImGui::Spacing();

					ImGui::Text("Misc");
					ImGui::Separator();

					ImGui::Checkbox("Sniper Crosshair", &cfg::world::crosshair::enabled);
					ImGui::SetItemTooltip("Draws a static center crosshair when unscoped with a sniper");

					ImGui::Checkbox("Recoil Crosshair", &cfg::world::crosshair::recoil);
					ImGui::SetItemTooltip("Dynamic crosshair following weapon recoil punch");
					ImGui::BeginDisabled(!cfg::world::crosshair::recoil);
					{
						ImGui::SameLine();
						ImGui::ColorEdit4("Recoil crosshair color", cfg::world::crosshair::recoil_color.data(), color_flags);
					}
					ImGui::EndDisabled();

					ImGui::Checkbox("Velocity Graph", &cfg::world::velocity::enabled);
				#ifdef _DEBUG
					if (cfg::world::velocity::enabled) {
						ImGui::SliderInt("Sample rate", &cfg::world::velocity::sample_rate, 1, 100);
						ImGui::SliderFloat("Sample length", &cfg::world::velocity::sample_length, 1, 20, "%.1f");
					}
				#endif
					ImGui::Spacing();

					ImGui::Text("Movement");
					ImGui::Separator();

					ImGui::Checkbox("Bunny Hop", &cfg::world::bhop::enabled);
					ImGui::SetItemTooltip("Hold Space to auto-jump with humanized timing (100% read-only via NtUserSendInput)");
					ImGui::BeginDisabled(!cfg::world::bhop::enabled);
					{
						static const char* bhop_modes[] = { "Space", "Scroll Wheel" };
						ImGui::Combo("Jump Mode##bhop", &cfg::world::bhop::mode, bhop_modes, IM_ARRAYSIZE(bhop_modes));
						ImGui::SetItemTooltip("Scroll Wheel works best with 'bind mwheeldown +jump' in CS2");
						ImGui::SliderInt("Hit Chance##bhop", &cfg::world::bhop::hit_chance, 10, 100, "%d%%");
						ImGui::Checkbox("Auto-Strafe##bhop", &cfg::world::bhop::auto_strafe);
						ImGui::SetItemTooltip("Humanized air-strafe with neutral gap between Q/A and D switches (release Z/W in air)");
					}
					ImGui::EndDisabled();
					ImGui::Spacing();

					ImGui::Text("Radar");
					ImGui::Separator();

					ImGui::Checkbox("Radar", &cfg::world::radar::enabled);
					ImGui::BeginDisabled(!cfg::world::radar::enabled);
					{
						ImGui::SameLine();
						ImGui::SliderFloat("Range", &cfg::world::radar::range, 100.f, 8000.f, "%.0f u");
						ImGui::Checkbox("Disable Rotation", &cfg::world::radar::no_rotate);
					}
					ImGui::EndDisabled();
				}
				else if (active_tab == Tab::SCRIPTS)
				{
					settings_lock.unlock();
					ImGui::Text("Scripts");
					ImGui::Separator();

					ImGui::TextWrapped("Scripts load from the current directory and the scripts folder. btn_* functions become buttons. Use Load/Unload per script, or Refresh to rescan the folders.");
					ImGui::Spacing();

					if (ImGui::Button("Refresh"))
					{
						scripting::Scripting::Get().RefreshScripts();
					}
					ImGui::SetItemTooltip("Rescan the current directory and scripts folder");

					const auto& scripts = scripting::Scripting::Get().GetScripts();

					int loaded_count = 0;
					for (const auto& script : scripts)
					{
						if (script.loaded)
							loaded_count++;
					}

					ImGui::SameLine();
					ImGui::TextDisabled("%d/%d loaded", loaded_count, (int)scripts.size());

					ImGui::Spacing();
					ImGui::Separator();

					if (scripts.empty())
					{
						ImGui::TextWrapped("No scripts found. Add .sl files to the current directory or a scripts folder.");
					}

					for (const auto& script : scripts)
					{
						ImGui::PushID(script.path.c_str());

						ImGui::TextUnformatted(script.name.c_str());
						ImGui::SameLine();

						bool toggled = false;
						if (script.loaded)
						{
							if (ImGui::SmallButton("Unload"))
							{
								scripting::Scripting::Get().UnloadScript(script.path);
								toggled = true;
							}
						}
						else
						{
							if (ImGui::SmallButton("Load"))
							{
								scripting::Scripting::Get().LoadScript(script.path);
								toggled = true;
							}
						}

						if (toggled)
						{
							ImGui::Separator();
							ImGui::PopID();
							continue;
						}

						if (!script.loaded)
						{
							ImGui::SameLine();
							ImGui::TextDisabled("Unloaded");
							ImGui::Separator();
							ImGui::PopID();
							continue;
						}

						if (script.buttons.empty())
						{
							ImGui::SameLine();
							ImGui::TextDisabled("No btn_ functions");
							ImGui::Separator();
							ImGui::PopID();
							continue;
						}

						float available_width = ImGui::GetContentRegionAvail().x;
						float button_width = 150.0f;
						float spacing = ImGui::GetStyle().ItemSpacing.x;
						int buttons_per_row = (int)((available_width + spacing) / (button_width + spacing));
						if (buttons_per_row < 1) buttons_per_row = 1;

						int col = 0;
						for (const auto& button : script.buttons)
						{
							if (col > 0 && col < buttons_per_row)
								ImGui::SameLine();

							if (ImGui::Button(button.label.c_str(), ImVec2(button_width, 30)))
							{
								scripting::Scripting::Get().ExecuteFunction(script.path, button.function);
								LOGF(VERBOSE, "Executed {}.{}", script.name, button.function);
							}

							col++;
							if (col >= buttons_per_row) col = 0;
						}

						ImGui::Separator();
						ImGui::PopID();
					}
				}
				else if (active_tab == Tab::SETTINGS)
				{

					ImGui::Spacing();
					ImGui::Text("Misc");
					ImGui::Separator();

					if (ImGui::Checkbox("Streamproof", &cfg::settings::streamproof))
					{
						Window::SetAffinity(
							Window::hwnd,
							cfg::settings::streamproof ? WindowAffinity::Invisible : WindowAffinity::Disabled
						);
					}

					ImGui::Checkbox("Watermark", &cfg::settings::watermark);

					if (ImGui::Checkbox("VSync", &cfg::settings::vsync))
						Window::vsync = cfg::settings::vsync;

					ImGui::Checkbox("Free CPU", &cfg::settings::free_cpu);
					ImGui::SetItemTooltip("Let the CPU sleep to Free Resources\nNOTE: might cause performance issues in lower end computers!");

					ImGui::Text("Notes");
					ImGui::Separator();
					ImGui::TextWrapped(
						"If you experience bad performance/lag try the following:\n"
						"\t- Disable ESP VSync: Look up > VSync: Un-Check\n"
						"\t- Disable VSync in game: ...Advanced Video > V-Sync: Disabled\n"
						"\t- Last Resort: Disable \"Free CPU\" option, it will inpact on your overall performace, but improve latency\n"
					);

#ifdef _DEBUG
					ImGui::Text("Dev");
					ImGui::Separator();

					if (ImGui::Checkbox("Console", &cfg::dev::console))
						if (!cfg::dev::console) LogHelper::Free();

					static int key_out;
					if (ImGui::Button("Open Menu Key"))
					{
						for (int i = ImGuiKey_NamedKey_BEGIN; i < ImGuiKey_NamedKey_END; i++)
						{
							if (ImGui::IsKeyPressed((ImGuiKey)i))
							{
								key_out = i;
								LOGF(VERBOSE, "Changed the open menu key to {}", key_out);
								break;
							}
						}
					}

					ImGui::SliderInt("Cache Refresh Rate", &cfg::dev::cache_refresh_rate, 0, 100, "%dms");
					ImGui::Checkbox("Force Show Flags", &cfg::dev::force_show_flags);
#endif
				}
			}
			ImGui::EndChild();
		}
		ImGui::EndChild();

	}

	ImGui::End();
}

void Menu::SetupStyles() {
	ImGuiStyle& style = ImGui::GetStyle();
	style.Colors[ImGuiCol_Text] = ImVec4(1.00f, 1.00f, 1.00f, 1.00f);
	style.Colors[ImGuiCol_TextDisabled] = ImVec4(0.50f, 0.50f, 0.50f, 1.00f);

	style.Colors[ImGuiCol_WindowBg] = ImColor(10, 10, 10);
	style.Colors[ImGuiCol_ChildBg] = ImColor(10, 10, 10);
	style.Colors[ImGuiCol_PopupBg] = ImVec4(0.13f, 0.14f, 0.15f, 1.00f);
	style.Colors[ImGuiCol_Border] = ImColor(50, 50, 50);
	style.Colors[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);

	style.Colors[ImGuiCol_FrameBg] = ImColor(75, 75, 75);
	style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(0.38f, 0.38f, 0.38f, 1.00f);
	style.Colors[ImGuiCol_FrameBgActive] = ImVec4(0.67f, 0.67f, 0.67f, 0.39f);
	style.Colors[ImGuiCol_TitleBg] = ImVec4(0.08f, 0.08f, 0.09f, 1.00f);
	style.Colors[ImGuiCol_TitleBgActive] = ImVec4(0.08f, 0.08f, 0.09f, 1.00f);
	style.Colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.00f, 0.00f, 0.00f, 0.51f);

	style.Colors[ImGuiCol_MenuBarBg] = ImVec4(0.14f, 0.14f, 0.14f, 1.00f);
	style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.02f, 0.02f, 0.53f);
	style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.31f, 0.31f, 0.31f, 1.00f);
	style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.41f, 0.41f, 0.41f, 1.00f);
	style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.51f, 0.51f, 0.51f, 1.00f);
	style.Colors[ImGuiCol_CheckMark] = ImVec4(0.11f, 0.64f, 0.92f, 1.00f);

	style.Colors[ImGuiCol_SliderGrab] = ImVec4(0.11f, 0.64f, 0.92f, 1.00f);
	style.Colors[ImGuiCol_SliderGrabActive] = ImVec4(0.08f, 0.50f, 0.72f, 1.00f);

	style.Colors[ImGuiCol_Button] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
	style.Colors[ImGuiCol_ButtonHovered] = ImVec4(0.38f, 0.38f, 0.38f, 1.00f);
	style.Colors[ImGuiCol_ButtonActive] = ImVec4(0.67f, 0.67f, 0.67f, 0.39f);
	style.Colors[ImGuiCol_Header] = ImVec4(0.22f, 0.22f, 0.22f, 1.00f);
	style.Colors[ImGuiCol_HeaderHovered] = ImVec4(0.25f, 0.25f, 0.25f, 1.00f);
	style.Colors[ImGuiCol_HeaderActive] = ImVec4(0.67f, 0.67f, 0.67f, 0.39f);
	style.Colors[ImGuiCol_Separator] = style.Colors[ImGuiCol_Border];
	style.Colors[ImGuiCol_SeparatorHovered] = ImVec4(0.41f, 0.42f, 0.44f, 1.00f);
	style.Colors[ImGuiCol_SeparatorActive] = ImVec4(0.26f, 0.59f, 0.98f, 0.95f);

	style.Colors[ImGuiCol_ResizeGrip] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
	style.Colors[ImGuiCol_ResizeGripHovered] = ImVec4(0.29f, 0.30f, 0.31f, 0.67f);
	style.Colors[ImGuiCol_ResizeGripActive] = ImVec4(0.29f, 0.30f, 0.31f, 0.95f);

	style.Colors[ImGuiCol_Tab] = ImVec4(0.08f, 0.08f, 0.09f, 0.83f);
	style.Colors[ImGuiCol_TabHovered] = ImVec4(0.33f, 0.34f, 0.36f, 0.83f);
	style.Colors[ImGuiCol_TabActive] = ImVec4(0.15f, 0.15f, 0.15f, 1.00f);
	style.Colors[ImGuiCol_TabUnfocused] = ImVec4(0.08f, 0.08f, 0.09f, 1.00f);
	style.Colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.13f, 0.14f, 0.15f, 1.00f);
	style.Colors[ImGuiCol_PlotLines] = ImVec4(0.61f, 0.61f, 0.61f, 1.00f);
	style.Colors[ImGuiCol_PlotLinesHovered] = ImVec4(1.00f, 0.43f, 0.35f, 1.00f);
	style.Colors[ImGuiCol_PlotHistogram] = ImVec4(0.90f, 0.70f, 0.00f, 1.00f);
	style.Colors[ImGuiCol_PlotHistogramHovered] = ImVec4(1.00f, 0.60f, 0.00f, 1.00f);
	style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(0.26f, 0.59f, 0.98f, 0.35f);
	style.Colors[ImGuiCol_DragDropTarget] = ImVec4(0.11f, 0.64f, 0.92f, 1.00f);
	style.Colors[ImGuiCol_NavHighlight] = ImVec4(0.26f, 0.59f, 0.98f, 1.00f);
	style.Colors[ImGuiCol_NavWindowingHighlight] = ImVec4(1.00f, 1.00f, 1.00f, 0.70f);
	style.Colors[ImGuiCol_NavWindowingDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.20f);
	style.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(0.80f, 0.80f, 0.80f, 0.35f);

	style.FrameBorderSize = 1.0f;

	style.WindowRounding = 12.f;
	style.ChildRounding = 10.f;

	style.FrameRounding = 5.f;
	style.PopupRounding = 5.f;

	style.GrabRounding = 3.f;

	auto& io = ImGui::GetIO();

	io.Fonts->Clear();
	io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", 16.0f);

	ImFontConfig merge_icon_cfg{};
	merge_icon_cfg.FontDataOwnedByAtlas = false;
	merge_icon_cfg.MergeMode = true;
	merge_icon_cfg.GlyphOffset = Vec2_t(0, 3.5f);

	static const ImWchar icon_ranges[] = { 0xE100, 0xE108, 0 };
	io.Fonts->AddFontFromMemoryTTF(icons_font, icons_font_len, 20.f, &merge_icon_cfg, icon_ranges);
}

void Menu::RenderStartupHelpImpl() {
	static bool has_opened_menu = false;

	if (has_opened_menu)
		return;

	auto& io = ImGui::GetIO();
	auto screen = io.DisplaySize;
	auto d = ImGui::GetBackgroundDrawList();

	if (Renderer::IsOpen())
		has_opened_menu = true;

	auto help = "To OPEN the menu, Use Insert or Right Shift keys"
		"\n\t\t\t\tTo CLOSE, press the End key";
	auto size = ImGui::CalcTextSize(help);

	d->AddText(
		ImVec2(screen.x / 2 - size.x / 2, 80),
		IM_COL32(255, 255, 255, 255),
		help
	);
}
