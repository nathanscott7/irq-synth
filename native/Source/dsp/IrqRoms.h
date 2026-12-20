#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace irq {

struct StructuredRoms {
    std::array<uint8_t, 2048> font{};
    std::array<uint8_t, 2048> png{};
    std::array<uint8_t, 2048> ops{};

    StructuredRoms() {
        // 1) Synthetic 8x8 ASCII-like Bitmap Font ROM (2048 bytes)
        for (int g = 0; g < 256; ++g) {
            for (int row = 0; row < 8; ++row) {
                const int sym = (row == 0 || row == 7)
                    ? ((g & 3) ? 0x7E : 0x3C)
                    : ((((g * 13 + row * 29) ^ (g >> 1)) & 0x7E) | 0x42);
                font[static_cast<size_t>(g * 8 + row)] = static_cast<uint8_t>(sym & 255);
            }
        }

        // 2) Synthetic PNG Header + IHDR + IDAT + CRC chunks (2048 bytes)
        static constexpr uint8_t kPngSig[16] = {
            137, 80, 78, 71, 13, 10, 26, 10, 0, 0, 0, 13, 73, 72, 68, 82
        };
        static constexpr uint8_t kIdatHdr[8] = { 0, 0, 0, 56, 73, 68, 65, 84 };
        for (int i = 0; i < 2048; ++i) {
            if (i < 16)
                png[static_cast<size_t>(i)] = kPngSig[i];
            else if ((i & 63) < 8)
                png[static_cast<size_t>(i)] = kIdatHdr[i & 7];
            else
                png[static_cast<size_t>(i)] = static_cast<uint8_t>((((i * 7) ^ ((i >> 2) * 31)) + ((i & 15) << 3)) & 255);
        }

        // 3) Virtual 6502 / WASM Opcode Table ROM (2048 bytes)
        static constexpr uint8_t kOpSeq[16] = {
            0xA9, 0x8D, 0x69, 0x4A, 0x29, 0x09, 0x49, 0xE8,
            0xCA, 0xD0, 0x4C, 0x20, 0x60, 0xEA, 0x85, 0xA5
        };
        for (int i = 0; i < 2048; ++i) {
            ops[static_cast<size_t>(i)] = (i % 3 == 0)
                ? kOpSeq[(i * 5 + (i >> 4)) & 15]
                : static_cast<uint8_t>(((i * 17) ^ (i >> 3)) & 255);
        }
    }
};

struct CustomRomBuffer {
    std::vector<uint8_t> bytes;
    std::string name;
};

inline const StructuredRoms& getBuiltinRoms() {
    static const StructuredRoms roms;
    return roms;
}

} // namespace irq
