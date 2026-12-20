#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

namespace irq {

enum class EngineId : int {
    LZ77 = 0,
    FloatPun = 1,
    Subleq = 2,
    Hilbert = 3,
    ThueMorse = 4,
    CA1D = 5,
    CacheBeat = 6,
    TCP = 7,
    GCBeat = 8,
    BWT = 9,
    BusSurf = 10,
    Count = 11
};

enum class CrossMode : int {
    Mod = 0,
    Ring = 1,
    Xor = 2
};

struct KnobSpec {
    const char* label;
    float minVal;
    float maxVal;
    float step;
    float defaultVal;
    const char* unitFmt; // format string style tag
};

struct PresetSpec {
    const char* name;
    int modeIdx; // 0..3
    std::array<float, 6> params; // native values p1..p6
};

struct EngineMeta {
    EngineId id;
    const char* key;
    const char* name;
    const char* shortName;
    const char* desc;
    std::array<const char*, 4> modeLabels;
    std::array<KnobSpec, 6> knobs;
    std::array<PresetSpec, 3> presets;

    float denormalize(int knobIdx, float norm01) const {
        const auto& k = knobs[static_cast<size_t>(std::clamp(knobIdx, 0, 5))];
        const float n = std::clamp(norm01, 0.0f, 1.0f);
        const float raw = k.minVal + n * (k.maxVal - k.minVal);
        if (k.step > 0.0f) {
            const float stepped = std::round((raw - k.minVal) / k.step) * k.step + k.minVal;
            return std::clamp(stepped, k.minVal, k.maxVal);
        }
        return std::clamp(raw, k.minVal, k.maxVal);
    }

    float normalize(int knobIdx, float nativeVal) const {
        const auto& k = knobs[static_cast<size_t>(std::clamp(knobIdx, 0, 5))];
        const float span = k.maxVal - k.minVal;
        if (span <= 0.0f) return 0.0f;
        return std::clamp((nativeVal - k.minVal) / span, 0.0f, 1.0f);
    }

