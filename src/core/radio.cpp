// SPDX-License-Identifier: GPL-3.0-or-later
#include "radio.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include "songcore/effect_codes.h"
#include "songcore/project_io.h"
#include "songcore/project_ops.h"
#include "songcore/timing.h"

namespace radio {

using songcore::Instrument;
using songcore::InstrumentType;
using songcore::PhraseStep;
using songcore::Project;

void (*audio_section_hook)(bool) = nullptr;
uint32_t solo_mask = ~0u;

namespace {

constexpr int SLOT_PHRASES = TRACKS * BARS;   // 64 per song row, 128 in all
constexpr int SLOT_CHAINS  = TRACKS;

// EQ presets: one per instrument (its number), and one each for what enters the reverb and the delay.
constexpr int EQ_REVERB = 120, EQ_DELAY = 121;
constexpr int EQ_FLAT_Q = 0x80, EQ_NO_GAIN = 120;   // cuts: Q 0.7; a bell: Q 1; 120 = 0 dB
static_assert(BANKS * INSTRUMENTS <= EQ_REVERB, "an EQ preset per instrument");

int eq_freq(int hz) { return static_cast<int>(std::lround(255.0 * std::log(hz / 20.0) / std::log(1000.0))); }

// Low cut, bell, high cut into preset `slot`. -1 when all three are off, which bypasses the EQ.
int set_eq(Project& p, int slot, int lowCut, int bellHz, int bellDb, int highCut) {
    std::vector<songcore::EqBand>& bands = p.eqPresets[static_cast<size_t>(slot)].bands;
    bands.assign(3, songcore::EqBand{});
    if (lowCut) bands[0] = {EQ_LOW_CUT, eq_freq(lowCut), EQ_NO_GAIN, EQ_FLAT_Q};
    if (bellHz) bands[1] = {EQ_BELL, eq_freq(bellHz), EQ_NO_GAIN + 10 * bellDb, EQ_FLAT_Q};
    if (highCut) bands[2] = {EQ_HIGH_CUT, eq_freq(highCut), EQ_NO_GAIN, EQ_FLAT_Q};
    return lowCut || bellHz || highCut ? slot : -1;
}

int fx_code(int f) {
    switch (f) {
        case FXN_CHORD: return songcore::FX_CHD;
        case FXN_LPF: return songcore::FX_LPF;
        case FXN_HPF: return songcore::FX_HPF;
        case FXN_REVERB: return songcore::FX_RSEND;
        case FXN_DELAY: return songcore::FX_DSEND;
        default: return songcore::FX_NONE;
    }
}

PhraseStep to_step(const Cell& c, int bank) {
    PhraseStep s;
    if (c.note == NOTE_OFF) s.note = songcore::Note::OFF();
    else if (c.note >= 0) s.note = songcore::note_from_midi(c.note);
    s.instrument = bank * INSTRUMENTS + c.inst;
    s.volume = c.vol;
    for (int i = 0; i < 2; ++i) {
        s.fx[static_cast<size_t>(i)].type = fx_code(c.fx[i]);
        s.fx[static_cast<size_t>(i)].value = c.fx[i] ? c.val[i] : 0;
    }
    // A muted note is a note-off: velocity 0 still sounds.
    if (c.note >= 0 && !(solo_mask >> c.inst & 1)) {
        s.note = songcore::Note::OFF();
        s.fx = {};
    }
    return s;
}

int va_param(const synth::va::Engine& engine, const std::string& name) {
    for (int i = 0; i < engine.paramCount; ++i)
        if (name == engine.params[i].name) return i;
    return -1;
}

void set_va(Instrument& ins, const std::string& param, int value) {
    const int e = songcore::va_engine_index(ins.instrumentType);
    if (e < 0) return;
    const synth::va::Engine& engine = synth::va::engine(e);
    const int i = va_param(engine, param);
    if (i >= 0) songcore::va_set(ins, engine, i, value);
}

InstrumentType instrument_type(int synthType) {
    switch (synthType) {
        case S_ACID: return InstrumentType::ACID;
        case S_MONO: return InstrumentType::MONO;
        case S_POLY: return InstrumentType::POLY;
        case S_HOOVER: return InstrumentType::HOOVER;
        case S_MACRO: return InstrumentType::MACRO;
        case S_SAMPLE: return InstrumentType::SAMPLER;
        default: return InstrumentType::FM;
    }
}

void set_fm_op(songcore::FmOperator& op, const FmOp& d) {
    op.out = static_cast<uint8_t>(songcore::fm_dx7_out(d.level));
    op.freq = static_cast<int32_t>(std::lround(std::log2(d.ratio100 / 100.0) * (1 << 24)));
    for (int i = 0; i < 4; ++i) {
        op.rate[i] = static_cast<uint8_t>(d.rate[static_cast<size_t>(i)]);
        op.level[i] = static_cast<uint8_t>(d.env[static_cast<size_t>(i)]);
    }
}

// The note the composer writes for a drum or noise instrument.
int hit_note(int inst) {
    switch (inst) {
        case I_KICK: return KICK_NOTE;
        case I_CLAP: return CLAP_NOTE;
        case I_HAT:
        case I_OPENHAT: return HAT_NOTE;
        default: return NOISE_NOTE;
    }
}

// The volume envelope of a drum: attack none, then hold and decay.
void set_envelope(Instrument& ins, const InstDef& d) {
    songcore::ModSlot& m = ins.modSlots[0];
    m.type = songcore::ModType::AHD;
    m.dest = songcore::ModDest::VOLUME;
    m.hold = d.hold;
    m.decay = d.decay;
    m.curve = 2;
}

Instrument make_instrument(int id, const InstDef& d) {
    Instrument ins(id);
    ins.instrumentType = instrument_type(d.type);
    ins.volume = d.volume;
    ins.pan = d.pan;
    ins.reverbSend = d.reverb;
    ins.delaySend = d.delay;
    ins.fxSends[0] = d.chorus;   // the first optional bus holds the chorus
    if (d.type == S_MACRO) {
        songcore::macro_model_from_name(d.model, ins.macroModel);
        ins.macroTimbre = d.timbre;
        ins.macroColor = d.color;
        set_envelope(ins, d);
    } else if (d.type == S_SAMPLE) {
        ins.root = songcore::note_from_midi(hit_note(id % INSTRUMENTS) - d.tune);
        if (d.envelope) set_envelope(ins, d);
    } else if (d.type == S_FM) {
        // Two operators: the modulator, then the carrier, which the core runs last.
        ins.fm.mode = "2OP";
        ins.fm.patch = songcore::fm_init_patch(2);
        ins.fm.patch.feedback = static_cast<uint8_t>(d.feedback);
        set_fm_op(ins.fm.patch.op[songcore::FM_OPS - 2], d.mod);
        set_fm_op(ins.fm.patch.op[songcore::FM_OPS - 1], d.car);
    }
    for (const auto& [name, value] : d.params) set_va(ins, name, value);
    return ins;
}

}  // namespace

bool check_profiles(std::string& error) {
    for (const Profile& p : profiles()) {
        const auto bad = [&](int inst, const std::string& why) {
            error = p.name + ": inst " + inst_name(inst) + ": " + why;
            return false;
        };
        for (int i = 0; i < INSTRUMENTS; ++i) {
            const InstDef& d = p.inst[static_cast<size_t>(i)];
            int model = 0;
            if (d.type == S_MACRO && !songcore::macro_model_from_name(d.model, model)) return bad(i, "no MACRO model " + d.model);
            if (d.type == S_SAMPLE && !has_sample(d.sample)) return bad(i, "no sample " + d.sample);
            const int e = songcore::va_engine_index(instrument_type(d.type));
            for (const auto& [name, value] : d.params) {
                if (e < 0) return bad(i, "this type has no parameter " + name);
                const synth::va::Engine& engine = synth::va::engine(e);
                const int at = va_param(engine, name);
                if (at < 0) return bad(i, "no parameter " + name);
                if (!synth::va::takes(static_cast<uint8_t>(value), engine.params[at].top)) return bad(i, "bad value for " + name);
            }
        }
        for (const VaryDef& v : p.vary) {
            const int e = songcore::va_engine_index(instrument_type(p.inst[static_cast<size_t>(v.inst)].type));
            const int at = e < 0 ? -1 : va_param(synth::va::engine(e), v.param);
            if (at < 0) return bad(v.inst, "cannot vary " + v.param);
            // Every value between the limits must be one the parameter takes.
            const int top = synth::va::engine(e).params[at].top;
            if ((top & 15) != 15 || v.hi > top) return bad(v.inst, "cannot vary " + v.param + " over this range");
        }
    }
    return true;
}

int64_t station_start(uint64_t seed, int profile) {
    Rng r(seed ^ (0xD1B54A32D192ED03ULL * static_cast<uint64_t>(profile + 1)));
    return static_cast<int64_t>(r.between(10 * 60, 70 * 60)) * RATE;
}

Radio::Radio(uint64_t seed, std::string saveDir, int profile, int64_t from)
    : engine_(std::make_unique<AudioEngine>()),
      composer_(seed, profile),
      saveDir_(std::move(saveDir)),
      queue_(std::make_unique<std::array<AgentSection, QUEUE_DEPTH>>()),
      history_(std::make_unique<std::array<Unit, SAVE_UNITS>>()) {
    host_ = std::make_unique<songcore::SongcoreHost>(engine_.get(), RATE);
    slots_[0] = std::make_unique<Unit>();
    slots_[1] = std::make_unique<Unit>();
    snapshot_ = std::make_unique<Composer>(composer_);
    controls_.profile = profile;
    setup_project();
    compose_into(0);
    // The units before `from`: composed as if they had played, never heard.
    int slot = 0;
    const auto step_frames = [&] { return songcore::frames_per_step(slots_[slot]->bpm, RATE); };
    int64_t left = from > 0 ? from : 0;
    while (left >= BARS * STEPS * step_frames()) {
        left -= BARS * STEPS * step_frames();
        remember(slot);
        slot = 1 - slot;
        compose_into(slot);
    }
    const int steps = static_cast<int>(left / step_frames());
    enter_slot(slot);
    bar_ = steps / STEPS;
    step_ = steps % STEPS;
    host_->play_song(slot, steps);
}

Radio::~Radio() { host_->stop(); }

void Radio::setup_project() {
    Project p = songcore::make_default_project();
    songcore::new_project(p);
    p.name = "TRANCE RADIO";
    p.tempo = 138;
    p.masterVolume = 0xC0;
    p.delay.sync = true;
    // The first optional bus: a chorus. Each profile sets its level and mode, each instrument its send.
    p.fxSlots[songcore::BUS_EXTRA_FIRST].type = songcore::BUS_CHORUS;

    for (int t = 0; t < TRACKS; ++t) {
        for (int slot = 0; slot < 2; ++slot) {
            const int chain = slot * SLOT_CHAINS + t;
            songcore::Chain& c = p.chains[static_cast<size_t>(chain)];
            for (int bar = 0; bar < BARS; ++bar)
                c.phraseRefs[static_cast<size_t>(bar)] = slot * SLOT_PHRASES + t * BARS + bar;
        }
        p.tracks[static_cast<size_t>(t)].chainRefs = {t, SLOT_CHAINS + t};
    }
    host_->edit_project() = std::move(p);
    host_->push_params();
}

void Radio::write_slot(int slot, const Unit& u) {
    Project& p = host_->edit_project();
    const int bank = slotBank_[slot];
    for (int t = 0; t < TRACKS; ++t)
        for (int bar = 0; bar < BARS; ++bar) {
            songcore::Phrase& phrase = p.phrases[static_cast<size_t>(slot * SLOT_PHRASES + t * BARS + bar)];
            for (int s = 0; s < STEPS; ++s) {
                const Cell& c = u.cells[t][bar][s];
                if (c.note < NOTE_OFF || c.inst >= INSTRUMENTS || c.vol > 0x7F) ++invalidCells_;
                phrase.steps[static_cast<size_t>(s)] = to_step(c, bank);
            }
        }
    if (u.bpm < MIN_BPM || u.bpm > MAX_BPM) ++invalidCells_;
}

void Radio::load_bank(int bank, int profile) {
    const Profile& def = profiles()[static_cast<size_t>(profile)];
    Project& p = host_->edit_project();
    for (int i = 0; i < INSTRUMENTS; ++i) {
        const int id = bank * INSTRUMENTS + i;
        const InstDef& d = def.inst[static_cast<size_t>(i)];
        p.instruments[static_cast<size_t>(id)] = make_instrument(id, d);
        if (d.type == S_SAMPLE) load_sample(id, d.sample);
        p.instruments[static_cast<size_t>(id)].eqSlot = set_eq(p, id, d.lowCut, d.bellHz, d.bellDb, d.highCut);
        host_->push_instrument(id, false);
    }
    host_->push_globals();   // the EQ bands, before the first note
    bankProfile_[bank] = profile;
}

// The path kept in the song is the factory sound's, relative: a saved .ptp finds it in TranceTracker.
void Radio::load_sample(int id, const std::string& name) {
    std::string error;
    const std::string relative = "Samples/Factory/" + name;
    const std::string& folder = sample_folder(error);
    if (!error.empty() || !host_->load_sample(id, folder + "/" + relative)) {
        std::fprintf(stderr, "cannot load the sample %s: %s\n", name.c_str(), error.c_str());
        ++invalidCells_;
        return;
    }
    host_->edit_project().instruments[static_cast<size_t>(id)].sampleFilePath = relative;
}

void Radio::compose_into(int slot) {
    // Remember everything that composing changes, so a command can redo it.
    *snapshot_ = composer_;
    agentLeftBefore_ = agentLeft_;
    queueHeadBefore_ = queueHead_;

    Unit& u = *slots_[slot];
    // A skip ends the section that plays. When the waiting unit would begin a new one anyway,
    // there is nothing to do.
    skipApplied_ = skipRequested_;
    if (skipRequested_) {
        if (agentLeft_ > 0) {
            agentLeft_ = 0;
            queueHead_ = (queueHead_ + 1) % QUEUE_DEPTH;
            --queueCount_;
        } else if (composer_.state().unitInSection > 0) {
            composer_.skip_section();
        }
    }
    if (agentLeft_ == 0 && queueCount_ > 0) agentLeft_ = (*queue_)[static_cast<size_t>(queueHead_)].repeat;

    if (agentLeft_ > 0) {
        const AgentSection& a = (*queue_)[static_cast<size_t>(queueHead_)];
        composer_.compose(u, controls_, /*advanceForm=*/false, a.style);
        if (a.hasChords) {
            for (int i = 0; i < 4; ++i) {
                u.chordRoot[i] = static_cast<uint8_t>((a.chordRoot[i] + 12 - u.key) % 12);
                u.chordType[i] = a.chordType[i];
                Cell& pad = u.cells[T_PAD][i * 2][0];
                pad.note = static_cast<int8_t>(52 + (a.chordRoot[i] + 8) % 12);
                pad.inst = I_PAD;
                pad.vol = 0x58;
                if (profiles()[static_cast<size_t>(u.profile)].parts[P_PAD].chord) {
                    pad.fx[0] = FXN_CHORD;
                    pad.val[0] = static_cast<uint8_t>(a.chordType[i] * 16);
                }
            }
        }
        for (int t = 0; t < TRACKS; ++t)
            if (a.given[t]) std::memcpy(u.cells[t], a.cells[t], sizeof(u.cells[t]));
        u.fromAgent = true;
        std::memcpy(u.name, a.name, sizeof(u.name));
        if (--agentLeft_ == 0) {
            queueHead_ = (queueHead_ + 1) % QUEUE_DEPTH;
            --queueCount_;
        }
    } else {
        composer_.compose(u, controls_);
    }
    // The bank that plays serves the same profile; another profile goes into the next one.
    int bank = slotBank_[current_];
    if (bankProfile_[bank] >= 0 && bankProfile_[bank] != u.profile) bank = (bank + 1) % BANKS;
    if (bankProfile_[bank] != u.profile) load_bank(bank, u.profile);
    slotBank_[slot] = bank;
    write_slot(slot, u);
}

// Composes the waiting slot again after a command. False when it is too close to be rewritten: the
// command then shows one unit later.
bool Radio::recompose_next() {
    const int left = BARS * STEPS - (bar_ * STEPS + step_);
    if (left < 16) return false;   // under one bar: the sequencer may already be reading it
    composer_ = *snapshot_;
    agentLeft_ = agentLeftBefore_;
    // Sections queued since the last compose stay; only the consumed head comes back.
    const int consumed = (queueHead_ - queueHeadBefore_ + QUEUE_DEPTH) % QUEUE_DEPTH;
    queueCount_ += consumed;
    queueHead_ = queueHeadBefore_;
    compose_into(1 - current_);
    return true;
}

void Radio::apply_patch(const Unit& u) {
    const Profile& def = profiles()[static_cast<size_t>(u.profile)];
    const EffectsDef& fx = def.fx;
    Project& p = host_->edit_project();
    p.tempo = u.bpm;
    engine_->setTempo(u.bpm);
    p.delayWet = u.patch.delayWet;
    p.delay.time = fx.delayTime;
    p.delay.feedback = u.patch.delayFeedback;
    p.delay.tone = fx.delayTone;
    p.delay.pong = fx.delayPong;
    p.delay.reverbSend = fx.delayReverb;
    p.reverbWet = u.patch.reverbWet;
    p.reverb.algo = fx.reverbAlgo;
    p.reverb.size = fx.reverbSize;
    p.reverb.decay = u.patch.reverbDecay;
    p.reverb.damp = fx.reverbDamp;
    p.reverb.pre = (fx.reverbPre * 255 + 75) / 150;
    p.reverbInputEq = set_eq(p, EQ_REVERB, fx.reverbLowCut, 0, 0, fx.reverbHighCut);
    p.delayInputEq = set_eq(p, EQ_DELAY, fx.delayLowCut, 0, 0, fx.delayHighCut);
    p.limiterPreGain = def.limiter;
    songcore::BusSlot& chorus = p.fxSlots[songcore::BUS_EXTRA_FIRST];
    chorus.wet = fx.chorusWet;
    chorus.fx[0] = fx.chorusMode;
    host_->push_globals();
    // The slot that now plays says which bank holds its instruments.
    const int bank = slotBank_[current_];
    for (size_t i = 0; i < def.vary.size(); ++i) {
        const int id = bank * INSTRUMENTS + def.vary[i].inst;
        set_va(p.instruments[static_cast<size_t>(id)], def.vary[i].param, u.patch.vary[i]);
        host_->push_instrument(id, false);
    }
}

void Radio::enter_slot(int slot) {
    current_ = slot;
    bar_ = step_ = 0;
    const Unit& u = *slots_[slot];
    apply_patch(u);
    remember(slot);
    if (skipApplied_) skipRequested_ = false;
    compose_into(1 - slot);
}

// The history that save() writes.
void Radio::remember(int slot) {
    (*history_)[static_cast<size_t>(unitsStarted_ % SAVE_UNITS)] = *slots_[slot];
    historyBank_[static_cast<size_t>(unitsStarted_ % SAVE_UNITS)] = static_cast<uint8_t>(slotBank_[slot]);
    ++unitsStarted_;
}

void Radio::update_position() {
    // ⚠️ playheads() also prunes the sequencer's position log; without this call it grows for ever.
    const songcore::PlaybackPosition pos = host_->playheads(0);
    if (pos.songRow < 0) return;
    if (pos.songRow != current_) enter_slot(pos.songRow);
    if (pos.chainRow >= 0) bar_ = pos.chainRow;
    if (pos.phraseStep >= 0) step_ = pos.phraseStep;
}

void Radio::render(float* out, int frames) {
    for (int done = 0; done + BLOCK <= frames; done += BLOCK) {
        if (poll_ == 0) {
            host_->poll();
            update_position();
        }
        poll_ = (poll_ + 1) % 4;
        if (audio_section_hook) audio_section_hook(true);
        engine_->processLiveBlock(out + done * 2, BLOCK, 2, static_cast<float>(RATE));
        if (audio_section_hook) audio_section_hook(false);
        frames_ += BLOCK;
    }
}

int Radio::step() { return host_->playheads(0).phraseStep; }
int Radio::bpm() const { return slots_[current_]->bpm; }

// The song row is the slot. It is taken from the playhead: current_ follows up to 4 blocks late.
bool Radio::hit() {
    const songcore::PlaybackPosition pos = host_->playheads(0);
    if (pos.songRow < 0 || pos.songRow > 1 || pos.chainRow < 0 || pos.chainRow >= BARS || pos.phraseStep < 0) return false;
    const Unit& u = *slots_[pos.songRow];
    for (int t = 0; t < TRACKS; ++t)
        if (cymbal_hit(u.cells[t][pos.chainRow][pos.phraseStep])) return true;
    return false;
}

bool Radio::save(int bars, const std::string& name, int& savedBars, std::string& error) {
    const uint64_t have = unitsStarted_ < SAVE_UNITS ? unitsStarted_ : SAVE_UNITS;
    int units = (bars + BARS - 1) / BARS;
    if (static_cast<uint64_t>(units) > have) units = static_cast<int>(have);
    // One file has one set of instruments: only the newest units that share a bank and a profile.
    const auto at = [&](int back) { return static_cast<size_t>((unitsStarted_ - 1 - static_cast<uint64_t>(back)) % SAVE_UNITS); };
    const int bank = historyBank_[at(0)];
    int same = 1;
    while (same < units && historyBank_[at(same)] == bank && (*history_)[at(same)].profile == (*history_)[at(0)].profile) ++same;
    units = same < units ? same : units;

    // Equal bars share a phrase. Fewer units when the 256 phrases do not hold them.
    for (; units > 0; --units) {
        Project p = host_->project();
        p.name = name;
        for (int i = 0; i < songcore::POOL_PHRASES; ++i) p.phrases[static_cast<size_t>(i)] = songcore::Phrase(i);
        for (int i = 0; i < songcore::POOL_CHAINS; ++i) p.chains[static_cast<size_t>(i)] = songcore::Chain(i);
        for (auto& t : p.tracks) t.chainRefs.clear();

        std::vector<std::array<uint8_t, STEPS * sizeof(Cell)>> seen;
        int chains = 0;
        bool full = false;
        for (int t = 0; t < TRACKS && !full; ++t) {
            int chainRow = songcore::CHAIN_ROWS;
            for (int i = 0; i < units && !full; ++i) {
                const Unit& u = (*history_)[static_cast<size_t>((unitsStarted_ - units + i) % SAVE_UNITS)];
                for (int bar = 0; bar < BARS && !full; ++bar) {
                    std::array<uint8_t, STEPS * sizeof(Cell)> key{};
                    std::memcpy(key.data(), u.cells[t][bar], key.size());
                    size_t id = 0;
                    while (id < seen.size() && seen[id] != key) ++id;
                    if (id == seen.size()) {
                        if (id >= songcore::POOL_PHRASES) { full = true; break; }
                        seen.push_back(key);
                        for (int s = 0; s < STEPS; ++s) p.phrases[id].steps[static_cast<size_t>(s)] = to_step(u.cells[t][bar][s], bank);
                    }
                    if (chainRow == songcore::CHAIN_ROWS) {
                        p.tracks[static_cast<size_t>(t)].chainRefs.push_back(chains++);
                        chainRow = 0;
                    }
                    p.chains[static_cast<size_t>(chains - 1)].phraseRefs[static_cast<size_t>(chainRow++)] = static_cast<int>(id);
                }
            }
        }
        if (full) continue;

        const std::string bytes = songcore::serialize_project(p);
        const std::string path = saveDir_ + "/" + name + ".ptp";
        const std::string tmp = path + ".tmp";
        std::FILE* f = std::fopen(tmp.c_str(), "wb");
        if (!f) { error = "cannot write to the save directory"; return false; }
        const bool ok = std::fwrite(bytes.data(), 1, bytes.size(), f) == bytes.size();
        if (std::fclose(f) != 0 || !ok || std::rename(tmp.c_str(), path.c_str()) != 0) {
            std::remove(tmp.c_str());
            error = "writing the file failed";
            return false;
        }
        savedBars = units * BARS;
        return true;
    }
    error = "nothing to save yet";
    return false;
}

}  // namespace radio
