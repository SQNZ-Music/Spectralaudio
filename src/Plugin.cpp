#include "DistrhoPlugin.hpp"
#include "extra/Mutex.hpp"
#include "Engine.hpp"
START_NAMESPACE_DISTRHO

class KaskadePlugin : public Plugin {
    Engine e; Mutex lock; BankPtr next, cur = defaultBank(); bool pending = false; String preset = "0";
public:
    KaskadePlugin() : Plugin(kParamCount, 0, 2) { e.setRate(getSampleRate()); }
protected:
    const char* getLabel() const override { return "Kaskade"; }
    const char* getDescription() const override { return "Monophoner Wellenspeicher-Synthesizer mit 4-Pol-Kaskadenfilter"; }
    const char* getMaker() const override { return "Kaskade"; }
    const char* getLicense() const override { return "ISC"; }
    uint32_t getVersion() const override { return d_version(1, 3, 1); }

    void initAudioPort(bool input, uint32_t i, AudioPort& p) override {
        if (input) { p.hints = kAudioPortIsSidechain; p.name = "Ext In"; p.symbol = "ext_in"; p.groupId = kPortGroupMono; }
        else { p.groupId = kPortGroupStereo; Plugin::initAudioPort(input, i, p); p.groupId = kPortGroupStereo; }
    }
    void initParameter(uint32_t i, Parameter& q) override {
        const ParamDef& d = kParams[i];
        q.hints = kParameterIsAutomatable;
        if (d.flags & fInt) q.hints |= kParameterIsInteger;
        if (d.flags & fBool) q.hints |= kParameterIsBoolean;
        q.name = d.name; q.symbol = d.symbol; q.unit = d.unit;
        q.ranges.min = d.min; q.ranges.max = d.max; q.ranges.def = d.def;
        int n = 0; while (n < 6 && d.names[n]) ++n;
        if (n) {
            q.enumValues.values = new ParameterEnumerationValue[n];
            for (int k = 0; k < n; ++k) { q.enumValues.values[k].value = float(k); q.enumValues.values[k].label = d.names[k]; }
            q.enumValues.count = uint8_t(n); q.enumValues.restrictedMode = true;
        }
    }
    void initState(uint32_t i, State& s) override {
        s.key = i ? "preset" : "rom"; s.label = i ? "Preset" : "Wellenspeicher"; s.defaultValue = i ? "0" : "";
    }
    float getParameterValue(uint32_t i) const override { return e.p[i]; }
    void setParameterValue(uint32_t i, float v) override { e.p[i] = clampParam(int(i), v); }
    String getState(const char* key) const override {
        if (!std::strcmp(key, "rom")) return cur->custom ? String(bankToHex(*cur).c_str()) : String("factory");
        return preset;
    }
    void setState(const char* key, const char* v) override {
        if (!std::strcmp(key, "preset")) { preset = v; return; }
        if (std::strcmp(key, "rom")) return;
        if (!v || !*v) return;                              // Grundzustand: zuletzt geladene Wellen
        BankPtr b = bankFromHex(v); if (!b) b = factoryBank();
        cur = b;
        const MutexLocker ml(lock); next = b; pending = true;
    }
    void sampleRateChanged(double r) override { e.setRate(r); }
    void activate() override { e.reset(); }

    void run(const float** in, float** out, uint32_t frames, const MidiEvent* ev, uint32_t nev) override {
        if (lock.tryLock()) { if (pending) { e.swapBank(next); pending = false; } lock.unlock(); }
        const TimePosition& t = getTimePosition();
        if (t.bbt.valid) {
            e.bpm = t.bbt.beatsPerMinute; e.playing = t.playing;
            e.ppq = (t.bbt.beat - 1) + t.bbt.tick / std::max(1., t.bbt.ticksPerBeat);
        } else e.playing = false;
        uint32_t pos = 0;
        for (uint32_t i = 0; i < nev; ++i) {
            const uint32_t f = std::min(ev[i].frame, frames);
            if (f > pos) { block(in, out, pos, f - pos); pos = f; }
            if (ev[i].size <= MidiEvent::kDataSize) {
                const int c = e.midi(ev[i].data, int(ev[i].size));
                if (c >= 0) requestParameterValueChange(uint32_t(c), e.p[c]);
            }
        }
        if (pos < frames) block(in, out, pos, frames - pos);
    }
    void block(const float** in, float** out, uint32_t p, uint32_t n) {
        e.process(in && in[0] ? in[0] + p : nullptr, out[0] + p, int(n));
        std::memcpy(out[1] + p, out[0] + p, n * sizeof(float));
        e.ppq += n * e.bpm / 60. / getSampleRate();
    }
    DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KaskadePlugin)
};
Plugin* createPlugin() { return new KaskadePlugin(); }
END_NAMESPACE_DISTRHO
