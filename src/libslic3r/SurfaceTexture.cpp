#include "SurfaceTexture.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <queue>
#include <random>
#include <unordered_map>

#include "Geometry.hpp"
#include "Model.hpp"

namespace Slic3r {

namespace {

constexpr size_t COLORS = 2; // place of the colours in a PaintSet

double repeat01(double x)
{
    x -= std::floor(x);
    return x < 1. ? x : 0.;
}

// Splits every edge that is longer than `edge` in the middle, round after round. Both triangles at an edge split it in the
// same way, so the mesh stays closed. Only edges of triangles in `area` count, but their neighbours are split with them.
// Returns false if it stopped at max_triangles.
bool subdivide(indexed_triangle_set &its, std::vector<int> &parents, const std::vector<bool> &area, const Matrix3d &world, double edge, size_t max_triangles,
               const std::function<bool()> &cancelled)
{
    auto key = [](int a, int b) { return (uint64_t(uint32_t(std::min(a, b))) << 32) | uint32_t(std::max(a, b)); };
    for (;;) {
        std::unordered_map<uint64_t, int> middles; // new point of each edge to split
        for (size_t i = 0; i < its.indices.size(); ++i)
            if (area[parents[i]])
                for (int k = 0; k < 3; ++k) {
                    const int a = its.indices[i][k], b = its.indices[i][(k + 1) % 3];
                    if ((world * (its.vertices[b] - its.vertices[a]).cast<double>()).squaredNorm() > edge * edge)
                        middles.emplace(key(a, b), -1);
                }
        if (middles.empty())
            return true;
        if (its.indices.size() + 2 * middles.size() > max_triangles)
            return false;
        if (cancelled && cancelled())
            return true;

        std::vector<stl_triangle_vertex_indices> faces;
        std::vector<int>                         new_parents;
        faces.reserve(its.indices.size() + 2 * middles.size());
        new_parents.reserve(faces.capacity());
        for (size_t i = 0; i < its.indices.size(); ++i) {
            const auto f = its.indices[i];
            int        m[3], count = 0;
            for (int k = 0; k < 3; ++k) {
                const auto it = middles.find(key(f[k], f[(k + 1) % 3]));
                m[k]          = -1;
                if (it == middles.end())
                    continue;
                if (it->second < 0) {
                    it->second = int(its.vertices.size());
                    // the same point from both sides
                    its.vertices.emplace_back(0.5f * (its.vertices[f[k]] + its.vertices[f[(k + 1) % 3]]));
                }
                m[k] = it->second;
                ++count;
            }
            auto add = [&](int a, int b, int c) {
                faces.emplace_back(a, b, c);
                new_parents.emplace_back(parents[i]);
            };
            if (count == 0)
                add(f[0], f[1], f[2]);
            else if (count == 3) {
                add(f[0], m[0], m[2]);
                add(m[0], f[1], m[1]);
                add(m[1], f[2], m[2]);
                add(m[0], m[1], m[2]);
            } else {
                // turned so that the edge a-b is split, with two of them also b-c
                int k = 0;
                while (m[k] < 0 || (count == 2 && m[(k + 1) % 3] < 0))
                    ++k;
                const int a = f[k], b = f[(k + 1) % 3], c = f[(k + 2) % 3], ab = m[k], bc = m[(k + 1) % 3];
                if (count == 1) {
                    add(a, ab, c);
                    add(ab, b, c);
                } else {
                    add(ab, b, bc);
                    // the shorter way through the rest
                    auto length = [&](int p, int q) { return (world * (its.vertices[q] - its.vertices[p]).cast<double>()).squaredNorm(); };
                    if (length(a, bc) < length(ab, c)) {
                        add(a, ab, bc);
                        add(a, bc, c);
                    } else {
                        add(a, ab, c);
                        add(ab, bc, c);
                    }
                }
            }
        }
        its.indices = std::move(faces);
        parents     = std::move(new_parents);
    }
}

// part of a triangle that has this state
double share_of(const PaintSource::Kind &kind, int node, int state)
{
    const PaintSource::Node &n = kind.nodes[node];
    if (n.sides == 0)
        return n.state == state ? 1. : 0.;
    if (n.sides == 3) {
        double sum = 0.;
        for (int i = 0; i < 4; ++i)
            sum += share_of(kind, n.child + i, state);
        return 0.25 * sum;
    }
    const double first = share_of(kind, n.child, state), second = share_of(kind, n.child + 1, state);
    return n.sides == 1 ? 0.5 * (first + second) : 0.25 * (first + second) + 0.5 * share_of(kind, n.child + 2, state);
}

// The picture seen from the three sides, mixed by the direction of the surface. Every side is upright for a viewer outside.
double sample(const HeightMap &map, const SurfaceTextureParams &params, const Vec3d &p, const Vec3d &normal)
{
    const double angle = Geometry::deg2rad(params.rotation), cs = std::cos(angle), sn = std::sin(angle);
    const double aspect = double(map.width) / map.height;
    auto         at     = [&](double u, double v) { return double(map.at(Vec2d((u * cs - v * sn) / params.tile, (u * sn + v * cs) / params.tile * aspect))); };
    const Vec3d  w      = normal.cwiseAbs2().cwiseAbs2();
    const double sum    = w.sum();
    auto         sign   = [](double n) { return n >= 0. ? 1. : -1.; };
    if (sum < 1e-12)
        return 0.;
    return (w.x() * at(sign(normal.x()) * p.y(), -p.z()) + w.y() * at(-sign(normal.y()) * p.x(), -p.z()) + w.z() * at(sign(normal.z()) * p.x(), -p.y())) / sum;
}

} // namespace

float HeightMap::at(const Vec2d &uv) const
{
    const double x = repeat01(uv.x()) * width, y = repeat01(uv.y()) * height;
    const int    x0 = std::min(int(x), width - 1), y0 = std::min(int(y), height - 1);
    const int    x1 = (x0 + 1) % width, y1 = (y0 + 1) % height;
    const double tx = x - x0, ty = y - y0;
    auto         pixel = [this](int px, int py) { return double(pixels[size_t(py) * width + px]); };
    return float(((pixel(x0, y0) * (1. - tx) + pixel(x1, y0) * tx) * (1. - ty) + (pixel(x0, y1) * (1. - tx) + pixel(x1, y1) * tx) * ty) / 255.);
}

// Made here, not taken from other programs: their pictures have licences of their own.
HeightMap make_texture_pattern(TexturePattern pattern)
{
    constexpr int N = 256;
    HeightMap     map;
    map.width = map.height = N;
    map.pixels.resize(N * N);

    // Noise: random values on two grids that repeat with the picture
    std::mt19937        random(1);
    std::vector<double> coarse(8 * 8), fine(16 * 16);
    for (double &v : coarse)
        v = double(random() % 1000) / 999.;
    for (double &v : fine)
        v = double(random() % 1000) / 999.;
    auto noise = [](const std::vector<double> &grid, int n, double u, double v) {
        const double x = u * n, y = v * n;
        const int    x0 = int(x) % n, y0 = int(y) % n, x1 = (x0 + 1) % n, y1 = (y0 + 1) % n;
        auto         smooth = [](double t) { return t * t * (3. - 2. * t); };
        const double tx = smooth(x - std::floor(x)), ty = smooth(y - std::floor(y));
        return (grid[y0 * n + x0] * (1. - tx) + grid[y0 * n + x1] * tx) * (1. - ty) + (grid[y1 * n + x0] * (1. - tx) + grid[y1 * n + x1] * tx) * ty;
    };

    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x) {
            const double u = double(x) / N, v = double(y) / N;
            double       h = 0.;
            switch (pattern) {
            case TexturePattern::Ribs: h = 0.5 - 0.5 * std::cos(8. * PI * u); break;
            case TexturePattern::Waves: h = 0.5 - 0.5 * std::cos(8. * PI * v + 1.5 * std::sin(2. * PI * u)); break;
            case TexturePattern::Knurl: {
                // small pyramids that stand on a corner
                auto ramp = [](double t) { return 1. - std::abs(2. * repeat01(t) - 1.); };
                h         = std::min(ramp(3. * (u + v)), ramp(3. * (u - v)));
                break;
            }
            case TexturePattern::Bumps: {
                // round bumps, every second row moved by a half
                const int    row = int(v * 4.);
                const double dx = repeat01(u * 4. + (row % 2) * 0.5) - 0.5, dy = repeat01(v * 4.) - 0.5;
                h               = std::sqrt(std::max(0., 1. - (dx * dx + dy * dy) / (0.42 * 0.42)));
                break;
            }
            default: h = std::clamp(1.4 * (0.65 * noise(coarse, 8, u, v) + 0.35 * noise(fine, 16, u, v)) - 0.2, 0., 1.); break;
            }
            map.pixels[size_t(y) * N + x] = uint8_t(std::lround(255. * h));
        }
    return map;
}

