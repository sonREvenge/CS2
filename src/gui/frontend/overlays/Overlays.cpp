#include "Overlays.hpp"

#include "gui/renderer/Renderer.hpp"
#include "gui/frontend/menu/Menu.hpp"
#include "assets/fonts/WeaponIcons.h"

bool Overlays::Init() {
    return GetInstance().InitImpl();
}

void Overlays::Render() {
    return GetInstance().RenderImpl();
}

bool Overlays::InitImpl() {
    auto& io = ImGui::GetIO();

    ImFontConfig cfg{};
    cfg.FontDataOwnedByAtlas = false;

	this->font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\consola.ttf", 12.0f, &cfg);

	static const ImWchar icon_ranges[] = { 0xE000, 0xE046, 0 };

	ImFontConfig merge_weapon_cfg{};
	merge_weapon_cfg.FontDataOwnedByAtlas = false;
	merge_weapon_cfg.MergeMode = true;
	io.Fonts->AddFontFromMemoryTTF(weapon_icon_font, weapon_icon_font_len, 12.0f, &merge_weapon_cfg, icon_ranges);

    this->font_alt = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", 14.0f, &cfg);
    this->font_icons = io.Fonts->AddFontFromMemoryTTF(weapon_icon_font, weapon_icon_font_len, 16.0f, &cfg, icon_ranges);

    this->vel_buffer.resize(std::max<size_t>(1, static_cast<size_t>(cfg::world::velocity::sample_rate * cfg::world::velocity::sample_length)));

    return true;
}

void Overlays::RenderImpl() {
    auto snapshot = Cache::CopySnapshot();

    ImGui::PushFont(this->font);
    {
        RenderWatermark(snapshot);

        RenderEspStatus();

    #ifdef _DEBUG
        RenderDebugWindow(snapshot);
    #endif

    }
    ImGui::PopFont();

    ImGui::PushFont(this->font_alt);
    {
        RenderSpectatorList(snapshot);
        RenderSpeedChart(snapshot);
        RenderRadar(snapshot);
        RenderBomb(snapshot);
    }
    ImGui::PopFont();
}

void Overlays::RenderWatermark(const Snapshot& snapshot) {
    if (!cfg::settings::watermark)
        return;

    auto& io = ImGui::GetIO();
    auto d = ImGui::GetBackgroundDrawList();

    const auto& globals = snapshot.globals;

    static constexpr float margin = 10.0f;
    static constexpr float padding = 10.0f;
    std::string watermark_string = std::format("{} fps", (int)io.Framerate);

    if (globals.in_match)
        watermark_string += std::format(" | {}", globals.map_name);

    auto size = ImGui::CalcTextSize(watermark_string.data());

    auto rect_start = ImVec2(io.DisplaySize.x - margin - padding * 2.0f - size.x, margin);
    auto rect_end = ImVec2(io.DisplaySize.x - margin, margin + size.y + padding);
    auto pos = ImVec2(rect_start.x + padding, rect_start.y + padding * 0.6f );

    d->AddRectFilled(
        rect_start,
        rect_end,
        ImGui::GetColorU32(ImGuiCol_WindowBg, 200.0f / 255.0f),
        8.f
    );

    d->AddRect(
        rect_start,
        rect_end,
        ImGui::GetColorU32(ImGuiCol_Border, 200.0f / 255.0f),
        8.f
    );

    d->AddText(
        pos,
        ImGui::GetColorU32(ImGuiCol_Text),
        watermark_string.data()
    );
}

inline const Player* FindPlayerByPawnIndex(const std::vector<Player>& players, int index) {
    for (const auto& p : players) {
        if (p.pawn_controller_addr == index) {
            return &p;
        }
    }
    return nullptr;
}