    std::string formatKnob(int knobIdx, float nativeVal) const {
        const auto& k = knobs[static_cast<size_t>(std::clamp(knobIdx, 0, 5))];
        char buf[48];
        const int iv = static_cast<int>(std::lround(nativeVal));
        const std::string fmt(k.unitFmt);
        if (fmt == "Hz")          std::snprintf(buf, sizeof(buf), "%d Hz", iv);
        else if (fmt == "%")      std::snprintf(buf, sizeof(buf), "%d%%", iv);
        else if (fmt == "oct")    std::snprintf(buf, sizeof(buf), "%d oct", iv);
        else if (fmt == "ops")    std::snprintf(buf, sizeof(buf), "%d ops", iv);
        else if (fmt == "prog")   std::snprintf(buf, sizeof(buf), "Prog #%d", iv);
        else if (fmt == "bit")    std::snprintf(buf, sizeof(buf), "%d-bit", iv);
        else if (fmt == "free%")  { if (iv == 0) std::snprintf(buf, sizeof(buf), "Free"); else std::snprintf(buf, sizeof(buf), "%d%%", iv); }
        else if (fmt == "order")  std::snprintf(buf, sizeof(buf), "Order %d", iv);
        else if (fmt == "x")      std::snprintf(buf, sizeof(buf), "x%d", iv);
        else if (fmt == "rule")   std::snprintf(buf, sizeof(buf), "Rule %d", iv);
        else if (fmt == "R")      std::snprintf(buf, sizeof(buf), "R%d", iv);
        else if (fmt == "rol")    std::snprintf(buf, sizeof(buf), "ROL %d", iv);
        else if (fmt == "+B")     std::snprintf(buf, sizeof(buf), "+%d B", iv);
        else if (fmt == "way")    std::snprintf(buf, sizeof(buf), "%d-way", iv);
        else if (fmt == "lines")  std::snprintf(buf, sizeof(buf), "%d lines", iv);
        else if (fmt == "pkt")    std::snprintf(buf, sizeof(buf), "%d pkt", iv);
        else if (fmt == "beta")   std::snprintf(buf, sizeof(buf), "x%.2f", nativeVal / 100.0f);
        else if (fmt == "flows")  std::snprintf(buf, sizeof(buf), "%d flows", iv);
        else if (fmt == "slots")  std::snprintf(buf, sizeof(buf), "%d slots", iv);
        else if (fmt == "+")      std::snprintf(buf, sizeof(buf), "+%d", iv);
        else if (fmt == "B")      std::snprintf(buf, sizeof(buf), "%d B", iv);
        else                      std::snprintf(buf, sizeof(buf), "%d", iv);
        return std::string(buf);
    }
};

inline const std::array<EngineMeta, 11>& getAllEngineMeta() {
    static const std::array<EngineMeta, 11> kEngines = {{
        // 1. LZ77 + PNG Paeth
        {
            EngineId::LZ77, "lz77", "LZ77 + PNG Paeth", "LZ77",
            "Self-overlapping .zip backreferences as Karplus-Strong delay lines + PNG scanline predictors",
            { "PNG Paeth", "PNG Sub", "PNG Up", "Raw LZ77" },
            {{
                { "Pitch / Dist", 45, 520, 1, 130, "Hz" },
                { "Copy Len",     10, 100, 1,  78, "%"  },
                { "RLE Gate",      0, 100, 1,  28, "%"  },
                { "Filter Damp",   5,  98, 1,  42, "%"  },
                { "Literal Seed",  0, 100, 1,  55, "%"  },
                { "Mutate XOR",    0, 100, 1,  18, "%"  }
            }},
            {{
                { "Plucked Zip Harp",   0, { 146, 86, 24, 35, 62, 12 } },
                { "RLE Acid Pipe",      1, {  98, 68, 64, 58, 75, 34 } },
                { "Paeth Chaos String", 0, { 220, 94, 15, 74, 48, 52 } }
            }}
        },
        // 2. IEEE-754 FloatPun
        {
            EngineId::FloatPun, "floatpun", "IEEE-754 FloatPun", "FloatPun",
            "Integer bit-punning directly on a 32-bit float's [Sign | Exp8 | Mantissa23] layout",
            { "Quake Magic", "Exp/Man Split", "Mantissa XOR", "Bit-Shift FM" },
            {{
                { "Mantissa Pitch", 40, 600, 1, 110, "Hz"  },
                { "Exp Span",        1,  10, 1,   4, "oct" },
                { "Magic Offset",    0, 100, 1,  48, "%"   },
                { "XOR Grit",        0, 100, 1,  32, "%"   },
                { "Sign Flip",       0, 100, 1,  50, "%"   },
                { "Fold Drive",     10, 100, 1,  55, "%"   }
            }},
            {{
                { "0x5F3759DF Acid",    0, { 110, 4, 52, 26, 55, 60 } },
                { "Exponent Staircase", 1, { 165, 7, 30, 18, 80, 45 } },
                { "Mantissa Bell Fold", 2, { 220, 3, 75, 72, 35, 70 } }
            }}
        },
        // 3. SUBLEQ 256B VM
        {
            EngineId::Subleq, "subleq", "SUBLEQ 256B VM", "SUBLEQ",
            "Self-modifying One-Instruction CPU sharing a single 256-cell RAM bus for code & audio",
            { "Bus Write", "PC Phase", "Dual L/R", "XOR Accum" },
            {{
                { "Clock Ops",   1,  32, 1,  8, "ops"   },
                { "Self-Mod %",  0, 100, 1, 45, "%"     },
                { "RAM Seed",    1,  16, 1,  3, "prog"  },
                { "Branch Warp", 0, 100, 1, 30, "%"     },
                { "Bus Mask",    1,   8, 1,  8, "bit"   },
                { "Beat Reseed", 0, 100, 1, 40, "free%" }
            }},
            {{
                { "IBNIZ Bus Pulse",    2, {  8, 40,  3, 25, 8, 50 } },
                { "Self-Modifying Arp", 0, { 14, 72,  7, 48, 6, 65 } },
                { "PC Glitch Counter",  3, {  5, 88, 11, 70, 7, 35 } }
            }}
        },
        // 4. Hilbert Stereo Curve
        {
            EngineId::Hilbert, "hilbert", "Hilbert Stereo Curve", "Hilbert",
            "Stepping 2D fractal space-filling curves at audio rate routed straight to Stereo (L, R)",
            { "Hilbert 2D", "Z-Order", "Gray-Hilbert", "Dual Order" },
            {{
                { "Curve Pitch",   35, 480, 1, 110, "Hz"    },
                { "Fractal Order",  2,   7, 1,   4, "order" },
                { "Bit Stride",     1,  16, 1,   1, "x"     },
                { "XOR Warp",       0, 100, 1,  15, "%"     },
                { "Stereo Twist",   0, 100, 1,  20, "%"     },
                { "Smooth",         0,  92, 1,  25, "%"     }
            }},
            {{
                { "Pure Hilbert Quad",  0, { 110, 4, 1,  0,  0, 35 } },
                { "Z-Order Stereo Arp", 1, { 146, 5, 3, 28, 45, 20 } },
                { "Gray-Folded Space",  2, {  82, 6, 5, 48, 72, 15 } }
            }}
        },
        // 5. Thue-Morse Rewriter
        {
            EngineId::ThueMorse, "thuemorse", "Thue-Morse Rewriter", "Thue-Morse",
            "Non-repeating substitution sequences (0->01, 1->10) driving sample-level phase inversions",
            { "Thue-Morse", "Rudin-Shapiro", "Fibonacci", "Dragon Fold" },
            {{
                { "Carrier Pitch", 45, 600, 1, 130, "Hz"  },
                { "Seq Ratio",      1,  32, 1,   4, "x"   },
                { "Invert Depth",   0, 100, 1,  78, "%"   },
                { "Sub-Oct Mix",    0, 100, 1,  35, "%"   },
                { "Bit Slice",      1,   8, 1,   7, "bit" },
                { "Phrase Shift",   0, 100, 1,  25, "%"   }
            }},
            {{
                { "Singular Shimmer",    0, { 146, 4, 82, 40, 8, 20 } },
                { "Rudin Metallic Bell", 1, { 220, 7, 90, 20, 6, 45 } },
                { "Dragon Sub-Pulse",    3, {  82, 3, 70, 65, 5, 50 } }
            }}
        },
        // 6. 1D Cellular Automata
        {
            EngineId::CA1D, "ca1d", "1D Cellular Automata", "1D CA",
            "Reading Wolfram Rule 0-255 cellular automata rows directly as raw 8/16-bit PCM",
            { "8-Bit Ring", "16-Bit Stereo", "Rule XOR", "Beat Inject" },
            {{
                { "Rule (0-255)",  0,  255,  1,  110, "rule" },
                { "CA Clock",    120, 8000, 20, 1800, "Hz"   },
                { "Rule 2 (XOR)",  0,  255,  1,   90, "R"    },
                { "Bit Inject",    0,  100,  1,   22, "%"    },
                { "Bit Shift",     0,    7,  1,    0, "rol"  },
                { "Smooth",        0,   88,  1,   18, "%"    }
            }},
            {{
                { "Rule 110 Gliders",   1, { 110, 1900,  90, 18, 0, 20 } },
                { "Rule 90 Sierpinski", 0, {  90, 2600, 150, 10, 1, 12 } },
                { "Rule 30 + 73 Grit",  2, {  30, 3400,  73, 35, 2, 15 } }
            }}
        },
        // 7. CacheBeat L1/L2
        {
            EngineId::CacheBeat, "cachebeat", "CacheBeat L1/L2", "CacheBeat",
            "Set-associative CPU cache conflict misses & LRU eviction avalanches at audio rate",
            { "LRU Policy", "FIFO", "Random", "Direct-Map" },
            {{
                { "Mem Stride",    1, 128, 1, 17, "+B"    },
                { "Associativity", 1,   8, 1,  4, "way"   },
                { "Working Set",   8, 256, 4, 64, "lines" },
                { "Miss Penalty", 10, 100, 1, 65, "%"     },
                { "Stride LFO",    0, 100, 1, 30, "%"     },
                { "Tag Bit Mix",   0, 100, 1, 50, "%"     }
            }},
            {{
                { "Power-of-2 Thrash",  0, { 16, 4, 96, 75, 25, 55 } },
                { "Coprime Comb Glide", 1, { 23, 2, 48, 55, 45, 65 } },
                { "Direct-Map Glitch",  3, { 31, 1, 80, 85, 60, 40 } }
            }}
        },
        // 8. TCP Congestion Synth
        {
            EngineId::TCP, "tcp", "TCP Congestion Synth", "TCP AIMD",
            "4 competing TCP congestion windows sharing one bottleneck router queue (global sync chords)",
            { "TCP Reno", "TCP CUBIC", "RED Drop", "Jitter Net" },
            {{
                { "Base RTT (Hz)", 45, 440, 1, 110, "Hz"    },
                { "Flow Chord",     0, 100, 1,  38, "%"     },
                { "Queue Cap",     15, 100, 1,  52, "pkt"   },
                { "Drop Beta",     20,  85, 1,  50, "beta"  },
                { "Packet Jitter",  0, 100, 1,  15, "%"     },
                { "Active Flows",   1,   4, 1,   4, "flows" }
            }},
            {{
                { "Global Sync Saw Chord", 0, { 110, 42, 55, 50,  8, 4 } },
                { "CUBIC Detuned Pad",     1, { 146, 66, 74, 68, 18, 4 } },
                { "RED Packet Storm",      2, {  82, 28, 32, 38, 55, 3 } }
            }}
        },
        // 9. GC Heap Beat
        {
            EngineId::GCBeat, "gcbeat", "GC Heap Beat", "GC-Beat",
            "Allocating cyclic objects in a 256-slot heap & tapping stop-the-world GC compaction pauses",
            { "Mark-Sweep", "Copying GC", "Generational", "Ref-Count" },
            {{
                { "Alloc Pitch",  40, 440, 1, 125, "Hz"    },
                { "Obj Lifetime", 10,  95, 1,  52, "%"     },
                { "GC Thresh",    25,  96, 1,  78, "%"     },
                { "Obj Size",      1,  16, 1,   4, "slots" },
                { "Sweep Tone",    0, 100, 1,  60, "%"     },
                { "Heap Churn",    0, 100, 1,  30, "%"     }
            }},
            {{
                { "Stop-The-World Pulse",  0, { 120, 50, 75, 5, 70, 25 } },
                { "Compact Defrag Groove", 1, { 160, 68, 82, 3, 82, 40 } },
                { "Generational Glitch",   2, {  92, 38, 62, 8, 55, 65 } }
            }}
        },
        // 10. BWT + MTF (bzip2)
        {
            EngineId::BWT, "bwt", "BWT + MTF (bzip2)", "BWT/MTF",
            "Block-sorting Burrows-Wheeler Transform & Move-To-Front coding on a live 64-byte wavetable",
            { "Partial iBWT", "MTF Direct", "BWT XOR", "Feedback BWT" },
            {{
                { "Scan Pitch",   45, 520, 1, 130, "Hz" },
                { "iBWT Unwind",   0, 100, 1,  45, "%"  },
                { "Source Grit",   0, 100, 1,  35, "%"  },
                { "MTF Bias",      0, 100, 1,  20, "%"  },
                { "Block Mutate",  0, 100, 1,  30, "%"  },
                { "Stereo Skew",   0,  32, 1,   8, "+"  }
            }},
            {{
                { "Half-Unwound Granular", 0, { 130, 48, 32, 18, 25,  9 } },
                { "MTF Spike Organ",       1, { 185, 12, 55, 45, 38, 14 } },
                { "Feedback BWT Choir",    3, {  98, 65, 24, 15, 50, 16 } }
            }}
        },
        // 11. Memory-Bus Surfer
        {
            EngineId::BusSurf, "bussurf", "Memory-Bus Surfer", "Bus-Surf",
            "Bytebeat pointer expressions scrubbing structured ROMs (fonts, PNGs, opcodes) or any loaded file",
            { "Font ROM", "PNG ROM", "Opcode ROM", "User File" },
            {{
                { "Ptr Pitch",    40, 520, 1, 120, "Hz"  },
                { "Window Size",  16, 512, 8, 128, "B"   },
                { "ROM Offset",    0, 100, 1,  12, "%"   },
                { "XOR Jump",      0, 100, 1,  28, "%"   },
                { "Byte Stride",   1,  16, 1,   1, "x"   },
                { "Bit-Slice",     1,   8, 1,   8, "bit" }
            }},
            {{
                { "ASCII Font Table Arp", 0, { 125, 128, 15, 24, 1, 8 } },
                { "PNG Header Crunch",    1, {  98,  64,  0, 42, 3, 7 } },
                { "6502 Opcode Lead",     2, { 185,  96, 32, 58, 2, 6 } }
            }}
        }
    }};
    return kEngines;
}

inline const EngineMeta& getEngineMeta(EngineId id) {
    const int idx = std::clamp(static_cast<int>(id), 0, 10);
    return getAllEngineMeta()[static_cast<size_t>(idx)];
}

} // namespace irq
