// Elementary cellular automaton rule facts, after A New Kind of Science:
// equivalence under left-right reflection and black-white complement (256
// rules fall into 88 classes of behaviour), a curated set of 16 musically
// useful rules, and Wolfram's four behaviour classes for each.
#pragma once
#include <array>
#include <vector>

namespace kz {

inline int ruleMirror(int r) {
    int m = 0;
    for (int p = 0; p < 8; ++p) {
        if (!(r & (1 << p))) continue;
        const int q = ((p & 1) << 2) | (p & 2) | ((p >> 2) & 1);   // swap left and right
        m |= 1 << q;
    }
    return m;
}
inline int ruleComplement(int r) {
    int c = 0;
    for (int p = 0; p < 8; ++p) if (!(r & (1 << (7 - p)))) c |= 1 << p;
    return c;
}
// The smallest rule number with the same behaviour.
inline int ruleCanonical(int r) {
    r &= 255;
    const int a = ruleMirror(r), b = ruleComplement(r), c = ruleMirror(b);
    int m = r; if (a < m) m = a; if (b < m) m = b; if (c < m) m = c;
    return m;
}
// The distinct rules the Rule controls step through: 16 chosen for musical use,
// covering all four classes (steady, cycling, nested, chaotic, complex, traffic).
//   4 hold      18 sparse nest   22 lace        30 chaos       45 chaos (shifted)
//  50 alternate 54 complex       57 drift       60 nested (one-sided)
//  73 islands   90 Sierpinski   105 nested inverse 106 complex (moving)
// 110 universal 150 symmetric nest 184 traffic
inline const std::vector<int>& distinctRules() {
    static const std::vector<int> v { 4, 18, 22, 30, 45, 50, 54, 57, 60, 73, 90, 105, 106, 110, 150, 184 };
    return v;
}
inline int nearestDistinct(int r) {
    const auto& d = distinctRules();
    int best = d[0];
    for (int x : d) if (std::abs(x - r) < std::abs(best - r)) best = x;
    return best;
}
// Next / previous rule in the chosen set (all 256, or the 16 musical ones).
inline int stepRule(int r, int dir, bool distinct) {
    if (!distinct) return (r + dir + 256) & 255;
    const auto& d = distinctRules();
    if (dir > 0) { for (int x : d) if (x > r) return x; return d.front(); }
    for (int i = (int)d.size() - 1; i >= 0; --i) if (d[(size_t)i] < r) return d[(size_t)i];
    return d.back();
}
// Wolfram's classes: 1 uniform, 2 periodic, 3 chaotic, 4 complex.
inline int ruleClass(int r) {
    switch (ruleCanonical(r)) {
        case 0: case 8: case 32: case 40: case 128: case 136: case 160: case 168: return 1;
        case 18: case 22: case 30: case 45: case 60: case 90: case 105: case 122: case 126: case 146: case 150: return 3;
        case 54: case 106: case 110: return 4;
        default: return 2;
    }
}
inline const char* ruleClassName(int cls) {
    switch (cls) { case 1: return "Class 1 uniform"; case 2: return "Class 2 periodic"; case 3: return "Class 3 chaotic"; default: return "Class 4 complex"; }
}

} // namespace kz