void Overlays::RenderSpectatorList(const Snapshot& snapshot) {
    if (!cfg::world::spectators::enabled)
        return;

    const auto& players = snapshot.players;

    const bool is_menu_open = Renderer::IsOpen();
    const bool detailed = cfg::world::spectators::detailed;
    const bool self_only = cfg::world::spectators::self_only;

    ImGuiWindowFlags flags = ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_AlwaysAutoResize;
    ImGuiTableFlags flags_table = ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_BordersOuterH | ImGuiTableFlags_BordersV;

    bool should_render = false;
    for (const Player& p : players) {
        if (auto i = p.observer_services.target) {
            const Player* target = FindPlayerByPawnIndex(players, i);

            if (self_only && (!target || !target->localplayer))
                continue;

            should_render = true;
            break;
        }
    }

    if (!should_render && !is_menu_open)
        return;

    ImGui::SetNextWindowPos(cfg::world::spectators::pos, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(150.f, 50.f), ImVec2(FLT_MAX, FLT_MAX));

    if (!ImGui::Begin("Spectator list", nullptr, flags)) {
        ImGui::End();
        return;
    }

    if (is_menu_open)
        cfg::world::spectators::pos = ImGui::GetWindowPos();

    if (!should_render && is_menu_open) {
        ImGui::TextDisabled("No spectators");
        return ImGui::End();
    }

    if (detailed) {
        if (ImGui::BeginTable("##detailed", 3, flags_table)) {
            ImGui::TableSetupColumn("Name");
            ImGui::TableSetupColumn("Mode");
            ImGui::TableSetupColumn("Target");
            ImGui::TableHeadersRow();

            for (const Player& player : players) {
                if (player.alive) continue;

                int targetIndex = player.observer_services.target;
                if (targetIndex == 0) continue;

                const Player* target = FindPlayerByPawnIndex(players, targetIndex);

                if (self_only && (!target || !target->localplayer))
                    continue;

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0);
                ImGui::Text("%s", player.name);

                ImGui::TableSetColumnIndex(1);
                ImGui::Text("%s", player.observer_services.ToString());

                ImGui::TableSetColumnIndex(2);
                if (self_only) ImGui::Text("You");
                else if (player.observer_services.mode == ObserverMode::Free) ImGui::Text("No One");
                else ImGui::Text("%s", target ? target->name : "Invalid/bomb");
            }

            ImGui::EndTable();
        }
    }
    else {
        for (const Player& player : players) {
            if (player.alive) continue;
            int targetIndex = player.observer_services.target;
            if (targetIndex == 0) continue;
            const Player* target = FindPlayerByPawnIndex(players, targetIndex);

            if (self_only && (!target || !target->localplayer)) continue;

            ImGui::Text("%s", player.name);
        }
    }

    ImGui::End();
}

void Overlays::RenderSpeedChart(const Snapshot& snapshot) {
    if (!cfg::world::velocity::enabled)
        return;

    auto& io = ImGui::GetIO();
    auto d = ImGui::GetBackgroundDrawList();

    const auto& local = snapshot.local;

    const static float padding = 10.0f;
    const bool is_menu_open = Renderer::IsOpen();

    auto& pos = cfg::world::velocity::pos;
    auto& size = cfg::world::velocity::size;

    int rate = cfg::world::velocity::sample_rate;
    float length = cfg::world::velocity::sample_length;

    static int prev_rate = rate;
    static float prev_length = length;

    float left = pos.x + padding;
    float right = pos.x + size.x - padding;
    float bottom = pos.y + size.y - padding;
    float top = pos.y + padding;

    float width = right - left;
    float height = bottom - top;

    if (!is_menu_open && !local.alive)
        return;

    if (is_menu_open) {
        constexpr float height_padding = 25.0f;
        constexpr float altitude_padding = 10.0f;

        ImGui::SetNextWindowBgAlpha(0.1f);
        ImGui::SetNextWindowPos(pos - Vec2_t(0.0f, altitude_padding), ImGuiCond_Once);
        ImGui::SetNextWindowSize(size + Vec2_t(0.0f, height_padding), ImGuiCond_Once);
        if (ImGui::Begin("Velocity Graph", nullptr, ImGuiWindowFlags_NoCollapse))
        {
            pos = ImGui::GetWindowPos() + ImVec2(0.0f, altitude_padding);
            size = ImGui::GetWindowSize() - ImVec2(0.0f, height_padding);
        }
        ImGui::End();
    }

    if (prev_rate != rate || prev_length != length) {
        prev_rate = rate;
        prev_length = length;

        vel_buffer.resize(std::max<size_t>(1, static_cast<size_t>(rate * length)));
    }

    Vec2_t speed_2d(local.vel.x, local.vel.y);
    int speed = static_cast<int>(std::floor(speed_2d.len()));

    vel_accumulator += io.DeltaTime;
    if (vel_buffer.empty())
        vel_buffer.resize(1);

    size_t buff_size = vel_buffer.size();

    static std::vector<ImVec2> points;
    points.clear();
    points.reserve(buff_size);

    float sample_interval = 1.0f / std::max(1, rate);

    while (vel_accumulator >= sample_interval)
    {
        vel_accumulator -= sample_interval;
        vel_buffer[vel_index % buff_size] = speed;
        vel_index = (vel_index + 1) % buff_size;
    }

    int max_speed = 1;
    for (int v : vel_buffer)
        max_speed = std::max(max_speed, v);

    for (size_t i = 0; i < buff_size; ++i) {
        float t = i / float(std::max<size_t>(2, buff_size) - 1);

        float x = left + t * width;

        float normalized =
            vel_buffer[(i + vel_index) % buff_size] / float(max_speed);

        float y = bottom - (normalized * height);

        points.emplace_back(x, y);
    }

    d->AddPolyline(
        points.data(),
        static_cast<int>(points.size()),
        IM_COL32(255, 255, 255, 255),
        ImDrawFlags_None,
        1.0f
    );

    auto center = ImVec2(
        pos.x + size.x / 2,
        pos.y + size.y
    );

    d->AddText(
        center,
        IM_COL32(255, 255, 255, 255),
        std::to_string(speed).c_str());
}

