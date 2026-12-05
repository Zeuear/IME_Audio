#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

class PcmHistory {
public:
    explicit PcmHistory(int64_t capacity) : m_capacity(capacity) {}

    void append(const float* data, int64_t count)
    {
        m_buf.insert(m_buf.end(), data, data + count);
        m_total += count;
        if (static_cast<int64_t>(m_buf.size()) > m_capacity * 2)
            m_buf.erase(m_buf.begin(), m_buf.end() - m_capacity);
    }

    void clear()
    {
        m_buf.clear();
        m_total = 0;
    }

    int64_t total() const { return m_total; }
    int64_t begin() const { return m_total - static_cast<int64_t>(m_buf.size()); }

    std::vector<float> slice(int64_t from, int64_t to) const
    {
        from = std::max(from, begin());
        to = std::min(to, m_total);
        if (to <= from) return {};
        const auto first = m_buf.begin() + (from - begin());
        return std::vector<float>(first, first + (to - from));
    }

private:
    int64_t m_capacity;
    int64_t m_total = 0;
    std::vector<float> m_buf;
};

struct PreRoll {
    bool valid = false;
    int64_t begin = 0;
    std::vector<float> samples;

    static PreRoll capture(const PcmHistory& history, int64_t lookback)
    {
        PreRoll p;
        p.begin = std::max(history.total() - lookback, history.begin());
        p.samples = history.slice(p.begin, history.total());
        p.valid = true;
        return p;
    }
};

struct PadWindow {
    int64_t preSamples = 0;
    int64_t postSamples = 0;
    int64_t notBefore = 0;
};

struct PaddedSegment {
    std::vector<float> samples;
    int64_t end = 0;
};

inline PaddedSegment padSegment(const PreRoll& pre, const PcmHistory& history, int64_t start,
                                const std::vector<float>& segment, const PadWindow& window,
                                bool carried = false)
{
    const int64_t segEnd = start + static_cast<int64_t>(segment.size());
    if (carried) return { segment, segEnd };

    PaddedSegment out;
    const int64_t preEnd = pre.begin + static_cast<int64_t>(pre.samples.size());
    if (pre.valid && pre.begin <= start && start <= preEnd) {
        const int64_t from = std::max({ start - window.preSamples, window.notBefore, pre.begin });
        if (from < start) {
            const auto first = pre.samples.begin() + (from - pre.begin);
            out.samples.assign(first, first + (start - from));
        }
    }
    out.samples.insert(out.samples.end(), segment.begin(), segment.end());

    const std::vector<float> tail = history.slice(segEnd, segEnd + window.postSamples);
    out.samples.insert(out.samples.end(), tail.begin(), tail.end());
    out.end = segEnd + static_cast<int64_t>(tail.size());
    return out;
}
