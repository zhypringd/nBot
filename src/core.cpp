#include "core.hpp"
#include <algorithm>
#include <cctype>
#include <fstream>
#include <chrono>

namespace nbot {
namespace fs = std::filesystem;

std::string cleanName(const std::string& name) {
    std::string out;
    for (unsigned char c : name) {
        if (std::isalnum(c) || c == '_' || c == '-') out += static_cast<char>(c);
        else if (c == ' ') out += '_';
        if (out.size() >= 48) break;
    }
    return out.empty() ? "untitled" : out;
}

Engine& Engine::get() { static Engine e; return e; }

void Engine::setDirectory(fs::path dir) {
    m_dir = std::move(dir);
    std::error_code ec;
    fs::create_directories(m_dir, ec);
}

fs::path Engine::path(const std::string& name) const { return m_dir / (cleanName(name) + ".nbm"); }

bool Engine::record(const std::string& name) {
    stop();
    if (m_dir.empty()) return false;
    m_name = cleanName(name);
    std::error_code ec;
    if (fs::exists(path(m_name), ec)) { m_status = "Name already used"; return false; }
    m_macro = {};
    m_frame = 0;
    m_mode = Mode::Recording;
    m_status = "Recording: close nBot and play a level";
    return true;
}

bool Engine::inspect(const std::string& name, nbm::Macro& out) {
    std::ifstream in(path(name), std::ios::binary | std::ios::ate);
    if (!in) { m_status = "Macro not found"; return false; }
    auto size = static_cast<std::streamoff>(in.tellg());
    if (size < 0 || size > 32 * 1024 * 1024) { m_status = "File too large"; return false; }
    std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
    in.seekg(0);
    if (!in.read(reinterpret_cast<char*>(data.data()), size)) { m_status = "Read failed"; return false; }
    return nbm::decode(data, out, m_status);
}

bool Engine::saveMacro(const std::string& name, const nbm::Macro& macro) {
    if (m_dir.empty() || macro.events.size() > nbm::kMaxEvents) {
        m_status = "Cannot save macro: invalid directory or event count";
        return false;
    }
    // Keep event order deterministic after frame edits.
    nbm::Macro copy = macro;
    std::stable_sort(copy.events.begin(), copy.events.end(), [](const auto& a, const auto& b) {
        return a.frame < b.frame;
    });
    const auto data = nbm::encode(copy);
    std::ofstream out(path(name), std::ios::binary | std::ios::trunc);
    if (!out) { m_status = "Could not open macro for writing"; return false; }
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    out.close();
    m_status = out ? "Saved edited macro " + cleanName(name) + ".nbm" : "Save failed";
    return static_cast<bool>(out);
}

bool Engine::play(const std::string& name) {
    stop();
    nbm::Macro m;
    if (!inspect(name, m)) return false;
    m_macro = std::move(m);
    m_index = 0;
    m_frame = 0;
    m_mode = Mode::Playing;
    m_status = "Playing: enter or restart the level";
    return true;
}

bool Engine::requestPlay(const std::string& name) {
    // Keep at most one decoder worker alive; never block the UI waiting for it.
    if (m_load.valid()) return false;
    stop();
    if (m_dir.empty()) { m_status = "Macro directory is unavailable"; return false; }
    const auto file = path(name);
    m_mode = Mode::Loading;
    m_status = "Loading macro...";
    m_load = std::async(std::launch::async, [file]() -> LoadResult {
        LoadResult result;
        std::ifstream in(file, std::ios::binary | std::ios::ate);
        if (!in) { result.error = "Macro not found"; return result; }
        const auto size = static_cast<std::streamoff>(in.tellg());
        if (size < 0 || size > 32 * 1024 * 1024) { result.error = "File too large"; return result; }
        std::vector<std::uint8_t> data(static_cast<std::size_t>(size));
        in.seekg(0);
        if (!in.read(reinterpret_cast<char*>(data.data()), size)) { result.error = "Read failed"; return result; }
        result.ok = nbm::decode(data, result.macro, result.error);
        return result;
    });
    return true;
}

bool Engine::pollPlay() {
    if (!m_load.valid()) return false;
    if (m_load.wait_for(std::chrono::seconds(0)) != std::future_status::ready) return false;
    auto result = m_load.get();
    // Stop may have been pressed while the worker was decoding. Discard its result.
    if (m_mode != Mode::Loading) return false;
    if (!result.ok) {
        m_mode = Mode::Idle;
        m_status = result.error.empty() ? "Macro load failed" : result.error;
        return false;
    }
    m_macro = std::move(result.macro);
    m_index = 0;
    m_frame = 0;
    m_mode = Mode::Playing;
    m_status = "Playing: enter or restart the level";
    return true;
}

bool Engine::save() {
    if (m_mode != Mode::Recording || m_macro.events.empty()) return false;
    auto data = nbm::encode(m_macro);
    std::ofstream out(path(m_name), std::ios::binary | std::ios::trunc);
    out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    out.close();
    m_status = out ? "Saved " + m_name + ".nbm" : "Save failed";
    return static_cast<bool>(out);
}

void Engine::stop() {
    if (m_mode == Mode::Recording) save();
    if (m_mode != Mode::Loading) m_mode = Mode::Idle;
    else m_mode = Mode::Idle;
}

std::vector<std::string> Engine::list() const {
    std::vector<std::string> names;
    std::error_code ec;
    for (fs::directory_iterator it(m_dir, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().extension() == ".nbm") names.push_back(it->path().stem().string());
    std::sort(names.begin(), names.end());
    return names;
}

void Engine::onInput(std::uint32_t frame, int button, bool player1, bool down) {
    if (m_mode != Mode::Recording || button < 1 || button > 3 || m_macro.events.size() >= nbm::kMaxEvents) return;
    m_frame = frame;
    m_macro.events.push_back({frame, static_cast<std::uint8_t>(button), static_cast<std::uint8_t>(player1 ? 1 : 2), down});
}

// Restart or checkpoint respawn: drop everything after the respawn point.
void Engine::onReset(std::uint32_t frame) {
    m_frame = frame;
    auto& ev = m_macro.events;
    auto first = std::find_if(ev.begin(), ev.end(), [&](auto const& e) { return e.frame >= frame; });
    if (m_mode == Mode::Playing) {
        m_index = static_cast<std::size_t>(first - ev.begin());
    } else if (m_mode == Mode::Recording) {
        ev.erase(first, ev.end());
        bool held[2][4] = {};
        for (auto const& e : ev) held[e.player - 1][e.button] = e.down;
        for (int p = 0; p < 2; p++)
            for (int b = 1; b <= 3; b++)
                if (held[p][b]) ev.push_back({frame, static_cast<std::uint8_t>(b), static_cast<std::uint8_t>(p + 1), false});
    }
}

bool Engine::next(std::uint32_t frame, nbm::Event& out) {
    if (m_mode != Mode::Playing) return false;
    m_frame = frame;
    if (m_index >= m_macro.events.size() || m_macro.events[m_index].frame > frame) return false;
    out = m_macro.events[m_index++];
    return true;
}

}