#ifdef _DEBUG
void Overlays::RenderDebugWindow(const Snapshot& snapshot) {
    auto& io = ImGui::GetIO();
    auto d = ImGui::GetBackgroundDrawList();

    const auto& game = snapshot.game;
    const auto& bomb = snapshot.bomb;
    const auto& globals = snapshot.globals;
    const auto& players = snapshot.players;

    static int margin = 10;
    static int padding = 10;
    std::string debug_string = "> Game Debug Window\n";

    debug_string += std::format("Map: {}\n", globals.map_name);
    debug_string += std::format("Max Clients: {}\n", globals.max_clients);
    debug_string += std::format("Cache Refresh: {}ms\n", cfg::dev::cache_refresh_rate);

    if (bomb.is_planted) {
        debug_string += "Bomb:\n";
        debug_string += std::format("- Planted Site: {}\n", bomb.site == BombSite::A ? "A" : "B");
    }

    if (!players.empty())
        debug_string += std::format("Players ({}):\n", players.size());

	for (auto& player : players)
		debug_string += std::format(
			"- [{}] {} {}hp {} {}\n",
			player.index, player.name,
			player.health, player.weapon.name,
			player.weapon.icon
		);

    auto size = ImGui::CalcTextSize(debug_string.data());

    d->AddRectFilled(
        ImVec2(10 + margin - padding, io.DisplaySize.y - size.y - 20 - margin - padding),
        ImVec2(10 + size.x + margin + padding, io.DisplaySize.y - 20 - margin + padding),
        IM_COL32(0, 0, 0, 200),
        10.f
    );

    d->AddRect(
        ImVec2(10 + margin - padding, io.DisplaySize.y - size.y - 20 - margin - padding),
        ImVec2(10 + size.x + margin + padding, io.DisplaySize.y - 20 - margin + padding),
        IM_COL32(100, 100, 100, 200),
        10.f
    );

    d->AddText(
        ImVec2(10 + margin, io.DisplaySize.y - size.y - 20 - margin),
        IM_COL32(255, 255, 255, 255),
        debug_string.data()
    );
}
#endif

