#include "ui/mission_hud.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace strefa::ui {
namespace {
ImTextureRef texture(const Image& image) {
    return ImTextureRef{static_cast<ImTextureID>(image.handle)};
}
// Slots 1-3 with their stock; the active one is highlighted, placed C4 charges are shown as armed.
void weapon_bar(const MissionHudView& view) {
    const auto& stock = view.weapons();
    const auto slot = [&](game::Weapon weapon, const char* label, unsigned left, unsigned capacity) {
        const bool active = stock.weapon == weapon;
        ImGui::SameLine();
        ImGui::PushStyleColor(ImGuiCol_Text,
                              active ? ImVec4{.95F, .86F, .45F, 1} : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        ImGui::Text("%s%s %u/%u%s", active ? "> " : "", label, left, capacity, active ? " <" : "");
        ImGui::PopStyleColor();
    };
    ImGui::TextUnformatted("|");
    slot(game::Weapon::rifle, "[1] Karabin", static_cast<unsigned>(view.ammunition()), game::rifle_magazine);
    slot(game::Weapon::shotgun, "[2] Strzelba", stock.shells, game::shotgun_tube);
    slot(game::Weapon::c4, "[3] C4", stock.charges, game::c4_stock);
    if (stock.placed) {
        ImGui::SameLine();
        ImGui::TextColored({1, .4F, .3F, 1}, "UZBROJONE C4: %u [E]", stock.placed);
    }
}
// Confirmed hit at the crosshair: four short strokes; a destroyed target gets two spreading marks and a caption.
// Shape and text carry the meaning, not only the colour. The caption always stays inside the canvas.
void hit_marker(ImDrawList& draw, const MissionHudView& view, ImVec2 mouse, ImVec2 start, ImVec2 end, float zoom,
                const Fonts& fonts) {
    if (!view.signal.visible()) return;
    const auto& hit = view.signal.hit;
    const float age = static_cast<float>(view.signal.age) / static_cast<float>(hit.duration());
    const bool kill = hit.kind == game::HitKind::kill;
    const int alpha = static_cast<int>(255 * (1 - age * age));
    const ImU32 color = kill ? IM_COL32(255, 120, 70, alpha) : IM_COL32(255, 255, 255, alpha);
    const ImU32 outline = IM_COL32(0, 0, 0, alpha * 3 / 4);
    const float width = std::max(1.5F, zoom * .8F);
    // The pointer may leave the canvas while still aiming; the mark then stays on the nearest edge.
    const ImVec2 center{std::clamp(mouse.x, start.x, end.x), std::clamp(mouse.y, start.y, end.y)};
    const auto strokes = [&](float inner, float length) {
        for (const ImVec2 side : {ImVec2{-1, -1}, ImVec2{1, -1}, ImVec2{-1, 1}, ImVec2{1, 1}}) {
            const ImVec2 from{center.x + side.x * inner * zoom, center.y + side.y * inner * zoom};
            const ImVec2 to{from.x + side.x * length * zoom, from.y + side.y * length * zoom};
            draw.AddLine(from, to, outline, width + 2);
            draw.AddLine(from, to, color, width);
        }
    };
    if (!kill) {
        strokes(3, 3);
        return;
    }
    strokes(3 + 4 * age, 4);
    strokes(9 + 8 * age, 3);
    std::string caption = "CEL ZNISZCZONY";
    if (hit.eliminated > 1) caption += " ×" + std::to_string(hit.eliminated);
    ImGui::PushFont(fonts.heading, 20);
    const ImVec2 size = ImGui::CalcTextSize(caption.c_str());
    const float gap = 22 * zoom;
    const float below = center.y + gap;
    const float top = below + size.y <= end.y ? below : center.y - gap - size.y;
    const ImVec2 at{std::clamp(center.x - size.x * .5F, start.x, std::max(start.x, end.x - size.x)),
                    std::clamp(top, start.y, std::max(start.y, end.y - size.y))};
    draw.AddText({at.x + 1, at.y + 1}, outline, caption.c_str());
    draw.AddText(at, color, caption.c_str());
    ImGui::PopFont();
}
// Application message over the top of the canvas, so that it never resizes or moves the playfield. It fades from
// view a few seconds after it appears or after `repeated` (the same refusal again).
void message_overlay(ImDrawList& draw, std::string_view message, bool repeated, ImVec2 start, ImVec2 end, float scale) {
    constexpr float seconds = 8;
    auto* storage = ImGui::GetStateStorage();
    const ImGuiID shown = ImGui::GetID("MessageShown"), since = ImGui::GetID("MessageSince");
    const int current = static_cast<int>(ImGui::GetID(message.data(), message.data() + message.size()));
    const float now = static_cast<float>(ImGui::GetTime());
    if (repeated || storage->GetInt(shown) != current) {
        storage->SetInt(shown, current);
        storage->SetFloat(since, now);
    }
    if (message.empty() || now - storage->GetFloat(since) > seconds) return;
    const float pad = 6 * scale, wrap = std::max(1.F, end.x - start.x - 4 * pad);
    const char* last = message.data() + message.size();
    const ImVec2 size = ImGui::CalcTextSize(message.data(), last, false, wrap);
    const ImVec2 at{start.x + 2 * pad, start.y + 2 * pad};
    draw.AddRectFilled({at.x - pad, at.y - pad}, {at.x + size.x + pad, at.y + size.y + pad}, IM_COL32(12, 18, 12, 225),
                       3 * scale);
    draw.AddText(ImGui::GetFont(), ImGui::GetFontSize(), at, IM_COL32(255, 158, 77, 255), message.data(), last, wrap);
}
} // namespace

Action draw_mission_hud(MissionHudFrame& hud, const FrameInfo& frame, const Fonts& fonts) {
    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::Begin("MissionHud", nullptr,
                 ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize
                         | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar);
    // Space belongs to jumping in this screen, not to activating a focused menu button.
    ImGui::PushItemFlag(ImGuiItemFlags_NoNav, true);
    const bool back = ImGui::Button("Menu [Esc]");
    ImGui::SameLine();
    const bool tools = ImGui::Button("Laboratorium GPU");
    ImGui::SameLine();
    hud.input.toggle_pause = ImGui::Button(hud.paused ? "Wznów" : "Pauza");
    ImGui::SameLine();
    hud.input.reset = ImGui::Button(hud.scene_mission ? "Od nowa [F5]" : "Nowa misja [F5]");
    ImGui::SameLine();
    if (hud.arena)
        ImGui::TextUnformatted("Arena – Sparing");
    else {
        ImGui::Text("Tarcze %d/3  |  Granaty %d", hud.game.score(), hud.game.grenade_stock());
        ImGui::SameLine();
        weapon_bar(hud.game);
    }
    if (viewport->WorkSize.x / frame.scale >= 700) ImGui::SameLine();
    const float fuel = hud.game.player().fuel / hud.game.fuel_capacity();
    ImGui::PushStyleColor(ImGuiCol_PlotHistogram, ImVec4{.72F, .82F, .40F, 1});
    ImGui::ProgressBar(fuel, {90 * frame.scale, 0}, "Paliwo");
    ImGui::PopStyleColor();
    if (hud.arena)
        ImGui::TextDisabled("ARENA: próba ustawienia i ruchu, bez broni. Sparingpartner stoi nieruchomo.");
    else if (hud.game.reload_remaining() > 0)
        ImGui::Text("Przeładowanie %.1f s", static_cast<double>(hud.game.reload_remaining()));
    else
        ImGui::TextDisabled(
                "%s", !hud.scene_mission ? "SCENA LABORATORYJNA / F5 rozpoczyna nową misję"
                                         : "MISJA: 3 tarcze + zielone wyjście. Pomarańczowe przegrody są zniszczalne.");
    if (hud.game.finished && !hud.arena) {
        ImGui::PushFont(fonts.heading, 22);
        ImGui::TextWrapped("MISJA UKOŃCZONA  /  F5 — kolejna próba");
        ImGui::PopFont();
    }
    if (hud.lighting_quality) {
        ImGui::SetNextItemWidth(120 * frame.scale);
        ImGui::Combo("Światło (eksp.)", hud.lighting_quality, "Wyłączone\0Niskie\0Wysokie\0");
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", core::lighting_cost.data());
        ImGui::SameLine();
    }
    if (ImGui::Button(hud.arena ? "Klasyczna" : "Arena – Sparing"))
        hud.input.select = hud.arena ? game::MissionVariant::classic : game::MissionVariant::arena;
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", hud.arena ? "Zaczyna od nowa misję z tarczami i bronią."
                                          : "Pusty ring i nieruchomy sparingpartner. Zaczyna scenę od nowa.");
    bool confirm = false;
    if (hud.lighting_quality) confirm = experimental_notice(frame);
    if (hud.vfx_quality) {
        ImGui::SetNextItemWidth(140 * frame.scale);
        ImGui::Combo("Efekty", hud.vfx_quality, "Wyłączone\0Niskie\0Wysokie\0");
    }
    if (hud.clock) {
        if (hud.vfx_quality) ImGui::SameLine();
        clock_stats(*hud.clock);
    }
    const auto room = ImGui::GetContentRegionAvail();
    const float fit = std::min(room.x / gpu::width, (room.y - 2 * ImGui::GetTextLineHeightWithSpacing()) / gpu::height);
    const float zoom = fit >= 1 ? std::floor(fit) : std::max(.1F, fit);
    const ImVec2 size{gpu::width * zoom, gpu::height * zoom};
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.F, (room.x - size.x) * .5F));
    const auto start = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("MissionCanvas", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    const bool hover = ImGui::IsItemHovered(), canvas_active = ImGui::IsItemActive();
    auto* draw = ImGui::GetWindowDrawList();
    const ImVec2 end{start.x + size.x, start.y + size.y};
    draw->PushClipRect(start, end, true);
    draw->AddImage(texture(hud.world), start, end);
    hud.input.controls.aim = hud.game.player().feet + hud.game.player().aim * 40 + game::Vec2{0, -12};
    if (hud.focused && !ImGui::GetIO().WantTextInput && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) {
        auto& input = hud.input.controls;
        input.move = static_cast<float>(ImGui::IsKeyDown(ImGuiKey_D) || ImGui::IsKeyDown(ImGuiKey_RightArrow))
                   - static_cast<float>(ImGui::IsKeyDown(ImGuiKey_A) || ImGui::IsKeyDown(ImGuiKey_LeftArrow));
        input.jump = ImGui::IsKeyPressed(ImGuiKey_Space, false);
        input.reload = ImGui::IsKeyPressed(ImGuiKey_R, false);
        hud.input.reset = hud.input.reset || ImGui::IsKeyPressed(ImGuiKey_F5, false);
        input.grenade = ImGui::IsKeyPressed(ImGuiKey_G, false);
        input.detonate = ImGui::IsKeyPressed(ImGuiKey_E, false) || ImGui::IsKeyPressed(ImGuiKey_F, false);
        input.weapon = ImGui::IsKeyPressed(ImGuiKey_1, false) ? 1U
                     : ImGui::IsKeyPressed(ImGuiKey_2, false) ? 2U
                     : ImGui::IsKeyPressed(ImGuiKey_3, false) ? 3U
                                                              : 0U;
        const auto mouse = ImGui::GetIO().MousePos;
        // Retain the direction outside the canvas; clamp the target to world bounds.
        // Active/hovered controls in this window continue to own mouse input.
        const bool pointer_controls =
                hover || canvas_active || (!ImGui::IsAnyItemHovered() && !ImGui::IsAnyItemActive());
        if (pointer_controls) {
            input.aim = {std::clamp((mouse.x - start.x) / zoom + hud.camera[0], 0.F, static_cast<float>(gpu::width)),
                         std::clamp((mouse.y - start.y) / zoom + hud.camera[1], 0.F, static_cast<float>(gpu::height))};
            input.fire = ImGui::IsMouseDown(ImGuiMouseButton_Left);
            input.jet = ImGui::IsMouseDown(ImGuiMouseButton_Right);
            if (const float wheel = ImGui::GetIO().MouseWheel; wheel != 0 && input.weapon == 0) {
                const auto current = static_cast<unsigned>(hud.game.weapons().weapon);
                input.weapon = (current + (wheel < 0 ? 1U : 2U)) % 3U + 1U; // wheel down = next slot
            }

            draw->AddCircle(mouse, 3 * zoom, IM_COL32(226, 237, 170, 240), 16, std::max(1.F, zoom * .5F));
            draw->AddLine({mouse.x - 5 * zoom, mouse.y}, {mouse.x + 5 * zoom, mouse.y}, IM_COL32(226, 237, 170, 160));
            draw->AddLine({mouse.x, mouse.y - 5 * zoom}, {mouse.x, mouse.y + 5 * zoom}, IM_COL32(226, 237, 170, 160));
            hit_marker(*draw, hud.game, mouse, start, end, zoom, fonts);
        } else
            input.aim = hud.game.player().feet + hud.game.player().aim * 40 + game::Vec2{0, -12};
    }
    message_overlay(*draw, frame.message, hud.input.select.has_value() || confirm, start, end, frame.scale);
    draw->PopClipRect();
    draw->AddRect(start, end, IM_COL32(141, 158, 117, 160));
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s", hud.arena ? "A/D: ruch   Spacja: skok   PPM: plecak   Mysz: celowanie"
                                       : "A/D: ruch   Spacja: skok   PPM: plecak   LPM: strzał / C4   R: przeładuj   "
                                         "G: granat   1/2/3, kółko: broń   E/F: detonacja C4");
    ImGui::PopStyleColor();
    ImGui::PopItemFlag();
    ImGui::End();
    if (back || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) return Action::back;
    return tools ? Action::open_gpu : confirm ? Action::confirm_settings : Action::none;
}

} // namespace strefa::ui
