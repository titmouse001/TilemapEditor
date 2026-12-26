#pragma once

#include <algorithm>
#include <cstdint>
#include <utility>
#include <vector>

// Plays tile animations taken from a hit map.  An anim value is a tile id in the
// anim number set; (value - zeroId) is how far the tile moves on each frame.
class AnimPlayer {
public:
    static constexpr int kNoAnim = 1;       // the transparent block means "no animation"

    bool playing = false;
    int fps = 8;

    bool isLoaded() const { return !m_Next.empty(); }
    int zeroId() const { return m_Zero; }
    int animatedCount() const { return m_Animated; }

    // cells: (art tile id, anim value).  zeroId < 0 works it out from the loops.
    void load(const std::vector<std::pair<int, int>>& cells, int tileCount, int zeroId, int defaultZero) {
        std::vector<int> value(tileCount, kNoAnim);
        int low = 0, high = -1;
        for (const auto& [tile, v] : cells) {
            if (tile < 0 || tile >= tileCount || tile == kNoAnim || v == kNoAnim || value[tile] != kNoAnim) continue;
            value[tile] = v;
            if (high < 0) low = high = v;
            low = std::min(low, v);
            high = std::max(high, v);
        }
        m_Zero = zeroId >= 0 ? zeroId : defaultZero;
        if (zeroId < 0 && high >= 0) {
            // The right zero is the one that puts the most tiles on closed loops.
            int best = looping(value, defaultZero);
            for (int z = std::max(0, low - 100); z <= high + 100; ++z) {
                const int score = looping(value, z);
                if (score > best) { best = score; m_Zero = z; }
            }
        }
        m_Next = steps(value, m_Zero);
        m_Animated = 0;
        for (int i = 0; i < tileCount; ++i) m_Animated += m_Next[i] != i;
        rewind();
    }

    void rewind() {
        m_Frame.resize(m_Next.size());
        for (size_t i = 0; i < m_Frame.size(); ++i) m_Frame[i] = (int)i;
        m_Due = 0;
    }

    void update(uint64_t nowMs) {
        if (!playing || !isLoaded()) return;
        const uint64_t period = 1000 / std::max(1, fps);
        if (m_Due == 0 || nowMs > m_Due + 1000) m_Due = nowMs + period;     // just started, or stalled
        while (nowMs >= m_Due) {
            for (int& tile : m_Frame) tile = m_Next[tile];
            m_Due += period;
        }
    }

    // The tile to draw in place of 'id'.
    int frame(int id) const {
        return (playing && id >= 0 && id < (int)m_Frame.size()) ? m_Frame[id] : id;
    }

private:
    static std::vector<int> steps(const std::vector<int>& value, int zero) {
        const int count = (int)value.size();
        std::vector<int> next(count);
        for (int i = 0; i < count; ++i) {
            const int to = value[i] == kNoAnim ? i : i + value[i] - zero;
            next[i] = (to >= 0 && to < count) ? to : i;
        }
        return next;
    }

    // How many tiles sit on a loop of two or more frames.
    static int looping(const std::vector<int>& value, int zero) {
        const std::vector<int> next = steps(value, zero);
        std::vector<int> seen(next.size(), -1);
        int total = 0;
        for (int start = 0; start < (int)next.size(); ++start) {
            int i = start;
            while (seen[i] < 0) { seen[i] = start; i = next[i]; }
            if (seen[i] != start || next[i] == i) continue;
            int j = i;
            do { ++total; j = next[j]; } while (j != i);
        }
        return total;
    }

    std::vector<int> m_Next, m_Frame;
    int m_Zero = 0;
    int m_Animated = 0;
    uint64_t m_Due = 0;
};