void Overlays::RenderRadar(const Snapshot& snapshot) {
    if (!cfg::world::radar::enabled)
        return;

    const auto& local = snapshot.local;
    const auto& players = snapshot.players;
    const auto& matrix = snapshot.game.view_matrix;

    const bool is_menu_open = Renderer::IsOpen();

    if (!is_menu_open && !local.alive)
        return;

    auto& pos = cfg::world::radar::pos;
    auto& size = cfg::world::radar::size;
    float range = cfg::world::radar::range;

    if (is_menu_open) {
        ImGui::SetNextWindowBgAlpha(0.0f);
        ImGui::SetNextWindowPos(pos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(size, ImGuiCond_Once);
        if (ImGui::Begin("Radar", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar)) {
            pos = ImGui::GetWindowPos();
            size = ImGui::GetWindowSize();
        }
        ImGui::End();
    }

    auto d = ImGui::GetBackgroundDrawList();

    const float cx = pos.x + size.x * 0.5f;
    const float cy = pos.y + size.y * 0.5f;
    const float rx = size.x * 0.5f;
    const float ry = size.y * 0.5f;
    const float radius = std::min(rx, ry);
    const float half_w = rx - 6.f;
    const float half_h = ry - 6.f;

    float cam_rx = 1.0f;
    float cam_ry = 0.0f;
    float cam_fx = 0.0f;
    float cam_fy = 1.0f;
    if (!cfg::world::radar::no_rotate) {
        cam_rx = matrix.matrix[0][0];
        cam_ry = matrix.matrix[0][1];
        const float len = sqrtf(cam_rx * cam_rx + cam_ry * cam_ry);
        if (len > 0.001f) {
            cam_rx /= len;
            cam_ry /= len;
        }
        cam_fx = -cam_ry;
        cam_fy = cam_rx;
    }

    d->AddRectFilled(
        ImVec2(pos.x, pos.y),
        ImVec2(pos.x + size.x, pos.y + size.y),
        IM_COL32(0, 0, 0, 50),
        6.f
    );

    d->AddRect(
        ImVec2(pos.x, pos.y),
        ImVec2(pos.x + size.x, pos.y + size.y),
        IM_COL32(80, 80, 80, 100),
        6.f
    );

    d->AddCircle(ImVec2(cx, cy), radius * 0.333f, IM_COL32(50, 50, 50, 120));
    d->AddCircle(ImVec2(cx, cy), radius * 0.666f, IM_COL32(50, 50, 50, 120));
    d->AddLine(ImVec2(pos.x + 4.f, cy), ImVec2(pos.x + size.x - 4.f, cy), IM_COL32(50, 50, 50, 120));
    d->AddLine(ImVec2(cx, pos.y + 4.f), ImVec2(cx, pos.y + size.y - 4.f), IM_COL32(50, 50, 50, 120));

    for (const auto& player : players) {
        if (!player.alive || player.localplayer)
            continue;

        Vec3_t delta = player.pos - local.pos;
        float dist = sqrtf(delta.x * delta.x + delta.y * delta.y);

        if (dist > range)
            continue;

        float nx = delta.x / range;
        float ny = delta.y / range;

        float sx, sy;
        if (!cfg::world::radar::no_rotate) {
            float rad_x = nx * cam_rx + ny * cam_ry;
            float rad_y = nx * cam_fx + ny * cam_fy;
            sx = cx + rad_x * half_w;
            sy = cy - rad_y * half_h;
        } else {
            sx = cx + nx * half_w;
            sy = cy - ny * half_h;
        }

        bool mate = player.team == local.team;
        ImU32 col = mate
            ? IM_COL32(0, 220, 80, 255)
            : IM_COL32(220, 50, 50, 255);

        d->AddCircleFilled(ImVec2(sx, sy), 4.f, col);
        d->AddCircle(ImVec2(sx, sy), 4.f, IM_COL32(0, 0, 0, 180));
    }

    d->AddCircleFilled(ImVec2(cx, cy), 5.f, IM_COL32(100, 180, 255, 255));
    d->AddCircle(ImVec2(cx, cy), 5.f, IM_COL32(0, 0, 0, 180));

    d->AddText(ImVec2(pos.x + 6.f, pos.y + 4.f), IM_COL32(180, 180, 180, 200), "Radar");
}

void Overlays::RenderBomb(const Snapshot& snapshot) {
    if (!cfg::world::bomb::location && !cfg::world::bomb::timer)
        return;

    auto& io = ImGui::GetIO();

    const auto& bomb = snapshot.bomb;
    const auto& local = snapshot.local;
    auto matrix = snapshot.game.view_matrix;

    const bool is_menu_open = Renderer::IsOpen();

    float width = 20.f;
    float height = 20.f;
    float rounding = 4.f;

    static int margin = 4;
    static int padding = 6;
    float bar_height = 3.f;
    float element_gap = 6.f;

    auto duration_str = std::format("{}s", bomb.is_planted ? bomb.time_left : 40.0f);
    auto bombsite_str = std::string(!bomb.is_planted || bomb.site == BombSite::A ? "A" : "B");

    std::string bomb_string = "";

    if (cfg::world::bomb::location)
        bomb_string += "SITE " + bombsite_str;

    if (cfg::world::bomb::timer)
    {
        if (cfg::world::bomb::location)
            bomb_string += " | ";

        bomb_string += duration_str;
    }

    auto text_size = ImGui::CalcTextSize(bomb_string.data());

    ImGui::PushFont(this->font_icons);
    auto icon_size = ImGui::CalcTextSize(WeaponIcons::C4);
    ImGui::PopFont();

    float content_width = icon_size.x + element_gap + text_size.x;
    float content_height = std::max(icon_size.y, text_size.y);

    width = content_width + (padding * 2);
    height = content_height + (padding * 2) + (cfg::world::bomb::timer ? bar_height + 2.f : 0.f);

    if (is_menu_open) {
        ImGui::SetNextWindowBgAlpha(0.0f);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));

        float title_bar_height = ImGui::GetFrameHeight();
        ImGui::SetNextWindowPos(cfg::world::bomb::pos, ImGuiCond_Once);
        ImGui::SetNextWindowSize(ImVec2(width, height + title_bar_height), ImGuiCond_Always);

        if (ImGui::Begin("Bomb Window", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoResize)) {
            cfg::world::bomb::pos = ImGui::GetWindowPos();
        }
        ImGui::End();

        ImGui::PopStyleVar();
    }

    if (!bomb.is_planted && !is_menu_open)
        return;

    if (bomb.is_planted && !bomb.pos.length() && !is_menu_open)
        return;

    if (!local.alive && !is_menu_open)
        return;

    Vec2_t screen_pos;
    bool on_top = bomb.is_planted ? matrix.wts(bomb.pos, io.DisplaySize, screen_pos) : false;

    auto dist = local.pos.dist_to(bomb.pos);

    if (is_menu_open) on_top = false;
    if (dist > 1500.f) on_top = false;

    float render_x = 0.f;
    float render_y = 0.f;

    if (on_top && bomb.is_planted && !cfg::world::bomb::hud) {
        render_x = screen_pos.x - (width * 0.5f);
        render_y = screen_pos.y + margin;
    }
    else {
        float title_bar_height = ImGui::GetFrameHeight();
        render_x = cfg::world::bomb::pos.x;
        render_y = cfg::world::bomb::pos.y + title_bar_height;
    }

    auto d = ImGui::GetBackgroundDrawList();
    const ImGuiStyle& style = ImGui::GetStyle();

    d->AddRectFilled(
        ImVec2(render_x, render_y),
        ImVec2(render_x + width, render_y + height),
        ImGui::GetColorU32(ImGuiCol_WindowBg, 220.0f / 255.0f),
        rounding
    );

    d->AddRect(
        ImVec2(render_x, render_y),
        ImVec2(render_x + width, render_y + height),
        ImGui::GetColorU32(ImGuiCol_Border),
        rounding
    );

    d->AddText(
        this->font_icons,
        16.0f,
        ImVec2(render_x + padding, render_y + padding + (content_height - icon_size.y) * 0.5f),
        ImGui::GetColorU32(ImGuiCol_CheckMark),
        WeaponIcons::C4
    );

    d->AddText(
        ImVec2(render_x + padding + icon_size.x + element_gap, render_y + padding + (content_height - text_size.y) * 0.5f),
        ImGui::GetColorU32(ImGuiCol_Text),
        bomb_string.data()
    );

    if (cfg::world::bomb::timer)
    {
        float time_left = bomb.is_planted ? bomb.time_left : 40.f;
        float progress = std::clamp(time_left / 40.f, 0.f, 1.f);

        const ImVec4& urgent_color = style.Colors[ImGuiCol_PlotHistogramHovered];
        const ImVec4& safe_color = style.Colors[ImGuiCol_PlotHistogram];
        ImU32 bar_color = ImGui::ColorConvertFloat4ToU32(ImVec4(
            urgent_color.x + (safe_color.x - urgent_color.x) * progress,
            urgent_color.y + (safe_color.y - urgent_color.y) * progress,
            urgent_color.z + (safe_color.z - urgent_color.z) * progress,
            urgent_color.w + (safe_color.w - urgent_color.w) * progress));

        ImVec2 bar_start(render_x + rounding, render_y + height - bar_height - 4.f);
        ImVec2 bar_end(render_x + width - rounding, render_y + height - bar_height - 4.f);
        float max_bar_width = bar_end.x - bar_start.x;

        d->AddLine(bar_start, bar_end, ImGui::GetColorU32(ImGuiCol_FrameBg), bar_height);

        if (progress > 0.f)
        {
            ImVec2 bar_filled_end(bar_start.x + (max_bar_width * progress), bar_end.y);
            d->AddLine(bar_start, bar_filled_end, bar_color, bar_height);
        }
    }
}

void Overlays::RenderEspStatus() {
    if (cfg::enabled || !Renderer::IsOpen())
        return;

    auto d = ImGui::GetBackgroundDrawList();
    auto menu_pos = Menu::GetPos();
    auto menu_size = Menu::GetSize();

    constexpr int margin = 10;
    constexpr int padding = 10;
    constexpr auto message = "Settings can be changed now and will take effect when ESP is enabled.";

    auto max_width = menu_size.x - padding * 2;
    auto size = ImGui::CalcTextSize(message, nullptr, false, max_width);
    auto rect_start = ImVec2(menu_pos.x, menu_pos.y + menu_size.y + margin);
    auto rect_end = ImVec2(menu_pos.x + menu_size.x, rect_start.y + padding * 2 + size.y);
    auto pos = ImVec2(rect_start.x + padding, rect_start.y + padding);

    d->AddRectFilled(rect_start, rect_end, IM_COL32(0, 0, 0, 200), 10.f);
    d->AddRect(rect_start, rect_end, IM_COL32(100, 100, 100, 200), 10.f);

    d->AddText(this->font, this->font->LegacySize, pos, IM_COL32(255, 255, 255, 255), message, nullptr, max_width);
}
