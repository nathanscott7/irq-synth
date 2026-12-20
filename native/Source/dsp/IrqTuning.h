#pragma once

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

namespace irq {

struct ScaleDef {
    std::string id;
    std::string name;
    std::string group;
    std::vector<double> steps; // cents above root; last element is period (usually 1200.0)
};

inline double ratioToCents(double num, double den = 1.0) {
    return 1200.0 * std::log2(num / den);
}

inline std::vector<double> makeEdoSteps(int n, double periodCents = 1200.0) {
    std::vector<double> s;
    s.reserve(static_cast<size_t>(n));
    for (int i = 1; i <= n; ++i)
        s.push_back((periodCents * static_cast<double>(i)) / static_cast<double>(n));
    return s;
}

inline std::vector<ScaleDef> getBuiltinScales() {
    return {
        { "minor_pent", "Minor Pentatonic (12-TET)", "12-TET",     { 300, 500, 700, 1000, 1200 } },
        { "dorian",     "Dorian Mode (12-TET)",      "12-TET",     { 200, 300, 500, 700, 900, 1000, 1200 } },
        { "hirajoshi",  "Hirajoshi (5-Tone)",        "12-TET",     { 200, 300, 700, 800, 1200 } },
        { "ji5",        "5-Limit Just Intonation",   "Microtonal", { ratioToCents(9, 8), ratioToCents(5, 4), ratioToCents(4, 3), ratioToCents(3, 2), ratioToCents(5, 3), ratioToCents(15, 8), 1200.0 } },
        { "edo19",      "19-EDO (Microtonal)",       "Microtonal", makeEdoSteps(19) },
        { "edo22",      "22-EDO",                    "Microtonal", makeEdoSteps(22) },
        { "edo31",      "31-EDO Meantone",           "Microtonal", makeEdoSteps(31) },
        { "bohlen",     "Bohlen-Pierce (13-ED3)",    "Microtonal", makeEdoSteps(13, ratioToCents(3.0, 1.0)) },
        { "slendro",    "Javanese Slendro (5-Tone)", "Microtonal", { 231, 474, 717, 955, 1200 } },
        { "pelog",      "Balinese Pelog (7-Tone)",   "Microtonal", { 120, 270, 540, 670, 785, 950, 1200 } },
        { "maqam",      "Maqam Rast (Quarter-Tone)", "Microtonal", { 200, 350, 500, 700, 900, 1050, 1200 } }
    };
}

inline double midiToHz(double midiNote) {
    return 440.0 * std::pow(2.0, (midiNote - 69.0) / 12.0);
}

inline double degreeToHz(int degIdx, const ScaleDef& scale, int rootMidi) {
    if (scale.steps.empty()) return midiToHz(rootMidi + degIdx);
    const int n = static_cast<int>(scale.steps.size());
    const double period = scale.steps.back() > 0.0 ? scale.steps.back() : 1200.0;
    const int eq = static_cast<int>(std::floor(static_cast<double>(degIdx) / static_cast<double>(n)));
    const int deg = ((degIdx % n) + n) % n;
    const double cents = static_cast<double>(eq) * period + (deg == 0 ? 0.0 : scale.steps[static_cast<size_t>(deg - 1)]);
    return midiToHz(rootMidi) * std::pow(2.0, cents / 1200.0);
}

inline double quantizeHz(double hz, bool enabled, const ScaleDef& scale, int rootMidi) {
    if (!enabled || scale.steps.empty()) return hz;
    const double baseHz = midiToHz(rootMidi);
    const double period = scale.steps.back() > 0.0 ? scale.steps.back() : 1200.0;
    const double totalCents = 1200.0 * std::log2(std::max(20.0, hz) / baseHz);
    const double eq = std::floor(totalCents / period);
    double rem = std::fmod(totalCents, period);
    if (rem < 0.0) rem += period;

    double best = 0.0;
    double bestDiff = std::abs(rem);
    for (double c : scale.steps) {
        const double d = std::abs(c - rem);
        if (d < bestDiff) {
            bestDiff = d;
            best = c;
        }
    }
    return baseHz * std::pow(2.0, (eq * period + best) / 1200.0);
}

inline std::string hzToNoteName(double hz) {
    static constexpr const char* kNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (hz < 18.0 || !std::isfinite(hz)) return "--";
    const int m = static_cast<int>(std::llround(69.0 + 12.0 * std::log2(hz / 440.0)));
    const int pc = ((m % 12) + 12) % 12;
    const int oct = static_cast<int>(std::floor(static_cast<double>(m) / 12.0)) - 1;
    return std::string(kNames[pc]) + std::to_string(oct);
}

inline bool parseScalaFile(const std::string& text, ScaleDef& outScale, std::string& outError, const std::string& fallbackName = "Imported Scala") {
    std::vector<std::string> lines;
    std::istringstream iss(text);
    std::string raw;
    while (std::getline(iss, raw)) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        const auto start = raw.find_first_not_of(" \t");
        std::string trimmed = (start == std::string::npos) ? "" : raw.substr(start);
        if (!trimmed.empty() && trimmed[0] == '!') continue;
        lines.push_back(trimmed);
    }

    if (lines.size() < 2) {
        outError = "Missing description or note count";
        return false;
    }

    const std::string desc = lines[0].empty() ? fallbackName : lines[0];
    int count = 0;
    try {
        count = std::stoi(lines[1]);
    } catch (...) {
        outError = "Invalid note count";
        return false;
    }

    if (count < 1 || count > 128) {
        outError = "Note count must be 1..128";
        return false;
    }

    std::vector<double> steps;
    steps.reserve(static_cast<size_t>(count));

    for (size_t i = 2; i < lines.size() && static_cast<int>(steps.size()) < count; ++i) {
        if (lines[i].empty()) continue;
        std::istringstream ls(lines[i]);
        std::string tok;
        ls >> tok;
        if (tok.empty()) continue;

        double cents = 0.0;
        try {
            if (tok.find('.') != std::string::npos) {
                cents = std::stod(tok);
            } else if (tok.find('/') != std::string::npos) {
                const auto slash = tok.find('/');
                const double n = std::stod(tok.substr(0, slash));
                const double d = std::stod(tok.substr(slash + 1));
                if (n <= 0.0 || d <= 0.0) {
                    outError = "Non-positive ratio: " + tok;
                    return false;
                }
                cents = ratioToCents(n, d);
            } else {
                const double v = std::stod(tok);
                if (v <= 0.0) {
                    outError = "Non-positive pitch: " + tok;
                    return false;
                }
                cents = ratioToCents(v, 1.0);
            }
        } catch (...) {
            outError = "Bad pitch token: " + tok;
            return false;
        }

        if (!std::isfinite(cents)) {
            outError = "Non-finite pitch token: " + tok;
            return false;
        }
        steps.push_back(cents);
    }

    if (static_cast<int>(steps.size()) < count) {
        outError = "Incomplete pitch list";
        return false;
    }

    outScale.id = "custom_scl";
    outScale.name = desc.substr(0, 42);
    outScale.group = "Imported .scl";
    outScale.steps = std::move(steps);
    return true;
}

} // namespace irq
