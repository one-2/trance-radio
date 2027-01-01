// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// The generator wired to the tracker: two song rows of 8 bars each loop for ever, and the one that is
// not playing is rewritten. One thread: render() does the control work between audio blocks, and
// only AudioEngine::processLiveBlock is "the audio thread's" code.
#include <array>
#include <cstdint>
#include <memory>
#include <string>

#include "../gen/composer.h"
#include "songcore/host.h"

namespace radio {

constexpr int RATE         = 48000;
constexpr int BLOCK        = 256;
constexpr int SAVE_UNITS   = 32;    // history kept for save: 256 bars
constexpr int QUEUE_DEPTH  = 8;
constexpr int MAX_REPEAT   = 8;
// Instrument banks. A change of profile loads the new instruments into a bank that is not playing, so
// the old notes end with their own sounds.
constexpr int BANKS        = 3;

// A section that an agent wrote. Tracks without `given` come from the generator.
struct AgentSection {
    char    name[32] = {};
    int     style = DROP;      // the generator's section type for the other tracks
    int     repeat = 1;
    bool    given[TRACKS] = {};
    bool    hasChords = false;
    uint8_t chordRoot[4] = {};   // absolute pitch class
    uint8_t chordType[4] = {};
    Cell    cells[TRACKS][BARS][STEPS];
};

// The folder that holds the embedded samples as Samples/Factory/…, written at the first call.
const std::string& sample_folder(std::string& error);
bool has_sample(const std::string& name);   // "Kicks/bd_haus.flac"

// Checks what the profile reader cannot: engine parameter, model and sample names. `error` says what is wrong.
bool check_profiles(std::string& error);

// Set by the program that hosts the radio: true while the engine's audio code runs.
extern void (*audio_section_hook)(bool inside);

// For measurement (tools/mix_render.cpp): the instruments that sound, one bit per Inst. A note of another
// one is a note-off, so it still ends the note before it. All bits set in every program but that one.
extern uint32_t solo_mask;

// Where a station is in its programme when the listener's program loads: 10 to 70 minutes in, in frames.
// The apps add the time since the load, so each station plays on while another one is heard.
int64_t station_start(uint64_t seed, int profile);

class Radio {
  public:
    // `from` starts the programme that many frames in. The generator runs to there without audio, so
    // the start is on a 16th step and the reverb, the delay and a held note are missing at first.
    Radio(uint64_t seed, std::string saveDir, int profile = 0, int64_t from = 0);
    ~Radio();

    // Interleaved stereo float at RATE. `frames` is a multiple of BLOCK.
    void render(float* out, int frames);

    // One JSON request in, one JSON reply out. Never throws.
    std::string command(const std::string& line);

    std::string state_json();
    std::string profiles_json();
    // For pictures in time with the music; neither changes a sound. step() is the step (0-15) of a
    // 4-beat bar that the audio rendered so far ends in, or -1. bpm() is the tempo of the unit that plays.
    int step();
    int bpm() const;
    // True when a cymbal_hit (src/gen/unit.h) starts on that step in the unit that plays.
    bool hit();
    // For a picture of the tracker (src/web/screen.h): the song that plays, its sequencer and engine.
    songcore::SongcoreHost& host() { return *host_; }
    AudioEngine& engine() { return *engine_; }
    uint64_t units_started() const { return unitsStarted_; }
    uint64_t invalid_cells() const { return invalidCells_; }
    uint64_t repeat_fallbacks() const { return composer_.state().repeatFallbacks; }

  private:
    void setup_project();
    void compose_into(int slot);
    bool recompose_next();
    void write_slot(int slot, const Unit& u);
    void load_bank(int bank, int profile);
    void load_sample(int id, const std::string& name);
    void enter_slot(int slot);
    void remember(int slot);
    void apply_patch(const Unit& u);
    void update_position();
    bool save(int bars, const std::string& name, int& savedBars, std::string& error);

    std::unique_ptr<AudioEngine>            engine_;
    std::unique_ptr<songcore::SongcoreHost> host_;
    Composer composer_;
    Controls controls_;
    std::string saveDir_;

    // The two song rows, and what it took to compose the one that waits (to compose it again).
    std::unique_ptr<Unit> slots_[2];
    int slotBank_[2] = {0, 0};
    int bankProfile_[BANKS] = {-1, -1, -1};
    std::unique_ptr<Composer> snapshot_;
    int  agentLeftBefore_ = 0, queueHeadBefore_ = 0;
    bool skipRequested_ = false;
    bool skipApplied_ = false;   // the waiting slot was composed with the skip

    std::unique_ptr<std::array<AgentSection, QUEUE_DEPTH>> queue_;
    int queueHead_ = 0, queueCount_ = 0;
    int agentLeft_ = 0;   // units still to play of the section at the head

    std::unique_ptr<std::array<Unit, SAVE_UNITS>> history_;
    std::array<uint8_t, SAVE_UNITS> historyBank_{};
    uint64_t unitsStarted_ = 0;
    uint64_t invalidCells_ = 0;
    int current_ = 0;
    int bar_ = 0, step_ = 0;
    int poll_ = 0;
    int64_t frames_ = 0;
};

// Checks an agent's section (the "section" object of queue_section). On failure `error` says why.
bool parse_agent_section(const songcore::json& j, AgentSection& out, std::string& error);

}  // namespace radio
