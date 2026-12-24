// gcheck: replays a sliced file and looks for things a printer should never be asked to do.
// Keeps a height map of the plastic printed so far (0.2 mm cells). Read only. Usage: gcheck file.gcode [bed_x bed_y max_z]
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
using std::string;
struct Finding { long n = 0; double len = 0, worst = 0; std::vector<string> at; std::map<string,long> where; };
static std::map<string, Finding> found; static long line_no = 0;
static void hit(const string &what, double worst, double len, const string &where)
{ Finding &f = found[what]; ++f.n; f.len += len; f.where[where]++; if (f.at.size() < 3 || worst > f.worst + 1e-9) { char b[96]; snprintf(b, 96, "%ld (%.3f)", line_no, worst); if (f.at.size() >= 4) f.at.pop_back(); f.at.push_back(b); } f.worst = std::max(f.worst, worst); }
int main(int argc, char **argv)
{
    std::ifstream in(argv[1]); if (!in) { puts("no file"); return 1; }
    double BX = argc > 3 ? atof(argv[2]) : 271, BY = argc > 3 ? atof(argv[3]) : 271, BZ = argc > 4 ? atof(argv[4]) : 271;
    const double C = 0.2; const int NX = int(BX / C) + 60, NY = int(BY / C) + 60, OFF = 25;
    std::vector<float> H(size_t(NX) * NY, 0.f);
    auto cell = [&](double x, double y) -> float * { int i = int(std::floor(x / C)) + OFF, j = int(std::floor(y / C)) + OFF; return i < 0 || j < 0 || i >= NX || j >= NY ? nullptr : &H[size_t(j) * NX + i]; };
    double x = 0, y = 0, z = 0, f = 0, w = 0.45, h = 0.2, maxh = 0; bool kx = false, ky = false, kz = false, rel = false, erel = false; double eabs = 0;
    int tool = 0, layer = 0; string type = "start"; std::map<int,double> retr, target, extruded; std::map<string,double> cfg; std::map<string,string> scfg;
    bool tower_part = false, executing = false, after_change = false; long changes = 0, moves = 0; double travel_wet = 0; bool wait_ok = true; std::set<int> primed; double lastlayerz = 0, purged = 0;
    double fil_area = M_PI * 1.75 * 1.75 / 4; std::vector<double> maxvol, minT; string l;
    { // settings stand at the end of the file
        std::ifstream c(argv[1]); string s; while (std::getline(c, s)) if (s.size() > 4 && s[0] == ';' && s[1] == ' ') { size_t e = s.find(" = "); if (e != string::npos) scfg[s.substr(2, e - 2)] = s.substr(e + 3); }
        auto list = [&](const char *k) { std::vector<double> v; const char *p = scfg[k].c_str(); while (*p) { char *q; double d = strtod(p, &q); if (q == p) break; v.push_back(d); p = *q ? q + 1 : q; } return v; };
        maxvol = list("filament_max_volumetric_speed"); minT = list("nozzle_temperature_range_low");
    }
    std::set<string> roles_air{"Prime tower", "Bridge", "Internal Bridge", "Overhang wall", "Support", "Support interface", "Support transition", "Gap infill"};
    while (std::getline(in, l)) {
        ++line_no; if (!l.empty() && l.back() == '\r') l.pop_back(); if (l.empty()) continue;
        if (l[0] == ';') {
            if (l.compare(0, 6, ";TYPE:") == 0) { type = l.substr(6); executing = true; }
            else if (l.compare(0, 7, ";WIDTH:") == 0) w = atof(l.c_str() + 7);
            else if (l.compare(0, 8, ";HEIGHT:") == 0) h = atof(l.c_str() + 8);
            else if (l.compare(0, 13, ";LAYER_CHANGE") == 0) ++layer;
            else if (l.compare(0, 3, ";Z:") == 0) { double n = atof(l.c_str() + 3); if (n < lastlayerz - 1e-6) hit("layer height goes back", lastlayerz - n, 0, type); lastlayerz = n; }
            else if (l.find("CP TOOLCHANGE START") != string::npos) { tower_part = true; purged = 0; }
            else if (l.find("CP TOOLCHANGE END") != string::npos) { tower_part = false; if (purged < 1.) hit("tower change with less than 1 mm purged", 1. - purged, 0, "tool " + std::to_string(tool)); }
            else if (l.find("EXECUTABLE_BLOCK_END") != string::npos) break;
            continue;
        }
        string code = l.substr(0, l.find(';'));
        for (const char *bad : {"nan", "inf", "NaN", "Inf"}) if (code[0] == 'G' && code.find(bad) != string::npos) hit("number is not a number", 0, 0, type);
        if (code[0] == 'T' && isdigit(code[1])) { int t = atoi(code.c_str() + 1); if (t != tool || changes == 0) { ++changes; after_change = true; kx = ky = false; purged = 0; } tool = t; continue; }
        auto arg = [&](char c, double &v) { size_t p = 0; while ((p = code.find(c, p + 1)) != string::npos) if (code[p - 1] == ' ') { char *q; v = strtod(code.c_str() + p + 1, &q); return q != code.c_str() + p + 1; } return false; };
        double v;
        if (code.compare(0, 4, "M104") == 0 || code.compare(0, 4, "M109") == 0) { double s = 0, t = tool; arg('S', s); arg('T', t); target[int(t)] = s; if (s > 300) hit("temperature above 300", s, 0, "tool"); continue; }
        if (code.compare(0, 3, "G90") == 0) { rel = false; continue; } if (code.compare(0, 3, "G91") == 0) { rel = true; continue; }
        if (code.compare(0, 3, "M83") == 0) { erel = true; continue; } if (code.compare(0, 3, "M82") == 0) { erel = false; continue; }
        if (code.compare(0, 3, "G92") == 0) { if (arg('E', v)) eabs = v; continue; }
        if (code.compare(0, 3, "G28") == 0) { kx = ky = kz = false; continue; }
        const bool arc = code.compare(0, 3, "G2 ") == 0 || code.compare(0, 3, "G3 ") == 0;
        if (code.compare(0, 3, "G1 ") != 0 && code.compare(0, 3, "G0 ") != 0 && !arc) continue;
        ++moves; double nx = x, ny = y, nz = z, e = 0; bool hx = arg('X', v); if (hx) nx = rel ? x + v : v; bool hy = arg('Y', v); if (hy) ny = rel ? y + v : v; bool hz = arg('Z', v); if (hz) nz = rel ? z + v : v;
        if (arg('E', v)) { e = erel || rel ? v : v - eabs; eabs = v; } if (arg('F', v)) { f = v; if (f <= 0) hit("speed is 0", 0, 0, type); }
        if (hx) kx = true; if (hy) ky = true; if (hz) kz = true;
        if (hz && !kz) kz = true;
        if (executing && layer > 0) {
            if ((hx && (nx < -1 || nx > BX)) || (hy && (ny < -1 || ny > BY)) || nz > BZ) hit("outside of the printer", 0, 0, type);
            if (hz && nz < 0.04) hit("nozzle below 0.04 mm", 0.04 - nz, 0, type);
        }
        const double len = std::hypot(nx - x, ny - y); const bool xy = (hx || hy) && len > 1e-6; const bool known = kx && ky && kz && layer > 0;
        // plastic state of the filament
        if (e < 0) { retr[tool] -= e; if (retr[tool] > 20) hit("retracted by more than 20 mm", retr[tool], 0, type); }
        else if (e > 0 && !xy) { const double back = std::min(e, retr[tool]); retr[tool] -= back; if (e - back > 0.6 && layer > 0 && !tower_part) hit("plastic pushed out while standing still (mm)", e - back, 0, type); }
        if (e > 0 && xy) {
            if (retr[tool] > 0.06 && layer > 0) { hit("prints although the filament is still pulled back", retr[tool], len, type); }
            retr[tool] = std::max(0., retr[tool] - e); extruded[tool] += e; purged += tower_part ? e : 0;
            const double low = tool < int(minT.size()) ? minT[tool] : 170; if (layer > 0 && target.count(tool) && target[tool] < low - 0.5) hit("prints with a cold nozzle", low - target[tool], len, type);
            const double flow = e * fil_area / len * f / 60.; const double lim = tool < int(maxvol.size()) && maxvol[tool] > 0 ? maxvol[tool] : 40; if (len > 0.5 && flow > lim * 1.15 && layer > 0) hit("more plastic per second than the filament allows", flow / lim, len, type);
            if (layer > 0 && len > 0.5 && !tower_part && type != "Prime tower" && type != "Custom") { const double area = e * fil_area / len, want = h * (w - h * (1. - M_PI / 4.)); if (want > 0 && (area > want * 1.6 || area < want * 0.4)) hit(area > want ? "line gets far too much plastic (times)" : "line gets far too little plastic (times)", area > want ? area / want : want / area, len, type); }
        }
        if (known && !arc) {
            const string where = (tower_part ? "tower change, " : e > 0 ? "" : "travel after ") + type;
            if (hz && !xy && nz < z - 1e-6) { float *c = cell(x, y); if (c && nz < *c - 0.025) hit("goes straight down into plastic (mm)", *c - nz, 0, where); }
            if (xy) {
                const int n = std::max(1, int(len / (C * 0.5))); double deep = 0, deeplen = 0, air = 0, airlen = 0, run = 0;
                for (int k = 1; k <= n; ++k) { double t = double(k) / n, px = x + t * (nx - x), py = y + t * (ny - y), pz = z + t * (nz - z); float *c = cell(px, py); if (!c) continue; if (pz < *c - 0.025) { deep = std::max(deep, *c - pz); deeplen += len / n; } if (e > 0) { float best = *c; const double ux = -(ny - y) / len, uy = (nx - x) / len; for (double o : {-0.4, -0.2, 0.2, 0.4}) if (float *q = cell(px + o * ux, py + o * uy)) if (*q <= pz - 0.03) best = std::max(best, *q); if (pz - best > h + 0.12) { run += len / n; if (run > airlen) { airlen = run; air = pz - best; } } else run = 0; } }
                if (deeplen > 0.3) hit(e > 0 ? "prints through higher plastic (mm deep)" : "travels through plastic (mm deep)", deep, deeplen, where);
                if (airlen > 12. && !roles_air.count(type) && layer > 1) hit("prints in the air (mm above)", air, airlen, type);
                if (e <= 0 && retr[tool] < 0.2 && len > 8 && !tower_part) hit("long travel without pulling the filament back (mm)", len, len, where);
                if (e <= 0 && len > 1 && f < 600 && f > 0 && !tower_part) hit("very slow travel", 600 - f, len, where);
                if (e > 0) { const double r = std::max(0.1, (w > 0.05 ? w : 0.45) / 2 - 0.06); const int m = int(r / C) + 1; for (int k = 0; k <= n; ++k) { double t = double(k) / n, px = x + t * (nx - x), py = y + t * (ny - y), pz = z + t * (nz - z); for (int a = -m; a <= m; ++a) for (int b = -m; b <= m; ++b) { if (std::hypot(a * C, b * C) > r) continue; float *c = cell(px + a * C, py + b * C); if (c && *c < pz) *c = float(pz); } } maxh = std::max(maxh, std::max(z, nz)); }
            }
        }
        if (arc && known && e > 0) { for (double t = 0; t <= 1; t += 0.05) { float *c = cell(x + t * (nx - x), y + t * (ny - y)); if (c && *c < nz) *c = float(nz); } }
        x = nx; y = ny; z = nz; if (hx || hy) after_change = false;
    }
    
    printf("%s: %d layers, %ld tool changes, %ld moves, height %.2f\n", argv[1], layer, changes, moves, maxh);
    if (found.empty()) puts("  nothing found");
    for (auto &[k, v] : found) { printf("  %-58s %6ld x, worst %.3f, %.0f mm | lines", k.c_str(), v.n, v.worst, v.len); for (auto &a : v.at) printf(" %s", a.c_str()); puts(""); std::vector<std::pair<long,string>> o; for (auto &q : v.where) o.push_back({-q.second, q.first}); std::sort(o.begin(), o.end()); printf("      "); for (size_t i = 0; i < o.size() && i < 5; ++i) printf("%s: %ld; ", o[i].second.c_str(), -o[i].first); puts(""); }
}
