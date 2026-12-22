#pragma once
#include <imgui.h>
#include "../shared/nbm.hpp"
#include <string>
#include <vector>

namespace nbot {

enum class Tab { Replay, Assist, Editor, Visuals };

struct State {
    char name[64] = "my_macro";
    std::string report;
    bool open = true;
    bool restart = false;
    Tab tab = Tab::Replay;

    // Editor works on a local copy until the user explicitly saves it.
    nbm::Macro editMacro;
    std::string editName;
    int selectedEvent = -1;
    bool editorLoaded = false;

    int swiftClicks = 1;
    bool autoclicker = false;
    bool pathfinder = false;
    bool jumpPad = false;
    bool dashOrb = false;
    bool bluePad = false;
    bool hitboxes = false;
    bool trajectory = false;
    bool layout = false;
    bool noLevelEffects = false;
    bool noMirrorPortals = false;
    bool tpsBypass = false;
};

void Draw(State& s);

}