SurfaceTextureJob::SurfaceTextureJob(const ModelVolume &volume, const Transform3d &to_world, HeightMap map, const SurfaceTextureParams &params)
    : source(volume), paint_options(paint_transfer_options(volume)), world(to_world), map(std::move(map)), params(params)
{}

SurfaceTextureResult SurfaceTextureJob::run(const std::function<bool()> &cancelled) const
{
    using Error = SurfaceTextureResult::Error;
    SurfaceTextureResult out;
    auto                 stop = [&out](Error error) {
        out       = {};
        out.error = error;
        return out;
    };
    const indexed_triangle_set &old = source.mesh();
    if (map.empty() || old.indices.empty() || params.edge <= 0. || params.tile <= 0.)
        return stop(Error::NothingInArea);
    if (its_num_open_edges(old) > 0)
        return stop(Error::OpenEdges);

    // Lengths and directions are those on the bed, the points stay in the coordinates of the mesh.
    const Matrix3d linear  = world.linear();
    const Matrix3d inverse = linear.inverse();
    const double   side    = linear.determinant() < 0. ? -1. : 1.;
    auto           normal  = [&linear, side](const indexed_triangle_set &its, size_t face) -> Vec3d { // length: twice the area
        const auto &f = its.indices[face];
        const Vec3d a = its.vertices[f[0]].cast<double>();
        return side * (linear * (its.vertices[f[1]].cast<double>() - a)).cross(linear * (its.vertices[f[2]].cast<double>() - a));
    };

    // 1. The triangles of the area. With paint this is only a first choice: all that have some of it.
    const PaintSource::Kind &colors  = source.kinds()[COLORS];
    std::vector<bool>        area(old.indices.size());
    bool                     any = false;
    for (size_t i = 0; i < area.size(); ++i) {
        const Vec3d n = normal(old, i);
        const bool  flat = std::abs(n.z()) > 0.999 * n.norm();
        area[i] = !(params.keep_flat_ends && flat) &&
                  (params.filament == 0 || (!colors.empty() && colors.root[i] >= 0 && share_of(colors, colors.root[i], params.filament) > 0.));
        any     = any || area[i];
    }
    if (!any)
        return stop(Error::NothingInArea);

    // 2. Small triangles, and the paint on them as long as the surface is where it was.
    out.its = old;
    std::vector<int> parents(old.indices.size());
    for (size_t i = 0; i < parents.size(); ++i)
        parents[i] = int(i);
    out.coarser = !subdivide(out.its, parents, area, linear, params.edge, params.max_triangles, cancelled);
    if (cancelled && cancelled())
        return stop(Error::Cancelled);
    out.paint = transfer_paint(source, out.its, &parents, paint_options);
    if (cancelled && cancelled())
        return stop(Error::Cancelled);

    // 3. The area itself.
    const size_t      num_points = out.its.vertices.size();
    std::vector<bool> textured(out.its.indices.size());
    any = false;
    if (params.filament == 0) {
        for (size_t i = 0; i < textured.size(); ++i)
            textured[i] = area[parents[i]];
        any = true;
    } else {
        PaintSet only;
        only[COLORS] = out.paint[COLORS];
        const PaintSource        painted(out.its, only);
        const PaintSource::Kind &kind = painted.kinds()[COLORS];
        for (size_t i = 0; i < textured.size(); ++i) {
            textured[i] = area[parents[i]] && !kind.empty() && kind.root[i] >= 0 && share_of(kind, kind.root[i], params.filament) > 0.5;
            any         = any || textured[i];
        }
    }
    if (!any)
        return stop(Error::NothingInArea);

    // 4. Directions of the points, only from the triangles of the area: else the relief leans outwards at its border.
    std::vector<Vec3d>                              directions(num_points, Vec3d::Zero());
    std::vector<double>                             distance(num_points, std::numeric_limits<double>::max()); // to the border
    using Step = std::pair<double, int>;
    std::priority_queue<Step, std::vector<Step>, std::greater<Step>> queue;
    double                                          lowest = std::numeric_limits<double>::max();
    std::vector<Vec3d>                              points(num_points);
    for (size_t i = 0; i < num_points; ++i) {
        points[i] = linear * out.its.vertices[i].cast<double>();
        lowest    = std::min(lowest, points[i].z());
    }
    for (size_t i = 0; i < textured.size(); ++i)
        for (int k = 0; k < 3; ++k) {
            const int p = out.its.indices[i][k];
            if (textured[i])
                directions[p] += normal(out.its, i);
            else if (distance[p] > 0.) {
                distance[p] = 0.;
                queue.emplace(0., p);
            }
        }

    // 5. How far each point is from the border, along the edges.
    if (params.fade > 0. && !queue.empty()) {
        std::vector<int> first(num_points + 1, 0), next(3 * textured.size());
        for (const auto &f : out.its.indices)
            for (int k = 0; k < 3; ++k)
                ++first[f[k] + 1];
        for (size_t i = 0; i < num_points; ++i)
            first[i + 1] += first[i];
        std::vector<int> fill(first.begin(), first.end() - 1);
        for (const auto &f : out.its.indices)
            for (int k = 0; k < 3; ++k)
                next[fill[f[k]]++] = f[(k + 1) % 3]; // closed mesh: each edge once from each end
        while (!queue.empty()) {
            const auto [d, p] = queue.top();
            queue.pop();
            if (d > distance[p] || d > params.fade)
                continue;
            for (int i = first[p]; i < first[p + 1]; ++i)
                if (const double to = d + (points[next[i]] - points[p]).norm(); to < distance[next[i]]) {
                    distance[next[i]] = to;
                    queue.emplace(to, next[i]);
                }
        }
    }

    // 6. Move them.
    const std::vector<stl_vertex> flat = out.its.vertices;
    std::vector<Vec3d>            before(textured.size());
    for (size_t i = 0; i < textured.size(); ++i)
        before[i] = normal(out.its, i);
    for (size_t i = 0; i < num_points; ++i) {
        const double length = directions[i].norm();
        if (distance[i] <= 0. || length < 1e-12)
            continue;
        const Vec3d n = directions[i] / length;
        double      h = sample(map, params, points[i], n);
        if (params.invert)
            h = 1. - h;
        if (params.fade > 0.)
            h *= std::min(1., distance[i] / params.fade);
        Vec3d moved = points[i] + params.depth * h * n;
        moved.z()   = std::max(moved.z(), lowest); // the part still stands on the bed
        out.its.vertices[i] = (flat[i].cast<double>() + inverse * (moved - points[i])).cast<float>();
    }

    // 7. Nearly no triangle may have turned round, else the relief is too deep for the shape.
    size_t turned = 0;
    for (size_t i = 0; i < textured.size(); ++i)
        turned += before[i].dot(normal(out.its, i)) < 0.;
    if (turned > textured.size() / 1000)
        return stop(Error::Folded);
    return out;
}

} // namespace Slic3r
