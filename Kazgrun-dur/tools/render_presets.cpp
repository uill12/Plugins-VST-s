// Renders every factory preset with a phrase that suits its category, writes one
// WAV per preset plus a tour file, and prints level, brightness, low-end share
// and envelope figures so the families can be compared.
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "../plugin/PluginProcessor.h"

namespace {
struct Note { int note; double on, off; };

bool probe = false;   // same two notes for every preset, for timbre comparison

std::vector<Note> phraseFor(const juce::String& fam, bool arp) {
    std::vector<Note> v;
    if (!probe && !arp && fam == "Filament-bounce") {
        const int n[] = { 60, 67, 64, 72, 62, 69, 65, 74, 67, 72 };
        for (int i = 0; i < 10; ++i) v.push_back({ n[i], i * 0.3, i * 0.3 + 0.12 });
        return v;
    }
    if (probe) { v.push_back({ 48, 0.0, 1.6 }); v.push_back({ 67, 2.0, 3.6 }); return v; }
    if (fam == "Bass") { const int n[] = { 36, 36, 43, 41, 39, 36 }; for (int i = 0; i < 6; ++i) v.push_back({ n[i], i * 0.5, i * 0.5 + 0.42 }); }
    else if (fam == "Lead") { const int n[] = { 72, 74, 76, 79, 76, 74 }; for (int i = 0; i < 6; ++i) v.push_back({ n[i], i * 0.45, i * 0.45 + (i == 5 ? 1.0 : 0.47) }); }
    else if (fam == "Pluck" || fam == "Acoustic" || fam == "Bell") {
        const int n[] = { 60, 64, 67, 72, 67, 64 }; for (int i = 0; i < 6; ++i) v.push_back({ n[i], i * 0.35, i * 0.35 + 0.3 });
        v.push_back({ 48, 2.2, 3.2 }); v.push_back({ 60, 2.2, 3.2 });
    } else for (int n : { 48, 55, 60, 64 }) v.push_back({ n, 0.0, 3.0 });
    return v;
}
}

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI gui;
    probe = argc > 2 && juce::String(argv[2]) == "probe";
    const int only = argc > 3 ? juce::String(argv[3]).getIntValue() : -1;
    const juce::File outDir(argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile(argv[1]) : juce::File::getCurrentWorkingDirectory());
    outDir.createDirectory();
    if (argc > 2 && juce::String(argv[2]) == "usertest") {
        // user presets: save, overwrite by name, refuse a duplicate sound, reload, delete
        KazgrunProcessor proc;
        const int nf = (int)KazgrunProcessor::presets().size();
        auto snapshot = [&] { std::vector<float> v; for (auto* p : proc.getParameters()) v.push_back(p->getValue()); return v; };
        proc.loadPreset(5);
        const auto ref = snapshot();
        auto r1 = proc.saveUserPreset("Test Sound", "Bass");
        auto r2 = proc.saveUserPreset("Test Sound", "Bass");
        auto r3 = proc.saveUserPreset("Copy Of It", "Lead");
        proc.loadPreset(40);
        auto r4 = proc.saveUserPreset("Other Sound", "Bell");
        auto r5 = proc.saveUserPreset("Deep Sub", "Bass");
        std::printf("save: [%s] overwrite: [%s] duplicate: [%s] second: [%s] factory name: [%s] users: %d\n", r1.toRawUTF8(), r2.toRawUTF8(), r3.toRawUTF8(),
                    r4.toRawUTF8(), r5.toRawUTF8(), (int)proc.userPresets.size());
        int idx = -1; for (int i = nf; i < proc.numPresets(); ++i) if (proc.presetInfo(i).name == "Test Sound") idx = i;
        proc.loadPreset(idx);
        const auto back = snapshot(); int diff = 0; for (size_t i = 0; i < ref.size(); ++i) if (std::abs(ref[i] - back[i]) > 1e-6f) ++diff;
        std::printf("reload Test Sound: %d parameters differ; current %s, class %d\n", diff, proc.presetInfo(proc.currentPreset).name.toRawUTF8(), proc.presetInfo(idx).behaviour);
        juce::MemoryBlock mb; proc.getStateInformation(mb);
        KazgrunProcessor other; other.setStateInformation(mb.getData(), (int)mb.getSize());
        std::printf("project state restores preset: %s\n", other.presetInfo(other.currentPreset).name.toRawUTF8());
        proc.deleteUserPreset(idx);
        std::printf("after delete: %d user presets\n", (int)proc.userPresets.size());
        return 0;
    }
    const double sr = 48000.0; const int block = 256; const double len = 5.0;
    const int total = (int)(sr * len);
    juce::AudioBuffer<float> tour(2, total * (int)KazgrunProcessor::presets().size());
    std::printf("%-3s %-15s %-10s %7s %7s %7s %8s %6s %7s %7s\n", "#", "preset", "family", "peak", "rmsdB", "loudDB", "centroid", "low%", "atk_ms", "tail");
    for (size_t p = 0; p < KazgrunProcessor::presets().size(); ++p) {
        if (only >= 0 && (int)p != only) continue;
        KazgrunProcessor proc;
        proc.setPlayConfigDetails(0, 2, sr, block);
        proc.prepareToPlay(sr, block);
        proc.loadPreset((int)p);
        const auto& pr = KazgrunProcessor::presets()[p];
        bool arp = false; for (auto& kv : pr.values) if (juce::String(kv.first) == "arp_on" && kv.second > 0.5f) arp = true;
        const auto notes = phraseFor(pr.family, arp);
        juce::AudioBuffer<float> out(2, total), buf(2, block);
        for (int pos = 0; pos < total; pos += block) {
            juce::MidiBuffer midi;
            const int n = std::min(block, total - pos);
            for (auto& nt : notes) {
                const int on = (int)(nt.on * sr), off = (int)(nt.off * sr);
                if (on >= pos && on < pos + n) midi.addEvent(juce::MidiMessage::noteOn(1, nt.note, 0.85f), on - pos);
                if (off >= pos && off < pos + n) midi.addEvent(juce::MidiMessage::noteOff(1, nt.note), off - pos);
            }
            buf.setSize(2, n, false, false, true); buf.clear();
            proc.processBlock(buf, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom(c, pos, buf, c, 0, n);
        }
        // figures
        float peak = out.getMagnitude(0, total);
        double sum = 0; for (int c = 0; c < 2; ++c) for (int i = 0; i < total; ++i) sum += (double)out.getSample(c, i) * out.getSample(c, i);
        const double rms = std::sqrt(sum / (2.0 * total));
        // loudness: 90th percentile of 400 ms windows (100 ms hop), so plucks and pads compare fairly
        std::vector<double> mom;
        for (int i = 0; i + (int)(0.4 * sr) <= total; i += (int)(0.1 * sr)) {
            double e = 0; for (int k = i; k < i + (int)(0.4 * sr); ++k) for (int c = 0; c < 2; ++c) e += (double)out.getSample(c, k) * out.getSample(c, k);
            mom.push_back(10 * std::log10(e / (0.8 * sr) + 1e-12));
        }
        std::sort(mom.begin(), mom.end());
        const double loud = mom.empty() ? -120.0 : mom[(size_t)(0.9 * (mom.size() - 1))];
        juce::dsp::FFT fft(12); const int N = 4096;
        std::vector<float> win((size_t)N * 2);
        double num = 0, den = 0, low = 0;
        for (int start = 0; start + N <= (int)(sr * 3.5); start += N) {
            std::fill(win.begin(), win.end(), 0.f);
            for (int i = 0; i < N; ++i) win[(size_t)i] = 0.5f * (out.getSample(0, start + i) + out.getSample(1, start + i)) * (0.5f - 0.5f * std::cos(juce::MathConstants<float>::twoPi * i / N));
            fft.performFrequencyOnlyForwardTransform(win.data());
            for (int k = 1; k < N / 2; ++k) { const double f = k * sr / N, m = (double)win[(size_t)k] * win[(size_t)k]; num += f * m; den += m; if (f < 250) low += m; }
        }
        const int hop = (int)(sr * 0.01); float envMax = 0; int atk = -1; std::vector<float> env;
        for (int i = 0; i + hop <= total; i += hop) { float e = out.getRMSLevel(0, i, hop); env.push_back(e); envMax = std::max(envMax, e); }
        for (size_t i = 0; i < env.size(); ++i) if (env[i] >= 0.9f * envMax) { atk = (int)i * 10; break; }
        const float tail = env[(size_t)(4.2 * 100)] / std::max(1e-6f, envMax);
        std::printf("%-3d %-15s %-10s %7.3f %7.1f %7.1f %8.0f %6.1f %7d %7.3f\n", (int)p, pr.name, pr.family, peak, 20 * std::log10(rms + 1e-9), loud,
                    den > 0 ? num / den : 0.0, den > 0 ? 100 * low / den : 0.0, atk, tail);
        for (int c = 0; c < 2; ++c) tour.copyFrom(c, (int)p * total, out, c, 0, total);
        const auto file = outDir.getChildFile(juce::String(p + 1).paddedLeft('0', 2) + "-" + juce::String(pr.family).toLowerCase() + "-" + juce::String(pr.name).replace(" ", "-") + ".wav");
        file.deleteFile();
        if (auto os = std::unique_ptr<juce::OutputStream>(file.createOutputStream()))
            if (auto w = std::unique_ptr<juce::AudioFormatWriter>(juce::WavAudioFormat().createWriterFor(os.get(), sr, 2, 16, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer(out, 0, total); }
    }
    if (probe || only >= 0) return 0;
    const auto tf = outDir.getChildFile("00-preset-tour.wav"); tf.deleteFile();
    if (auto os = std::unique_ptr<juce::OutputStream>(tf.createOutputStream()))
        if (auto w = std::unique_ptr<juce::AudioFormatWriter>(juce::WavAudioFormat().createWriterFor(os.get(), sr, 2, 16, {}, 0))) { os.release(); w->writeFromAudioSampleBuffer(tour, 0, tour.getNumSamples()); }
    return 0;
}
