#include "Puzzles.h"
#include "Renderer.h"
#include "AudioManager.h"
#include "Logger.h"
#include <algorithm>
#include <numeric>
#include <chrono>
#include <cstdint>

namespace TheWarden {


void MemoryPuzzle::init() {
    m_name = "Memory Tiles";
    m_hint = "Flip tiles and find matching pairs. Remember their positions!";

    // 4x4 = 16 tiles, 8 pairs (values 0-7, each appearing twice)
    m_tiles.resize(GRID * GRID);
    std::iota(m_tiles.begin(), m_tiles.end(), 0);
    for (int i = 0; i < GRID * GRID / 2; ++i) m_tiles[i] = i / 2;
    // Duplicate
    for (int i = 0; i < GRID * GRID / 2; ++i)
        m_tiles[GRID*GRID/2 + i] = m_tiles[i];
    // Fisher-Yates shuffle with an unsigned xorshift generator.  (The original
    // computed `i * 1103515245` in signed int: undefined behaviour on overflow,
    // which at -O1+ produced an out-of-range index and heap corruption.)
    uint32_t rng = (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count() | 1u;
    for (int i = GRID*GRID-1; i > 0; --i) {
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        int j = (int)(rng % (uint32_t)(i + 1));
        std::swap(m_tiles[i], m_tiles[j]);
    }

    m_revealed.assign(GRID*GRID, false);
    m_matched .assign(GRID*GRID, false);
    m_firstPick  = -1;
    m_secondPick = -1;
    m_flipTimer  = 0.0f;
    m_matchCount = 0;
}

void MemoryPuzzle::update(float dt) {
    if (m_solved) return;

    if (m_secondPick >= 0) {
        m_flipTimer -= dt;
        if (m_flipTimer <= 0.0f) {
            int a = m_firstPick, b = m_secondPick;
            if (m_tiles[a] == m_tiles[b]) {
                m_matched[a] = m_matched[b] = true;
                ++m_matchCount;
                AudioManager::get().playSound(SoundID::SFX_PUZZLE_SUCCESS, 0.7f);
                if (m_matchCount == GRID*GRID/2) {
                    m_solved = true;
                    LOGI("MemoryPuzzle solved!");
                    if (onSolve) onSolve();
                }
            } else {
                m_revealed[a] = m_revealed[b] = false;
                AudioManager::get().playSound(SoundID::SFX_PUZZLE_FAIL, 0.5f);
            }
            m_firstPick  = -1;
            m_secondPick = -1;
        }
    }
}

static const vec4 TILE_COLORS[] = {
    {0.9f,0.2f,0.2f,1},{0.2f,0.9f,0.2f,1},{0.2f,0.2f,0.9f,1},{0.9f,0.9f,0.2f,1},
    {0.9f,0.2f,0.9f,1},{0.2f,0.9f,0.9f,1},{0.9f,0.5f,0.2f,1},{0.5f,0.2f,0.9f,1},
};

void MemoryPuzzle::render() {
    g_renderer.drawRect(100, 250, 880, 820, {0.07f,0.07f,0.09f,0.96f});
    g_renderer.drawText("MEMORY TILES", 330, 275, 22.0f, {0.5f,0.8f,1.0f,1.0f});
    g_renderer.drawText(m_hint, 115, 315, 13.0f, {0.7f,0.7f,0.75f,1.0f});

    float startX = 130.0f, startY = 360.0f;
    float tileW = 195.0f, tileH = 160.0f, gap = 10.0f;

    for (int i = 0; i < GRID*GRID; ++i) {
        int row = i / GRID, col = i % GRID;
        float tx = startX + col*(tileW+gap);
        float ty = startY + row*(tileH+gap);

        if (m_matched[i]) {
            g_renderer.drawRect(tx, ty, tileW, tileH, {0.1f,0.4f,0.1f,0.9f});
            g_renderer.drawText("OK", tx+80, ty+65, 20.0f, {1,1,1,1});
        } else if (m_revealed[i]) {
            vec4 col4 = TILE_COLORS[m_tiles[i] % 8];
            g_renderer.drawRect(tx, ty, tileW, tileH, col4);
            g_renderer.drawText(std::to_string(m_tiles[i]),
                                tx+82, ty+65, 28.0f, {1,1,1,1});
        } else {
            g_renderer.drawRect(tx, ty, tileW, tileH, {0.20f,0.20f,0.25f,0.9f});
            g_renderer.drawText("?", tx+87, ty+60, 32.0f, {0.6f,0.6f,0.65f,1});
        }
    }

    // Progress
    std::string prog = "Pairs: " + std::to_string(m_matchCount) + "/8";
    g_renderer.drawText(prog, 420, 1010, 18.0f, {1,1,0.5f,1});
}

void MemoryPuzzle::onInteract(int x, int y) {
    if (m_solved || m_secondPick >= 0) return;

    float startX = 130.0f, startY = 360.0f;
    float tileW  = 195.0f, tileH  = 160.0f, gap = 10.0f;

    for (int i = 0; i < GRID*GRID; ++i) {
        int row = i / GRID, col = i % GRID;
        float tx = startX + col*(tileW+gap);
        float ty = startY + row*(tileH+gap);

        if (x>=tx && x<=tx+tileW && y>=ty && y<=ty+tileH) {
            if (m_matched[i] || m_revealed[i]) return;

            m_revealed[i] = true;
            AudioManager::get().playSound(SoundID::SFX_SWITCH_CLICK, 0.6f);

            if (m_firstPick < 0) {
                m_firstPick = i;
            } else {
                m_secondPick = i;
                m_flipTimer  = 1.2f; // show both for 1.2s
            }
            return;
        }
    }
}

} // namespace TheWarden
