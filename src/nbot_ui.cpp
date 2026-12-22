#include "nbot_ui.hpp"
#include "core.hpp"
#include <algorithm>
#include <cfloat>
#include <cstdio>
#include <utility>

namespace nbot {
namespace {

ImVec4 Rgb(int r, int g, int b, float a = 1.f) {
    return ImVec4(r / 255.f, g / 255.f, b / 255.f, a);
}

bool Action(const char* label, ImVec4 color, ImVec2 size) {
    ImVec4 hover(color.x - .05f, color.y - .05f, color.z - .05f, color.w);
    ImVec4 press(color.x - .10f, color.y - .10f, color.z - .10f, color.w);
    ImGui::PushStyleColor(ImGuiCol_Button, color);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, hover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, press);
    bool hit = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return hit;
}

}

void Draw(State& s) {
    auto& engine = Engine::get();
    if (engine.pollPlay()) s.restart = true;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float shortSide = std::max(1.f, std::min(screen.x, screen.y));
    const float k = std::clamp(shortSide / 640.f, .82f, 1.25f);
    const float panelWidth = std::max(260.f, std::min(420.f * k, screen.x - 24.f));
    const float panelHeight = std::max(220.f, screen.y - 24.f);

    // Light frosted-glass palette. Window alpha lets the game remain visible behind it.
    const ImVec4 ink = Rgb(35, 42, 55);
    const ImVec4 muted = Rgb(105, 115, 130);
    const ImVec4 glass = Rgb(250, 252, 255, .88f);
    const ImVec4 card = Rgb(232, 237, 245, .94f);
    const ImVec4 accent = Rgb(75, 105, 220);
    const ImVec4 red = Rgb(218, 70, 88);

    const std::pair<ImGuiStyleVar, float> floats[] = {
        {ImGuiStyleVar_WindowRounding, 20.f}, {ImGuiStyleVar_ChildRounding, 13.f},
        {ImGuiStyleVar_FrameRounding, 11.f}, {ImGuiStyleVar_ScrollbarSize, 12.f}};
    for (auto [var, value] : floats) ImGui::PushStyleVar(var, value * k);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(17.f * k, 15.f * k));
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(13.f * k, 12.f * k));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(9.f * k, 10.f * k));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.f);

    ImGui::PushStyleColor(ImGuiCol_Text, ink);
    ImGui::PushStyleColor(ImGuiCol_TextDisabled, muted);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, glass);
    ImGui::PushStyleColor(ImGuiCol_Border, Rgb(255, 255, 255, .75f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, card);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Rgb(238, 242, 248, .78f));
    ImGui::PushStyleColor(ImGuiCol_Header, Rgb(190, 205, 250));
    ImGui::PushStyleColor(ImGuiCol_HeaderHovered, Rgb(210, 220, 250));

    ImGui::PushFont(nullptr, 16.f * k);
    ImGui::SetNextWindowPos(ImVec2(screen.x * .5f, screen.y * .5f), ImGuiCond_FirstUseEver, ImVec2(.5f, .5f));
    ImGui::SetNextWindowSize(ImVec2(panelWidth, panelHeight), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(250.f, 190.f), ImVec2(std::max(250.f, screen.x - 12.f), screen.y - 12.f));

    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings |
                                   ImGuiWindowFlags_NoCollapse;
    if (ImGui::Begin("##nbot", nullptr, flags)) {
        const float width = ImGui::GetContentRegionAvail().x;
        ImGui::PushFont(nullptr, 25.f * k);
        ImGui::TextUnformatted("nBot");
        ImGui::PopFont();
        ImGui::SameLine();
        ImGui::SetCursorPosX(std::max(ImGui::GetCursorPosX(), ImGui::GetWindowContentRegionMax().x - 42.f * k));
        if (Action("Close", card, ImVec2(42.f * k, 38.f * k))) s.open = false;

        const auto mode = engine.mode();
        const ImVec4 tint = mode == Mode::Recording ? red : (mode == Mode::Playing || mode == Mode::Loading) ? accent : muted;
        const char* state = mode == Mode::Recording ? "RECORDING" : mode == Mode::Loading ? "LOADING MACRO" : mode == Mode::Playing ? "CLICKBOT PLAYING" : "READY";
        ImGui::TextColored(tint, "%s", state);
        ImGui::TextDisabled("Frame %u   |   %zu inputs", engine.frame(), engine.inputs());
        ImGui::Separator();

        ImGui::SetNextItemWidth(-FLT_MIN);
        ImGui::InputTextWithHint("##name", "Macro name", s.name, sizeof(s.name));

        const float gap = ImGui::GetStyle().ItemSpacing.x;
        const float buttonWidth = std::max(1.f, (width - gap * 2.f) / 3.f);
        const ImVec2 buttonSize(buttonWidth, 52.f * k);
        if (Action("Record", red, buttonSize)) s.restart = engine.record(s.name);
        ImGui::SameLine();
        if (Action("Clickbot", accent, buttonSize)) engine.requestPlay(s.name);
        ImGui::SameLine();
        if (Action("Stop", card, buttonSize)) engine.stop();

        if (!engine.status().empty()) ImGui::TextWrapped("%s", engine.status().c_str());
        ImGui::Separator();
        ImGui::TextUnformatted("Saved macros");

        // A bounded child region prevents the panel growing beyond smaller phone screens.
        const float listHeight = std::max(72.f, std::min(190.f * k, ImGui::GetContentRegionAvail().y - 8.f));
        if (ImGui::BeginChild("##list", ImVec2(0.f, listHeight), ImGuiChildFlags_Borders)) {
            const auto names = engine.list();
            if (names.empty()) ImGui::TextDisabled("Nothing saved yet");
            for (const auto& name : names) {
                if (!ImGui::Selectable(name.c_str(), name == s.name, 0, ImVec2(0.f, 38.f * k))) continue;
                std::snprintf(s.name, sizeof(s.name), "%s", name.c_str());
                nbm::Macro macro;
                if (engine.inspect(name, macro)) {
                    const auto report = nbm::analyze(macro);
                    s.report = std::to_string(report.presses) + " presses, " +
                               std::to_string(report.releases) + " releases, " +
                               (report.clean() ? "no input issues" : "input issues found");
                } else {
                    s.report = engine.status();
                }
            }
        }
        ImGui::EndChild();
        if (!s.report.empty()) ImGui::TextWrapped("%s", s.report.c_str());
        ImGui::TextDisabled("Native 2.2 physics  |  Android-friendly layout");
    }
    ImGui::End();
    ImGui::PopFont();
    ImGui::PopStyleColor(8);
    ImGui::PopStyleVar(8);
}

}
