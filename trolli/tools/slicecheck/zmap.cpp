// zmap: height map check for lines that change their height within a layer (smoother slopes).
// g++ -O2 -std=c++17 zmap.cpp -o zmap;  zmap file.gcode [radius of the flat nozzle tip, default 0.5] [own, default 1]
// Replays the file on a map of 0.1 mm cells that knows how high the plastic is, and measures
//   centre:  how deep the middle of the nozzle goes below plastic that is already there. Has to be 0.
//   opening: the same for the whole opening (0.2 mm radius). On a slope it touches the higher side by 0.2 mm * slope.
//   tip:     the same for the flat ring around it. Brushing over the next line is normal for this method.
//   gap:     space between the nozzle and the plastic below, against the height that the plastic of the line was made for.
// The last `own` millimetres of the line that is being printed do not count; with 1000 a line is never in its own way.
// Ironing leaves no plastic of its own.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <fstream>
#include <map>
#include <string>
#include <vector>

struct Depth
{
    double len[4] = {0, 0, 0, 0}, worst = 0;
    long   line = 0;
    void add(double depth, double length, long at)
    {
        const double steps[4] = {0.01, 0.03, 0.06, 0.12};
        for (int i = 0; i < 4; ++i)
            if (depth > steps[i])
                len[i] += length;
        if (depth > worst) { worst = depth; line = at; }
    }
};
struct Stats { double length = 0, moved = 0, thin = 1e9, gap = 0, height = 0; long thin_line = 0; Depth centre, opening, tip; };

