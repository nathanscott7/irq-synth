#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../dsp/IrqSynthCore.h"
#include "IrqLookAndFeel.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdio>

namespace irq_ui {

class IrqVisualizer : public juce::Component {
public:
    ThemeColors theme = ThemeColors::dark();
    irq::EngineVisSnapshot snap;
    std::array<float, irq::IrqSynthCore::kScopeN> scopeL{};
    std::array<float, irq::IrqSynthCore::kScopeN> scopeR{};
    int scopeIdx = 0;

    void updateData(const irq::EngineVisSnapshot& s,
                    const std::array<float, irq::IrqSynthCore::kScopeN>& sL,
                    const std::array<float, irq::IrqSynthCore::kScopeN>& sR,
                    int sIdx,
                    const ThemeColors& t) {
        snap = s;
        scopeL = sL;
        scopeR = sR;
        scopeIdx = sIdx;
        theme = t;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto bounds = getLocalBounds().toFloat();
        g.setColour(theme.card);
        g.fillRoundedRectangle(bounds, 10.0f);
        g.setColour(theme.border);
        g.drawRoundedRectangle(bounds.reduced(0.5f), 10.0f, 1.0f);

        auto inner = bounds.reduced(6.0f);
        const float splitX = inner.getWidth() * 0.68f;
        auto engArea = inner.removeFromLeft(splitX);
        inner.removeFromLeft(8.0f);
        auto scopeArea = inner;

        // Draw Engine-Specific Visualizer
        {
            juce::Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(engArea.toNearestInt());
            g.setColour(theme.bg);
            g.fillRoundedRectangle(engArea, 7.0f);
            drawEngineVis(g, engArea);
            g.setColour(theme.border);
            g.drawRoundedRectangle(engArea.reduced(0.5f), 7.0f, 1.0f);
        }

        // Draw Stereo Oscilloscope
        {
            juce::Graphics::ScopedSaveState ss(g);
            g.reduceClipRegion(scopeArea.toNearestInt());
            g.setColour(theme.bg);
            g.fillRoundedRectangle(scopeArea, 7.0f);
            drawStereoScope(g, scopeArea);
            g.setColour(theme.border);
            g.drawRoundedRectangle(scopeArea.reduced(0.5f), 7.0f, 1.0f);
        }
    }

private:
    static juce::Font monoFont(float px, bool bold = false) {
        return juce::Font(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), px, bold ? juce::Font::bold : juce::Font::plain));
    }

    void drawStereoScope(juce::Graphics& g, juce::Rectangle<float> r) {
        const float pad = 10.0f;
        const float midY = r.getCentreY();
        g.setColour(theme.border);
        g.drawHorizontalLine(static_cast<int>(midY), r.getX() + pad, r.getRight() - pad);

        g.setFont(monoFont(11.0f, true));
        g.setColour(theme.muted);
        g.drawText("STEREO DAC SCOPE (L / R)", r.getX() + pad, r.getY() + 6.0f, r.getWidth() - pad * 2.0f, 16.0f, juce::Justification::left);

        const float plotW = r.getWidth() - pad * 2.0f;
        const float amp = (r.getHeight() - 36.0f) * 0.42f;
        constexpr int N = irq::IrqSynthCore::kScopeN;

        auto trace = [&](const std::array<float, N>& buf, juce::Colour col) {
            juce::Path p;
            for (int i = 0; i < N; ++i) {
                const float v = buf[static_cast<size_t>((scopeIdx + i) & (N - 1))];
                const float x = r.getX() + pad + (static_cast<float>(i) / static_cast<float>(N - 1)) * plotW;
                const float y = midY - std::clamp(v, -1.0f, 1.0f) * amp;
                if (i == 0) p.startNewSubPath(x, y);
                else p.lineTo(x, y);
            }
            g.setColour(col);
            g.strokePath(p, juce::PathStrokeType(1.8f));
        };

        trace(scopeR, theme.c5.withAlpha(0.75f));
        trace(scopeL, theme.primary);
    }

    void drawEngineVis(juce::Graphics& g, juce::Rectangle<float> r) {
        const float x0 = r.getX(), y0 = r.getY(), w = r.getWidth(), h = r.getHeight();
        g.setFont(monoFont(11.5f, true));

        switch (snap.engineId) {
            case irq::EngineId::LZ77: {
                const float pad = 14.0f, barY = y0 + h * 0.65f, barH = h * 0.23f, barW = w - pad * 2.0f;
                const float cellW = barW / 128.0f;
                for (int i = 0; i < 128; ++i) {
                    const uint8_t b = snap.lzDictTail[static_cast<size_t>(i)];
                    const auto col = b > 170 ? theme.c3 : (b > 96 ? theme.c1 : theme.c2);
                    g.setColour(col.withAlpha(0.25f + (static_cast<float>(b) / 255.0f) * 0.75f));
                    const float bh = (static_cast<float>(b) / 255.0f) * barH;
                    g.fillRect(x0 + pad + static_cast<float>(i) * cellW, barY + (barH - bh), std::max(1.5f, cellW - 0.6f), bh);
                }

                const int distNorm = std::clamp(static_cast<int>(std::lround((static_cast<float>(snap.lzLastDist) / 600.0f) * 128.0f)), 4, 126);
                const float ax2 = x0 + pad + 127.0f * cellW;
                const float ax1 = x0 + pad + static_cast<float>(127 - distNorm) * cellW;
                const float arcH = std::min((barY - y0) - 26.0f, 34.0f + static_cast<float>(distNorm) * 0.9f);

                juce::Path arc;
                arc.startNewSubPath(ax1, barY);
                arc.quadraticTo((ax1 + ax2) * 0.5f, barY - arcH, ax2, barY);
                g.setColour(theme.primary);
                g.strokePath(arc, juce::PathStrokeType(2.2f));
                g.fillEllipse(ax1 - 3.5f, barY - 3.5f, 7.0f, 7.0f);
                g.fillEllipse(ax2 - 3.5f, barY - 3.5f, 7.0f, 7.0f);

                const int estHz = static_cast<int>(std::llround(snap.sampleRate / static_cast<double>(std::max(1, snap.lzLastDist))));
                g.setColour(theme.fg);
                g.drawText("LZ77 Copy: dist = " + juce::String(snap.lzLastDist) + " smp  |  pitch ~ " + juce::String(estHz) + " Hz  |  wPos=" + juce::String(snap.lzWPos),
                           x0 + pad, y0 + 6.0f, w - pad * 2.0f, 18.0f, juce::Justification::left);
                break;
            }

            case irq::EngineId::FloatPun: {
                const float pad = 14.0f;
                const float cellW = (w - pad * 2.0f) / 32.0f;
                const float regY = y0 + h * 0.36f, regH = std::min(54.0f, h * 0.34f);
                const uint32_t bits = snap.fpLastBits;

                char hexBuf[64];
                std::snprintf(hexBuf, sizeof(hexBuf), "0x%08X  ->  float32 = %.4f", bits, snap.fpLastFloat);
                g.setColour(theme.fg);
                g.drawText(hexBuf, x0 + pad, y0 + 7.0f, w - pad * 2.0f, 18.0f, juce::Justification::left);

                for (int b = 31; b >= 0; --b) {
                    const int colIdx = 31 - b;
                    const bool on = ((bits >> b) & 1u) != 0u;
                    const auto c = (b == 31) ? theme.c4 : (b >= 23 ? theme.c3 : theme.c1);
                    const float bx = x0 + pad + static_cast<float>(colIdx) * cellW + 1.0f;
                    g.setColour(on ? c : theme.card);
                    g.fillRect(bx, regY, std::max(2.0f, cellW - 2.0f), regH);
                    g.setColour(theme.border);
                    g.drawRect(bx, regY, std::max(2.0f, cellW - 2.0f), regH, 0.8f);
                }

                g.setColour(theme.c4); g.drawText("S", x0 + pad, regY - 18.0f, 18.0f, 16.0f, juce::Justification::left);
                g.setColour(theme.c3); g.drawText("EXP (" + juce::String((bits >> 23) & 0xFFu) + ")", x0 + pad + cellW * 1.2f, regY - 18.0f, 110.0f, 16.0f, juce::Justification::left);
                g.setColour(theme.c1);
                char manBuf[32];
                std::snprintf(manBuf, sizeof(manBuf), "MANTISSA (0x%06X)", bits & 0x7FFFFFu);
                g.drawText(manBuf, x0 + pad + cellW * 9.5f, regY - 18.0f, 220.0f, 16.0f, juce::Justification::left);
                break;
            }

            case irq::EngineId::Subleq: {
                const float pad = 10.0f, top = 26.0f;
                const float size = std::min(w - pad * 2.0f, h - top - pad);
                const float ox = x0 + (w - size) * 0.5f, oy = y0 + top;
                const float cell = size / 16.0f;

                char hdr[96];
                std::snprintf(hdr, sizeof(hdr), "SUBLEQ PC=0x%02X  |  A=%d  |  B=%d  |  BUS=%d", snap.subPc & 255, snap.subLastA, snap.subLastB, snap.subBusVal);
                g.setColour(theme.fg);
                g.drawText(hdr, x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                for (int i = 0; i < 256; ++i) {
                    const float cx = ox + static_cast<float>(i & 15) * cell;
                    const float cy = oy + static_cast<float>(i >> 4) * cell;
                    const int v = (snap.subRam[static_cast<size_t>(i)] + 128) & 255;
                    if (i == snap.subPc)      g.setColour(theme.primary);
                    else if (i == snap.subLastB) g.setColour(theme.c3);
                    else if (i == snap.subLastA) g.setColour(theme.c2);
                    else g.setColour(theme.c1.withAlpha(0.12f + (static_cast<float>(v) / 255.0f) * 0.72f));
                    g.fillRect(cx + 1.0f, cy + 1.0f, std::max(1.5f, cell - 2.0f), std::max(1.5f, cell - 2.0f));
                }
                break;
            }

            case irq::EngineId::Hilbert: {
                const float pad = 12.0f, top = 24.0f;
                const float size = std::min(w - pad * 2.0f, h - top - pad);
                const float ox = x0 + (w - size) * 0.5f, oy = y0 + top;

                const int ord = std::clamp(static_cast<int>(std::lround(snap.params[1])), 2, 7);
                g.setColour(theme.fg);
                g.drawText("Hilbert X->L  Y->R  |  Order " + juce::String(ord) + " (" + juce::String(1 << (ord * 2)) + " pts)",
                           x0 + pad, y0 + 5.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                g.setColour(theme.border);
                g.drawRect(ox, oy, size, size, 1.0f);

                if (snap.hilbCount > 1) {
                    for (int i = 1; i < snap.hilbCount; ++i) {
                        const float alpha = 0.15f + (static_cast<float>(i) / static_cast<float>(snap.hilbCount)) * 0.85f;
                        g.setColour(((i & 1) == 0 ? theme.c1 : theme.c2).withAlpha(alpha));
                        g.drawLine(
                            ox + snap.hilbX[static_cast<size_t>(i - 1)] * size,
                            oy + snap.hilbY[static_cast<size_t>(i - 1)] * size,
                            ox + snap.hilbX[static_cast<size_t>(i)] * size,
                            oy + snap.hilbY[static_cast<size_t>(i)] * size, 1.8f);
                    }
                    const int last = snap.hilbCount - 1;
                    g.setColour(theme.primary);
                    g.fillEllipse(ox + snap.hilbX[static_cast<size_t>(last)] * size - 4.0f,
                                  oy + snap.hilbY[static_cast<size_t>(last)] * size - 4.0f, 8.0f, 8.0f);
                }
                break;
            }

            case irq::EngineId::ThueMorse: {
                const float pad = 14.0f, top = 28.0f;
                const float rowH = (h - top - 16.0f) / 4.0f;
                const float plotW = w - pad * 2.0f;
                g.setColour(theme.fg);
                g.drawText("Morphic Step n = " + juce::String(snap.tmSeqN) + "  |  0->01, 1->10 Fractal Zoom",
                           x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                for (int row = 0; row < 4; ++row) {
                    const int cols = 16 << row;
                    const float cw = plotW / static_cast<float>(cols);
                    const float ry = y0 + top + static_cast<float>(row) * rowH;
                    for (int c = 0; c < cols; ++c) {
                        const uint32_t idx = snap.tmSeqN + static_cast<uint32_t>(c);
                        const bool bit = (std::popcount(idx) & 1) != 0;
                        g.setColour(bit ? ((row & 1) == 0 ? theme.c1 : theme.c2) : theme.card);
                        g.fillRect(x0 + pad + static_cast<float>(c) * cw, ry + 2.0f, std::max(1.2f, cw - 0.8f), std::max(4.0f, rowH - 6.0f));
                    }
                }
                break;
            }

            case irq::EngineId::CA1D: {
                const float pad = 12.0f, top = 26.0f;
                constexpr int rows = 40, cols = 16;
                const float cw = (w - pad * 2.0f) / static_cast<float>(cols);
                const float ch = (h - top - pad) / static_cast<float>(rows);

                char hdr[64];
                std::snprintf(hdr, sizeof(hdr), "Wolfram Rule %d  |  State = 0x%04X", static_cast<int>(std::lround(snap.params[0])), snap.caReg);
                g.setColour(theme.fg);
                g.drawText(hdr, x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                for (int row = 0; row < rows; ++row) {
                    const uint16_t val = snap.caRows[static_cast<size_t>((snap.caRIdx - rows + row + 64) & 63)];
                    const float alpha = 0.25f + (static_cast<float>(row) / static_cast<float>(rows)) * 0.75f;
                    for (int c = 0; c < cols; ++c) {
                        if ((val >> (15 - c)) & 1u) {
                            g.setColour((c < 8 ? theme.c1 : theme.c2).withAlpha(alpha));
                            g.fillRect(x0 + pad + static_cast<float>(c) * cw + 1.0f,
                                       y0 + top + static_cast<float>(row) * ch,
                                       std::max(2.0f, cw - 2.0f), std::max(1.5f, ch - 0.5f));
                        }
                    }
                }
                break;
            }

            case irq::EngineId::CacheBeat: {
                const float pad = 12.0f, top = 26.0f;
                const int ways = std::clamp(static_cast<int>(std::lround(snap.params[1])), 1, 8);
                const float cw = (w - pad * 2.0f) / 16.0f;
                const float ch = (h - top - 20.0f) / 8.0f;

                char hdr[96];
                std::snprintf(hdr, sizeof(hdr), "L1 Cache (16 sets x %d-way)  |  Hit Rate: %d%%  |  Addr: 0x%X",
                              ways, static_cast<int>(std::lround(snap.cacheHitRate * 100.0f)), snap.cacheAddr);
                g.setColour(theme.fg);
                g.drawText(hdr, x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                for (int s = 0; s < 16; ++s) {
                    for (int wy = 0; wy < 8; ++wy) {
                        const float cx = x0 + pad + static_cast<float>(s) * cw + 1.0f;
                        const float cy = y0 + top + static_cast<float>(wy) * ch + 1.0f;
                        if (wy >= ways) {
                            g.setColour(theme.card.withAlpha(0.25f));
                            g.fillRect(cx, cy, cw - 2.0f, ch - 2.0f);
                            continue;
                        }
                        const float hv = snap.cacheHeat[static_cast<size_t>(s * 8 + wy)];
                        const auto col = hv > 0.05f ? theme.c2 : (hv < -0.05f ? theme.c4 : theme.card);
                        g.setColour(col.withAlpha(std::max(0.22f, std::abs(hv))));
                        g.fillRect(cx, cy, cw - 2.0f, ch - 2.0f);
                        g.setColour(theme.border);
                        g.drawRect(cx, cy, cw - 2.0f, ch - 2.0f, 0.7f);
                    }
                }
                break;
            }

            case irq::EngineId::TCP: {
                const float pad = 12.0f, top = 26.0f;
                const float plotW = w - pad * 2.0f - 20.0f;
                const float plotH = h - top - 12.0f;
                const int nFlows = std::clamp(static_cast<int>(std::lround(snap.params[5])), 1, 4);
                const std::array<juce::Colour, 4> cols{ theme.c1, theme.c2, theme.c3, theme.c5 };

                g.setColour(theme.fg);
                g.drawText("TCP " + juce::String(nFlows) + "-Flow Bottleneck  |  Drops: " + juce::String(snap.tcpDrops)
                           + "  |  Queue: " + juce::String(std::min(100, static_cast<int>(std::lround(snap.tcpQueue * 100.0f)))) + "%",
                           x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                for (int f = 0; f < nFlows; ++f) {
                    juce::Path p;
                    for (int i = 0; i < 128; ++i) {
                        const float v = snap.tcpHist[static_cast<size_t>(f)][static_cast<size_t>((snap.tcpHIdx + i) & 127)];
                        const float px = x0 + pad + (static_cast<float>(i) / 127.0f) * plotW;
                        const float py = y0 + top + plotH - std::min(1.0f, v / 1.1f) * plotH;
                        if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
                    }
                    g.setColour(cols[static_cast<size_t>(f)]);
                    g.strokePath(p, juce::PathStrokeType(1.8f));
                }

                const float qx = x0 + w - pad - 12.0f;
                const float qh = std::min(1.0f, snap.tcpQueue) * plotH;
                g.setColour(theme.card); g.fillRect(qx, y0 + top, 12.0f, plotH);
                g.setColour(snap.tcpQueue > 0.85f ? theme.c4 : theme.primary);
                g.fillRect(qx, y0 + top + (plotH - qh), 12.0f, qh);
                g.setColour(theme.border); g.drawRect(qx, y0 + top, 12.0f, plotH, 1.0f);
                break;
            }

            case irq::EngineId::GCBeat: {
                const float pad = 12.0f, top = 26.0f;
                const float cw = (w - pad * 2.0f) / 32.0f;
                const float ch = (h - top - 16.0f) / 8.0f;

                g.setColour(theme.fg);
                g.drawText("Heap " + juce::String(static_cast<int>(std::lround((static_cast<float>(snap.gcLiveCount) / 256.0f) * 100.0f)))
                           + "% Full  |  GC Runs: " + juce::String(snap.gcRuns)
                           + (snap.gcSweepPos >= 0 ? "  |  COLLECTING!" : "  |  Allocating"),
                           x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                for (int i = 0; i < 256; ++i) {
                    const float cx = x0 + pad + static_cast<float>(i % 32) * cw + 1.0f;
                    const float cy = y0 + top + static_cast<float>(i / 32) * ch + 1.0f;
                    const uint8_t v = snap.gcHeap[static_cast<size_t>(i)];
                    if (i == snap.gcSweepPos) g.setColour(theme.c4);
                    else if (i == snap.gcPtr) g.setColour(theme.primary);
                    else if (v > 0) g.setColour(theme.c2.withAlpha(0.35f + (static_cast<float>(v) / 255.0f) * 0.65f));
                    else g.setColour(theme.card.withAlpha(0.55f));
                    g.fillRect(cx, cy, std::max(1.5f, cw - 2.0f), std::max(1.5f, ch - 2.0f));
                }
                break;
            }

            case irq::EngineId::BWT: {
                const float pad = 14.0f, plotW = w - pad * 2.0f, bandH = h * 0.30f;
                g.setColour(theme.fg);
                g.drawText("64-Byte BWT Block  |  Primary Index = " + juce::String(snap.bwtPrimary)
                           + "  |  Unwind " + juce::String(static_cast<int>(std::lround(snap.params[1]))) + "%",
                           x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                auto drawWave = [&](const std::array<uint8_t, 64>& arr, float yBase, juce::Colour col) {
                    juce::Path p;
                    for (int i = 0; i < 64; ++i) {
                        const float px = x0 + pad + (static_cast<float>(i) / 63.0f) * plotW;
                        const float py = yBase + bandH - (static_cast<float>(arr[static_cast<size_t>(i)]) / 255.0f) * bandH;
                        if (i == 0) p.startNewSubPath(px, py); else p.lineTo(px, py);
                    }
                    g.setColour(col);
                    g.strokePath(p, juce::PathStrokeType(2.0f));
                };
                drawWave(snap.bwtSrc, y0 + 28.0f, theme.c1);
                drawWave(snap.bwtOut, y0 + h * 0.56f, theme.c3);
                break;
            }

            case irq::EngineId::BusSurf: {
                const float pad = 12.0f, top = 26.0f;
                char hdr[96];
                std::snprintf(hdr, sizeof(hdr), "Bus Ptr: 0x%05X = 0x%02X  (%d B ROM)", snap.busLastAddr, snap.busLastByte, snap.busRomLen);
                g.setColour(theme.fg);
                g.drawText(hdr, x0 + pad, y0 + 6.0f, w - pad * 2.0f, 16.0f, juce::Justification::left);

                constexpr int rows = 8, cols = 8;
                const float rowH = (h - top - 8.0f) / static_cast<float>(rows);
                const float colW = (w - pad * 2.0f - 54.0f) / static_cast<float>(cols);
                g.setFont(monoFont(11.0f, false));

                for (int row = 0; row < rows; ++row) {
                    const int rowAddr = (snap.busWinStart + row * cols) % std::max(1, snap.busRomLen);
                    const float ry = y0 + top + static_cast<float>(row) * rowH;
                    char aBuf[12];
                    std::snprintf(aBuf, sizeof(aBuf), "%04X", rowAddr & 0xFFFF);
                    g.setColour(theme.muted);
                    g.drawText(aBuf, x0 + pad, ry, 44.0f, rowH, juce::Justification::centredLeft);

                    for (int c = 0; c < cols; ++c) {
                        const int idx = row * cols + c;
                        const int addr = (snap.busWinStart + idx) % std::max(1, snap.busRomLen);
                        const uint8_t b = snap.busWindow[static_cast<size_t>(idx)];
                        const float cx = x0 + pad + 48.0f + static_cast<float>(c) * colW;
                        char bBuf[8];
                        std::snprintf(bBuf, sizeof(bBuf), "%02X", b);
                        if (addr == snap.busLastAddr) {
                            g.setColour(theme.primary);
                            g.fillRoundedRectangle(cx - 2.0f, ry + 1.0f, colW - 2.0f, rowH - 2.0f, 3.0f);
                            g.setColour(theme.primaryFg);
                        } else {
                            g.setColour(b > 180 ? theme.c3 : (b > 90 ? theme.c1 : theme.muted));
                        }
                        g.drawText(bBuf, cx, ry, colW - 4.0f, rowH, juce::Justification::centred);
                    }
                }
                break;
            }

            case irq::EngineId::Count:
            default:
                break;
        }
    }
};

} // namespace irq_ui
