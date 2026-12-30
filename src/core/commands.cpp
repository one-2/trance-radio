// SPDX-License-Identifier: GPL-3.0-or-later
// The control protocol: one JSON object in, one out. Everything an agent sends is checked here.
#include <algorithm>
#include <cctype>
#include <cstring>
#include <vector>

#include "radio.h"
#include "songcore/project_io.h"

namespace radio {

using songcore::json;

namespace {

constexpr size_t MAX_LINE = 64 * 1024;

std::string dump(const json& j) { return j.dump(-1, ' ', false, json::error_handler_t::replace); }

std::string fail(const std::string& why) { return dump(json{{"ok", false}, {"error", why}}); }

bool get_int(const json& j, int lo, int hi, int& out) {
    if (!j.is_number_integer()) return false;
    const int64_t v = j.get<int64_t>();
    if (v < lo || v > hi) return false;
    out = static_cast<int>(v);
    return true;
}

// "C", "F#", "Bb" … at the start of `s`; advances `i`.
bool pitch_class(const std::string& s, size_t& i, int& pc) {
    static constexpr int BASE[7] = {9, 11, 0, 2, 4, 5, 7};   // A B C D E F G
    if (i >= s.size() || s[i] < 'A' || s[i] > 'G') return false;
    pc = BASE[s[i++] - 'A'];
    if (i < s.size() && s[i] == '#') { pc = (pc + 1) % 12; ++i; }
    else if (i < s.size() && s[i] == 'b') { pc = (pc + 11) % 12; ++i; }
    return true;
}

// "A2", "C#3": MIDI, C4 = 60.
bool note_number(const std::string& s, int& midi) {
    size_t i = 0;
    int pc = 0;
    if (!pitch_class(s, i, pc) || i + 1 != s.size() || s[i] < '0' || s[i] > '8') return false;
    midi = (s[i] - '0' + 1) * 12 + pc;
    return true;
}

const char* chord_suffix(int chd) {
    static const char* const N[] = {"", "m", "sus2", "sus4", "dim", "aug", "maj7", "m7", "7", "6", "m6", "add9", "madd9"};
    return chd >= 0 && chd < 13 ? N[chd] : "";
}

int chord_index(const std::string& q) {
    static const struct { const char* name; int chd; } Q[] = {
        {"maj", 0}, {"min", 1}, {"m", 1}, {"sus2", 2}, {"sus4", 3}, {"dim", 4},
        {"maj7", 6}, {"m7", 7}, {"min7", 7}, {"7", 8}, {"add9", 11}, {"madd9", 12}};
    for (const auto& e : Q)
        if (q == e.name) return e.chd;
    return -1;
}

bool parse_token(const std::string& token, int t, Cell& c, std::string& error) {
    std::string body = token;
    int vol = -1;
    const size_t colon = body.find(':');
    if (colon != std::string::npos) {
        const std::string v = body.substr(colon + 1);
        body.resize(colon);
        if (v.empty() || v.size() > 3 || !std::all_of(v.begin(), v.end(), [](char ch) { return ch >= '0' && ch <= '9'; }) ||
            std::stoi(v) < 1 || std::stoi(v) > 127) {
            error = "velocity must be 1-127 in '" + token + "'";
            return false;
        }
        vol = std::stoi(v);
    }
    if (body == ".") return true;
    static const int DEFAULT_INST[TRACKS] = {I_KICK, I_CLAP, I_HAT, I_BASS, I_ACID, I_PAD, I_LEAD, I_RISER};
    c.inst = static_cast<uint8_t>(DEFAULT_INST[t]);
    c.vol = static_cast<uint8_t>(vol > 0 ? vol : 0x60);
    if (body == "-") { c.note = NOTE_OFF; return true; }

    if (t == T_KICK || t == T_CLAP || t == T_HATS) {
        static constexpr int NOTE[3] = {KICK_NOTE, CLAP_NOTE, HAT_NOTE};
        if (body == "o" && t == T_HATS) c.inst = I_OPENHAT;
        else if (body != "x" && body != "X") { error = "drum steps are . - x X (hats also o), not '" + token + "'"; return false; }
        if (body == "X" && vol < 0) c.vol = 0x7F;
        c.note = static_cast<int8_t>(NOTE[t]);
        return true;
    }
    if (t == T_FX && body == "x") { c.note = 60; return true; }   // noise

    int chord = -1;
    const size_t eq = body.find('=');
    if (eq != std::string::npos) {
        if (t != T_PAD) { error = "only the pad takes chords: '" + token + "'"; return false; }
        chord = chord_index(body.substr(eq + 1));
        if (chord < 0) { error = "unknown chord in '" + token + "'"; return false; }
        body.resize(eq);
    }
    static constexpr int LOW[TRACKS]  = {0, 0, 0, 24, 36, 40, 48, 36};
    static constexpr int HIGH[TRACKS] = {0, 0, 0, 60, 84, 76, 96, 72};
    int midi = 0;
    if (!note_number(body, midi) || midi < LOW[t] || midi > HIGH[t]) {
        error = std::string("bad or out of range note for ") + track_name(t) + ": '" + token + "' (MIDI " +
                std::to_string(LOW[t]) + "-" + std::to_string(HIGH[t]) + ")";
        return false;
    }
    c.note = static_cast<int8_t>(midi);
    if (t == T_FX) c.inst = I_STAB;
    if (chord >= 0) {
        c.fx[0] = FXN_CHORD;
        c.val[0] = static_cast<uint8_t>(chord * 16);
    }
    return true;
}

}  // namespace

bool parse_agent_section(const json& j, AgentSection& out, std::string& error) {
    out = AgentSection{};
    if (!j.is_object()) { error = "section must be an object"; return false; }
    for (auto it = j.begin(); it != j.end(); ++it) {
        const std::string& k = it.key();
        if (k != "name" && k != "style" && k != "repeat" && k != "chords" && k != "tracks") {
            error = "unknown key in section: " + k.substr(0, 40);
            return false;
        }
    }
    std::string name = "agent";
    if (j.contains("name")) {
        if (!j["name"].is_string()) { error = "name must be a string"; return false; }
        name = j["name"].get<std::string>();
        if (name.empty() || name.size() > 31 ||
            !std::all_of(name.begin(), name.end(), [](char ch) { return ch >= ' ' && ch < 127; })) {
            error = "name must be 1-31 printable ASCII characters";
            return false;
        }
    }
    std::memcpy(out.name, name.c_str(), name.size());
    if (j.contains("style")) {
        bool found = false;
        for (int s = 0; s < SECTIONS; ++s)
            if (j["style"].is_string() && j["style"].get<std::string>() == section_name(s)) { out.style = s; found = true; }
        if (!found) { error = "style must be intro, build, drop or breakdown"; return false; }
    }
    if (j.contains("repeat") && !get_int(j["repeat"], 1, MAX_REPEAT, out.repeat)) {
        error = "repeat must be an integer 1-8";
        return false;
    }
    if (j.contains("chords")) {
        const json& ch = j["chords"];
        if (!ch.is_array() || ch.size() != 4) { error = "chords must be 4 strings, one per 2 bars"; return false; }
        for (int i = 0; i < 4; ++i) {
            if (!ch[static_cast<size_t>(i)].is_string()) { error = "chords must be strings"; return false; }
            const std::string s = ch[static_cast<size_t>(i)].get<std::string>();
            size_t at = 0;
            int pc = 0;
            if (!pitch_class(s, at, pc)) { error = "bad chord: " + s.substr(0, 12); return false; }
            const int type = at == s.size() ? 0 : chord_index(s.substr(at));
            if (type < 0) { error = "bad chord: " + s.substr(0, 12); return false; }
            out.chordRoot[i] = static_cast<uint8_t>(pc);
            out.chordType[i] = static_cast<uint8_t>(type);
        }
        out.hasChords = true;
    }
    if (!j.contains("tracks")) return true;
    const json& tracks = j["tracks"];
    if (!tracks.is_object()) { error = "tracks must be an object"; return false; }
    for (auto it = tracks.begin(); it != tracks.end(); ++it) {
        int t = 0;
        while (t < TRACKS && it.key() != track_name(t)) ++t;
        if (t == TRACKS) { error = "unknown track: " + it.key().substr(0, 40); return false; }
        const json& bars = it.value();
        if (!bars.is_array() || bars.size() > BARS) { error = "a track is an array of at most 8 bar strings"; return false; }
        out.given[t] = true;
        if (bars.empty()) {   // silent, and the last note let go
            Cell& c = out.cells[t][0][0];
            c.note = NOTE_OFF;
            continue;
        }
        for (const json& b : bars)
            if (!b.is_string()) { error = "a bar is a string of 16 tokens"; return false; }
        for (int bar = 0; bar < BARS; ++bar) {
            const std::string s = bars[static_cast<size_t>(bar) % bars.size()].get<std::string>();
            std::vector<std::string> tokens;
            std::string token;
            for (size_t i = 0; i <= s.size() && tokens.size() <= STEPS; ++i) {
                if (i == s.size() || s[i] == ' ') {
                    if (!token.empty()) tokens.push_back(token);
                    token.clear();
                } else if (token.size() < 16) {
                    token += s[i];
                } else {
                    error = "token too long";
                    return false;
                }
            }
            if (tokens.size() != STEPS) {
                error = std::string(track_name(t)) + " bar " + std::to_string(bar % static_cast<int>(bars.size()) + 1) +
                        " must have 16 tokens";
                return false;
            }
            for (int step = 0; step < STEPS; ++step)
                if (!parse_token(tokens[static_cast<size_t>(step)], t, out.cells[t][bar][step], error)) return false;
        }
    }
    return true;
}

std::string Radio::state_json() {
    const Unit& u = *slots_[current_];
    const Unit& n = *slots_[1 - current_];
    const auto label = [](const Unit& x) {
        return x.fromAgent ? std::string("agent:") + x.name : std::string(section_name(x.section));
    };
    json chords = json::array();
    for (int i = 0; i < 4; ++i)
        chords.push_back(std::string(key_name(u.key + u.chordRoot[i])) + chord_suffix(u.chordType[i]));
    return dump(json{
        {"ok", true},
        {"profile", profiles()[static_cast<size_t>(u.profile)].name},
        {"next_profile", profiles()[static_cast<size_t>(n.profile)].name},
        {"seed", std::to_string(composer_.state().seed)},
        {"section", label(u)},
        {"next_section", label(n)},
        {"unit_in_section", u.unitInSection + 1},
        {"section_units", u.sectionUnits},
        {"bar", bar_ + 1},
        {"cycle", u.cycle},
        {"bpm", u.bpm},
        {"key", std::string(key_name(u.key)) + " " + mode_name(u.mode)},
        {"chords", chords},
        {"energy", controls_.energy},
        {"density", controls_.density},
        {"overrides", {{"bpm", controls_.bpm != 0}, {"key", controls_.key >= 0}}},
        {"queued_sections", queueCount_},
        {"units_started", unitsStarted_},
        {"seconds", frames_ / RATE},
    });
}

std::string Radio::profiles_json() {
    json list = json::array();
    for (const Profile& p : profiles())
        list.push_back({{"name", p.name}, {"title", p.title}, {"bpm", {p.bpmLo, p.bpmHi}}, {"bpm_set", {p.bpmSetLo, p.bpmSetHi}}});
    return dump(json{{"ok", true},
                     {"playing", profiles()[static_cast<size_t>(slots_[current_]->profile)].name},
                     {"profiles", list}});
}

std::string Radio::command(const std::string& line) {
    if (line.size() > MAX_LINE) return fail("request too long");
    try {
        // Depth is bounded before the parse: the values built from it are destroyed recursively.
        int depth = 0;
        for (char ch : line) {
            if (ch == '[' || ch == '{') ++depth;
            if (ch == ']' || ch == '}') --depth;
            if (depth > 32) return fail("request nested too deeply");
        }
        const json j = json::parse(line, nullptr, false);
        if (j.is_discarded() || !j.is_object() || !j.contains("cmd") || !j["cmd"].is_string())
            return fail("expected a JSON object with a \"cmd\" string");
        const std::string cmd = j["cmd"].get<std::string>();

        if (cmd == "get_state") return state_json();
        if (cmd == "get_profiles") return profiles_json();

        const auto applied = [](bool now) {
            return dump(json{{"ok", true}, {"applies", now ? "next_unit" : "unit_after_next"}});
        };

        if (cmd == "set_profile") {
            if (!j.contains("name") || !j["name"].is_string()) return fail("missing \"name\"");
            const int profile = find_profile(j["name"].get<std::string>());
            if (profile < 0) return fail("unknown profile; get_profiles lists them");
            controls_.profile = profile;
            const Profile& p = profiles()[static_cast<size_t>(profile)];
            // A tempo that was set by hand and that the new style does not allow goes back to automatic.
            if (controls_.bpm && (controls_.bpm < p.bpmSetLo || controls_.bpm > p.bpmSetHi)) controls_.bpm = 0;
            return applied(recompose_next());
        }

        if (cmd == "set") {
            Controls c = controls_;
            for (auto it = j.begin(); it != j.end(); ++it) {
                const std::string& k = it.key();
                const json& v = it.value();
                if (k == "cmd") continue;
                const bool isAuto = v.is_string() && v.get<std::string>() == "auto";
                if (k == "bpm") {
                    const Profile& p = profiles()[static_cast<size_t>(controls_.profile)];
                    if (isAuto) c.bpm = 0;
                    else if (!get_int(v, p.bpmSetLo, p.bpmSetHi, c.bpm))
                        return fail("bpm must be " + std::to_string(p.bpmSetLo) + "-" + std::to_string(p.bpmSetHi) + " or \"auto\"");
                } else if (k == "energy") {
                    if (!get_int(v, 0, 100, c.energy)) return fail("energy must be 0-100");
                } else if (k == "density") {
                    if (!get_int(v, 0, 100, c.density)) return fail("density must be 0-100");
                } else if (k == "key") {
                    if (isAuto) { c.key = -1; c.mode = -1; continue; }
                    const char* why = "key is like \"A\", \"F# phrygian\" or \"auto\"";
                    if (!v.is_string()) return fail(why);
                    const std::string s = v.get<std::string>();
                    size_t at = 0;
                    int pc = 0;
                    if (!pitch_class(s, at, pc)) return fail(why);
                    int mode = MINOR;
                    if (at != s.size()) {
                        if (s[at] != ' ') return fail(why);
                        mode = 0;
                        while (mode < MODES && s.substr(at + 1) != mode_name(mode)) ++mode;
                        if (mode == MODES) return fail("mode is minor, harmonic-minor, phrygian, dorian or major");
                    }
                    c.key = pc;
                    c.mode = mode;
                } else {
                    return fail("unknown setting: " + k.substr(0, 40));
                }
            }
            controls_ = c;
            return applied(recompose_next());
        }

        if (cmd == "skip_section") {
            skipRequested_ = true;
            return applied(recompose_next());
        }

        if (cmd == "queue_section") {
            if (!j.contains("section")) return fail("missing \"section\"");
            // A section that only the waiting unit has used still holds its place: that unit may be
            // composed again.
            const int held = (queueHead_ - queueHeadBefore_ + QUEUE_DEPTH) % QUEUE_DEPTH;
            if (queueCount_ + held >= QUEUE_DEPTH) return fail("the queue is full (8 sections)");
            auto parsed = std::make_unique<AgentSection>();
            std::string error;
            if (!parse_agent_section(j["section"], *parsed, error)) return fail(error);
            (*queue_)[static_cast<size_t>((queueHead_ + queueCount_) % QUEUE_DEPTH)] = *parsed;
            ++queueCount_;
            // Only the first in line changes the waiting unit.
            const bool first = queueCount_ == 1 && agentLeft_ == 0 && !slots_[1 - current_]->fromAgent;
            return applied(first && recompose_next());
        }

        if (cmd == "clear_queue") {
            queueCount_ = 0;
            agentLeft_ = 0;
            queueHeadBefore_ = queueHead_;
            agentLeftBefore_ = 0;
            return applied(recompose_next());
        }

        if (cmd == "save_bars") {
            int bars = 0;
            if (!j.contains("bars") || !get_int(j["bars"], 1, SAVE_UNITS * BARS, bars))
                return fail("bars must be 1-256");
            std::string name = "radio-" + std::to_string(unitsStarted_);
            if (j.contains("name")) {
                if (!j["name"].is_string()) return fail("name must be a string");
                name = j["name"].get<std::string>();
            }
            const bool safe = !name.empty() && name.size() <= 64 && name[0] != '.' &&
                              std::all_of(name.begin(), name.end(), [](char ch) {
                                  return std::isalnum(static_cast<unsigned char>(ch)) || ch == '-' || ch == '_' || ch == '.';
                              });
            if (!safe) return fail("name: letters, digits, - _ . only; no leading dot");
            int saved = 0;
            std::string error;
            if (!save(bars, name, saved, error)) return fail(error);
            return dump(json{{"ok", true}, {"path", saveDir_ + "/" + name + ".ptp"}, {"bars", saved}});
        }
        return fail("unknown cmd");
    } catch (const std::exception& e) {
        return fail(std::string("internal error: ") + e.what());
    }
}

}  // namespace radio