int main(int argc, char** argv)
{
    std::ifstream in(argv[1]);
    if (!in) { puts("no file"); return 2; }
    const double C = 0.1, tip = argc > 2 ? atof(argv[2]) : 0.5, opening = 0.2, own = argc > 3 ? atof(argv[3]) : 1.;
    const int    N = 2800, OFF = 30;
    std::vector<float> H(size_t(N) * N, 0.f);
    auto cell = [&](int i, int j) -> float* { return i < 0 || j < 0 || i >= N || j >= N ? nullptr : &H[size_t(j) * N + i]; };
    auto highest = [&](double x, double y, double r) {
        const int ci = int(std::floor(x / C)) + OFF, cj = int(std::floor(y / C)) + OFF, m = int(r / C) + 1;
        float     best = 0.f;
        for (int j = cj - m; j <= cj + m; ++j)
            for (int i = ci - m; i <= ci + m; ++i)
                if (std::hypot((i - OFF + 0.5) * C - x, (j - OFF + 0.5) * C - y) <= r)
                    if (const float* c = cell(i, j))
                        best = std::max(best, *c);
        return double(best);
    };
    struct Dot { double x, y, z, r, at; };
    std::deque<Dot> fresh; // plastic of the running line that is not in the map yet
    double          along = 0;
    auto settle = [&](double keep) {
        for (; !fresh.empty() && along - fresh.front().at >= keep; fresh.pop_front()) {
            const Dot& d = fresh.front();
            const int  ci = int(std::floor(d.x / C)) + OFF, cj = int(std::floor(d.y / C)) + OFF, m = int(d.r / C) + 1;
            for (int j = cj - m; j <= cj + m; ++j)
                for (int i = ci - m; i <= ci + m; ++i)
                    if (std::hypot((i - OFF + 0.5) * C - d.x, (j - OFF + 0.5) * C - d.y) <= d.r)
                        if (float* c = cell(i, j); c && *c < d.z)
                            *c = float(d.z);
        }
    };

    std::map<std::string, Stats> stats;
    std::string l, type = "start";
    double x = 0, y = 0, z = 0, w = 0.42, h = 0.2, top = 0;
    int    layer = 0;
    long   line = 0;
    bool   rel = false;
    while (std::getline(in, l)) {
        ++line;
        if (l.rfind(";TYPE:", 0) == 0) type = l.substr(6);
        else if (l.rfind(";WIDTH:", 0) == 0) w = atof(l.c_str() + 7);
        else if (l.rfind(";HEIGHT:", 0) == 0) h = atof(l.c_str() + 8);
        else if (l.rfind(";LAYER_CHANGE", 0) == 0) ++layer;
        else if (l.rfind(";Z:", 0) == 0) top = atof(l.c_str() + 3);
        else if (l.rfind("G90", 0) == 0) rel = false;
        else if (l.rfind("G91", 0) == 0) rel = true;
        if (l.size() < 4 || l[0] != 'G' || l[1] < '0' || l[1] > '3' || l[2] != ' ')
            continue;
        double nx = x, ny = y, nz = z, e = 0, ci = 0, cj = 0;
        for (const char* p = l.c_str() + 2; *p && *p != ';'; ++p) {
            if (*p != ' ') continue;
            const char   axis = p[1];
            const double v    = axis ? atof(p + 2) : 0.;
            if (axis == 'X') nx = rel ? x + v : v;
            else if (axis == 'Y') ny = rel ? y + v : v;
            else if (axis == 'Z') nz = rel ? z + v : v;
            else if (axis == 'E') e = v;
            else if (axis == 'I') ci = v;
            else if (axis == 'J') cj = v;
        }
        double length = std::hypot(nx - x, ny - y), radius = 0, a0 = 0, sweep = 0;
        if (l[1] >= '2') {
            radius = std::hypot(ci, cj);
            a0     = std::atan2(-cj, -ci);
            sweep  = std::atan2(ny - y - cj, nx - x - ci) - a0;
            if (l[1] == '3' && sweep <= 1e-9) sweep += 2 * M_PI;
            if (l[1] == '2' && sweep >= -1e-9) sweep -= 2 * M_PI;
            length = std::abs(sweep) * radius;
        }
        if (layer > 0 && length > 1e-6) {
            const bool prints = e > 0;
            if (!prints)
                settle(0);
            Stats&       s = stats[(prints ? "" : "way after ") + type];
            const int    n = std::max(1, int(std::ceil(length / 0.1)));
            const double piece = length / n;
            for (int k = 1; k <= n; ++k) {
                const double t = double(k) / n, pz = z + t * (nz - z);
                const double px = radius > 0 ? x + ci + radius * std::cos(a0 + t * sweep) : x + t * (nx - x);
                const double py = radius > 0 ? y + cj + radius * std::sin(a0 + t * sweep) : y + t * (ny - y);
                along += piece;
                settle(own);
                s.length += piece;
                if (prints && std::abs(pz - top) > 0.003)
                    s.moved += piece;
                const double below = highest(px, py, 0.08);
                s.centre.add(below - pz, piece, line);
                s.opening.add(highest(px, py, opening) - pz, piece, line);
                s.tip.add(highest(px, py, tip) - pz, piece, line);
                if (prints) {
                    if (pz - below < h + 0.1) { // not over a gap
                        s.gap += (pz - below) * piece;
                        s.height += h * piece;
                    }
                    if (pz - below < s.thin) { s.thin = pz - below; s.thin_line = line; }
                    if (type != "Ironing")
                        fresh.push_back({px, py, pz, std::max(0.1, w / 2 - 0.05), along});
                }
            }
        } else if (length <= 1e-6 && (e < 0 || nz != z)) // not for a mere change of speed
            settle(0);
        x = nx; y = ny; z = nz;
    }
    printf("%s: %d layers\n  %-28s %9s %9s | centre deeper than .01 .03 .06 .12 mm, worst (line) | opening | tip | thinnest (line), gap/height\n", argv[1], layer, "", "mm", "not flat");
    double bad = 0;
    for (const auto& [name, s] : stats) {
        printf("  %-28s %9.0f %9.0f |", name.c_str(), s.length, s.moved);
        for (const Depth* d : {&s.centre, &s.opening, &s.tip})
            printf(" %7.1f %7.1f %7.1f %7.1f, %.3f (%ld) |", d->len[0], d->len[1], d->len[2], d->len[3], d->worst, d->line);
        if (s.height > 0)
            printf(" %.3f (%ld), %.3f", s.thin, s.thin_line, s.gap / s.height);
        puts("");
        bad += s.centre.len[1];
    }
    printf("  middle of the nozzle more than 0.03 mm in plastic: %.1f mm of way\n", bad);
    return bad > 0;
}
