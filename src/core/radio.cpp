// SPDX-License-Identifier: GPL-3.0-or-later
#include "radio.h"

#include <cstdio>
#include <cstring>

#include "songcore/effect_codes.h"
#include "songcore/project_io.h"
#include "songcore/project_ops.h"

namespace radio {

using songcore::Instrument;
using songcore::InstrumentType;
using songcore::PhraseStep;
using songcore::Project;

void (*audio_section_hook)(bool) = nullptr;

namespace {

constexpr int SLOT_PHRASES = TRACKS * BARS;   // 64 per song row, 128 in all
constexpr int SLOT_CHAINS  = TRACKS;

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

PhraseStep to_step(const Cell& c) {
    PhraseStep s;
    if (c.note == NOTE_OFF) s.note = songcore::Note::OFF();
    else if (c.note >= 0) s.note = songcore::note_from_midi(c.note);
    s.instrument = c.inst;
    s.volume = c.vol;
    for (int i = 0; i < 2; ++i) {
        s.fx[static_cast<size_t>(i)].type = fx_code(c.fx[i]);
        s.fx[static_cast<size_t>(i)].value = c.fx[i] ? c.val[i] : 0;
    }
    return s;
}

void set_va(Instrument& ins, const char* param, int value) {
    const int e = songcore::va_engine_index(ins.instrumentType);
    if (e < 0) return;
    const synth::va::Engine& engine = synth::va::engine(e);
    for (int i = 0; i < engine.paramCount; ++i)
        if (std::strcmp(engine.params[i].name, param) == 0) songcore::va_set(ins, engine, i, value);
}

void drum(Instrument& ins, const char* model, int timbre, int color, int hold, int decay, int volume) {
    ins.instrumentType = InstrumentType::MACRO;
    songcore::macro_model_from_name(model, ins.macroModel);
    ins.macroTimbre = timbre;
    ins.macroColor = color;
    ins.volume = volume;
    songcore::ModSlot& m = ins.modSlots[0];
    m.type = songcore::ModType::AHD;
    m.dest = songcore::ModDest::VOLUME;
    m.hold = hold;
    m.decay = decay;
    m.curve = 2;
}

}  // namespace

Radio::Radio(uint64_t seed, std::string saveDir)
    : engine_(std::make_unique<AudioEngine>()),
      composer_(seed),
      saveDir_(std::move(saveDir)),
      queue_(std::make_unique<std::array<AgentSection, QUEUE_DEPTH>>()),
      history_(std::make_unique<std::array<Unit, SAVE_UNITS>>()) {
    host_ = std::make_unique<songcore::SongcoreHost>(engine_.get(), RATE);
    slots_[0] = std::make_unique<Unit>();
    slots_[1] = std::make_unique<Unit>();
    snapshot_ = std::make_unique<Composer>(composer_);
    setup_project();
    compose_into(0);
    enter_slot(0);
    host_->play_song(0);
}

Radio::~Radio() { host_->stop(); }

void Radio::setup_project() {
    Project p = songcore::make_default_project();
    songcore::new_project(p);
    p.name = "TRANCE RADIO";
    p.tempo = 138;
    p.masterVolume = 0xC0;
    p.reverb.algo = 2;
    p.delay.sync = true;
    p.delay.time = 10;
    p.delay.reverbSend = 0x20;

    auto& in = p.instruments;
    for (int i = 0; i < INSTRUMENTS; ++i) in[static_cast<size_t>(i)].id = i;
    drum(in[I_KICK], "KICK", 128, 80, 24, 40, 0xE0);
    drum(in[I_CLAP], "SNAR", 128, 160, 8, 34, 0x88);
    in[I_CLAP].reverbSend = 0x40;
    drum(in[I_HAT], "CYMB", 192, 192, 0, 24, 0x58);
    drum(in[I_OPENHAT], "CYMB", 192, 192, 8, 52, 0x50);
    drum(in[I_RISER], "NOIS", 128, 128, 16, 60, 0x50);
    in[I_RISER].reverbSend = 0x60;

    in[I_BASS].instrumentType = InstrumentType::MONO;
    set_va(in[I_BASS], "CUTOFF", 68);
    set_va(in[I_BASS], "RESO", 56);
    set_va(in[I_BASS], "ENV", 88);
    set_va(in[I_BASS], "DECAY", 72);
    in[I_BASS].volume = 0xA0;

    in[I_ACID].instrumentType = InstrumentType::ACID;
    in[I_ACID].volume = 0x90;
    in[I_ACID].delaySend = 0x40;
    in[I_ACID].reverbSend = 0x18;

    in[I_PAD].instrumentType = InstrumentType::POLY;
    set_va(in[I_PAD], "SWITCH", 0x14);
    set_va(in[I_PAD], "PWM", 160);
    set_va(in[I_PAD], "SUB", 64);
    set_va(in[I_PAD], "CUTOFF", 136);
    set_va(in[I_PAD], "ENV", 152);
    set_va(in[I_PAD], "ATK", 72);
    set_va(in[I_PAD], "SUS", 208);
    set_va(in[I_PAD], "REL", 44);
    in[I_PAD].volume = 0x60;
    in[I_PAD].reverbSend = 0x60;

    in[I_LEAD].instrumentType = InstrumentType::POLY;
    set_va(in[I_LEAD], "SWITCH", 0x12);
    set_va(in[I_LEAD], "CUTOFF", 0x90);
    set_va(in[I_LEAD], "RESO", 0x40);
    set_va(in[I_LEAD], "ENV", 0xB0);
    set_va(in[I_LEAD], "DEC", 0x34);
    set_va(in[I_LEAD], "SUS", 0x40);
    set_va(in[I_LEAD], "REL", 0x24);
    in[I_LEAD].volume = 0x70;
    in[I_LEAD].delaySend = 0x50;

    in[I_STAB].instrumentType = InstrumentType::HOOVER;
    in[I_STAB].volume = 0x60;
    in[I_STAB].delaySend = 0x40;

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
    for (int t = 0; t < TRACKS; ++t)
        for (int bar = 0; bar < BARS; ++bar) {
            songcore::Phrase& phrase = p.phrases[static_cast<size_t>(slot * SLOT_PHRASES + t * BARS + bar)];
            for (int s = 0; s < STEPS; ++s) {
                const Cell& c = u.cells[t][bar][s];
                if (c.note < NOTE_OFF || c.inst >= INSTRUMENTS || c.vol > 0x7F) ++invalidCells_;
                phrase.steps[static_cast<size_t>(s)] = to_step(c);
            }
        }
    if (u.bpm < MIN_BPM || u.bpm > MAX_BPM) ++invalidCells_;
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
                pad.fx[0] = FXN_CHORD;
                pad.val[0] = static_cast<uint8_t>(a.chordType[i] * 16);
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
    Project& p = host_->edit_project();
    p.tempo = u.bpm;
    engine_->setTempo(u.bpm);
    p.delayWet = u.patch.delayWet;
    p.delay.feedback = u.patch.delayFeedback;
    p.reverbWet = u.patch.reverbWet;
    p.reverb.decay = u.patch.reverbDecay;
    host_->push_globals();
    Instrument& acid = p.instruments[I_ACID];
    set_va(acid, "CUTOFF", u.patch.acidCutoff);
    set_va(acid, "RESO", u.patch.acidReso);
    set_va(acid, "ENVMOD", u.patch.acidEnv);
    set_va(acid, "DECAY", u.patch.acidDecay);
    set_va(acid, "DIST", u.patch.acidDist);
    host_->push_instrument(I_ACID, false);
    set_va(p.instruments[I_LEAD], "CUTOFF", u.patch.leadCutoff);
    host_->push_instrument(I_LEAD, false);
}

void Radio::enter_slot(int slot) {
    current_ = slot;
    bar_ = step_ = 0;
    const Unit& u = *slots_[slot];
    apply_patch(u);
    (*history_)[static_cast<size_t>(unitsStarted_ % SAVE_UNITS)] = u;
    ++unitsStarted_;
    if (skipApplied_) skipRequested_ = false;
    compose_into(1 - slot);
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

bool Radio::save(int bars, const std::string& name, int& savedBars, std::string& error) {
    const uint64_t have = unitsStarted_ < SAVE_UNITS ? unitsStarted_ : SAVE_UNITS;
    int units = (bars + BARS - 1) / BARS;
    if (static_cast<uint64_t>(units) > have) units = static_cast<int>(have);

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
                        for (int s = 0; s < STEPS; ++s) p.phrases[id].steps[static_cast<size_t>(s)] = to_step(u.cells[t][bar][s]);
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
