#include "PaintTransfer.hpp"

#include <algorithm>
#include <atomic>
#include <cassert>
#include <cmath>
#include <limits>
#include <optional>

#include <boost/container/small_vector.hpp>
#include <tbb/blocked_range.h>
#include <tbb/parallel_for.h>

#include "AABBTreeIndirect.hpp"
#include "Model.hpp"

namespace Slic3r {

namespace {

constexpr int MAX_STATE = int(EnforcerBlockerType::ExtruderMax);

int read_nibble(const std::vector<bool> &bits, size_t &i)
{
    if (i + 4 > bits.size())
        return -1;
    int n = 0;
    for (int k = 0; k < 4; ++k)
        n |= int(bits[i++]) << k;
    return n;
}

void write_nibble(std::vector<bool> &bits, int n)
{
    for (int k = 0; k < 4; ++k)
        bits.push_back((n >> k) & 1);
}

// same code as TriangleSelector::serialize()
void write_leaf(std::vector<bool> &bits, int state)
{
    if (state < 3) {
        write_nibble(bits, state << 2);
        return;
    }
    write_nibble(bits, 0b1100);
    for (state -= 3; state >= 15; state -= 15)
        write_nibble(bits, 15);
    write_nibble(bits, state);
}

// The children of a split triangle, same order and corners as TriangleSelector::perform_split().
template<class V> int split_children(const V (&t)[3], int sides, int special, V (&out)[4][3])
{
    using T = typename V::Scalar;
    const V &a = t[special], &b = t[(special + 1) % 3], &c = t[(special + 2) % 3];
    auto     mid = [](const V &x, const V &y) -> V { return T(0.5) * (x + y); };
    auto     set = [&out](int i, const V &x, const V &y, const V &z) {
        out[i][0] = x;
        out[i][1] = y;
        out[i][2] = z;
    };
    if (sides == 1) {
        const V m = mid(c, b);
        set(0, a, b, m);
        set(1, m, c, a);
        return 2;
    }
    if (sides == 2) {
        const V m1 = mid(b, a), m2 = mid(a, c);
        set(0, a, m1, m2);
        set(1, m1, b, m2);
        set(2, b, c, m2);
        return 3;
    }
    const V m01 = mid(b, a), m12 = mid(c, b), m20 = mid(a, c);
    set(0, a, m01, m20);
    set(1, m01, b, m12);
    set(2, m12, c, m20);
    set(3, m01, m12, m20);
    return 4;
}

double cross2(const Vec2d &a, const Vec2d &b) { return a.x() * b.y() - a.y() * b.x(); }

struct Leaf3
{
    Vec3f p[3];
    int   state;
};

// an old leaf in the plane of the new triangle, counter-clockwise
struct Leaf2
{
    Vec2d p[3];
    Vec2d lo, hi;
    int   state;
    bool  same_surface; // it lies in the new triangle, not above or below it
};

using StateAreas = boost::container::small_vector<std::pair<int, double>, 8>;

void add_area(StateAreas &areas, int state, double area)
{
    for (auto &[s, a] : areas)
        if (s == state) {
            a += area;
            return;
        }
    areas.emplace_back(state, area);
}

// Pieces thinner than this do not count, they are rounding of the cut.
constexpr double SLIVER = 0.0002;

// area that a counter-clockwise triangle and a leaf have in common
double common_area(const Vec2d (&t)[3], const Leaf2 &leaf)
{
    Vec2d buffer[2][10];
    int   n = 3, cur = 0;
    std::copy(leaf.p, leaf.p + 3, buffer[0]);
    for (int e = 0; e < 3; ++e) {
        const Vec2d &a = t[e], d = t[(e + 1) % 3] - t[e];
        const Vec2d *in  = buffer[cur];
        Vec2d       *out = buffer[1 - cur];
        int          m   = 0;
        Vec2d        prev      = in[n - 1];
        double       side_prev = cross2(d, prev - a);
        for (int i = 0; i < n; ++i) {
            const Vec2d  q    = in[i];
            const double side = cross2(d, q - a);
            if ((side_prev > 0 && side < 0) || (side_prev < 0 && side > 0))
                out[m++] = prev + (q - prev) * (side_prev / (side_prev - side));
            if (side >= 0)
                out[m++] = q;
            prev      = q;
            side_prev = side;
        }
        if (m < 3)
            return 0;
        n   = m;
        cur = 1 - cur;
    }
    const Vec2d *q    = buffer[cur];
    double       area = 0, length = 0;
    for (int i = 0; i < n; ++i) {
        const Vec2d &x = q[i], &y = q[(i + 1) % n];
        area += cross2(x - q[0], y - q[0]);
        length += (y - x).norm();
    }
    area *= 0.5;
    return area > SLIVER * length * 0.5 ? area : 0;
}

// how far a point is outside of a leaf, 0 or less inside
double distance_outside(const Leaf2 &leaf, const Vec2d &point)
{
    double out = -std::numeric_limits<double>::max();
    for (int e = 0; e < 3; ++e) {
        const Vec2d  d = leaf.p[(e + 1) % 3] - leaf.p[e];
        const double l = d.norm();
        out = std::max(out, l > 0. ? -cross2(d, point - leaf.p[e]) / l : (point - leaf.p[e]).norm());
    }
    return out;
}

// true if the leaf lies outside of one side of a counter-clockwise triangle
bool beside(const Vec2d (&t)[3], const Leaf2 &leaf)
{
    for (int e = 0; e < 3; ++e) {
        const Vec2d d = t[(e + 1) % 3] - t[e];
        if (cross2(d, leaf.p[0] - t[e]) <= 0 && cross2(d, leaf.p[1] - t[e]) <= 0 && cross2(d, leaf.p[2] - t[e]) <= 0)
            return true;
    }
    return false;
}

// Writes the tree of one new triangle. Where many old leaves meet, the children are written by several threads. That depends
// on the number of leaves only, so the result is the same for any number of threads.
class TreeWriter
{
public:
    // gap: places without an old surface are filled from next to them up to this size, larger ones stay unpainted
    TreeWriter(double min_edge, double gap, int max_nodes, std::atomic<int> &all_nodes, std::vector<bool> &bits)
        : m_min_edge(min_edge), m_gap(gap), m_max_nodes(max_nodes), m_all_nodes(all_nodes), m_bits(bits)
    {}

    double                          painted_area = 0.;
    bool                            any_state    = false; // something else than "not painted" was written
    std::array<bool, MAX_STATE + 1> used{};

    // Returns the state if the whole triangle has only one, or SPLIT. If all_nodes is more than max_nodes afterwards, the tree
    // is not complete.
    int write(const Vec2d (&t)[3], std::vector<const Leaf2 *> &&candidates)
    {
        m_leaves = std::move(candidates);
        const int state = this->run(t, 0, m_leaves.size());
        m_all_nodes += m_nodes;
        m_nodes  = 0;
        m_leaves = {};
        return state;
    }

private:
    static constexpr int    SPLIT  = -1;
    static constexpr size_t SHARED = 4096; // with more leaves than this the children are written by several threads

    int leaf(int state, double area)
    {
        write_leaf(m_bits, state);
        used[state] = true;
        if (state != 0) {
            painted_area += area;
            any_state = true;
        }
        return state;
    }

    // The candidates are m_leaves[first] to m_leaves[last - 1]. Returns the same as write().
    int run(const Vec2d (&t)[3], const size_t first, const size_t last)
    {
        if (++m_nodes == 1024) {
            m_all_nodes += m_nodes;
            m_nodes = 0;
        }
        if (m_all_nodes.load(std::memory_order_relaxed) > m_max_nodes)
            return SPLIT;
        const Vec2d  lo = t[0].cwiseMin(t[1]).cwiseMin(t[2]), hi = t[0].cwiseMax(t[1]).cwiseMax(t[2]);
        const double sides[3] = {(t[2] - t[1]).norm(), (t[0] - t[2]).norm(), (t[1] - t[0]).norm()}; // side i lies opposite of corner i
        const double area     = 0.5 * cross2(t[1] - t[0], t[2] - t[0]);

        // same rule as TriangleSelector::split_triangle()
        int num_split = 0, split = -1, keep = -1;
        for (int i = 0; i < 3; ++i)
            if (sides[i] > m_min_edge) {
                if (num_split++ == 0)
                    split = i;
            } else
                keep = i;

        // The leaves in this triangle go behind the others, for the children. Once two states are found it has to be split
        // anyway, so the rest is not measured any more.
        StateAreas areas;
        double     sum = 0;
        for (size_t i = first; i < last; ++i) {
            const Leaf2 *leaf = m_leaves[i];
            if (leaf->lo.x() > hi.x() || leaf->lo.y() > hi.y() || leaf->hi.x() < lo.x() || leaf->hi.y() < lo.y() || beside(t, *leaf))
                continue;
            if (num_split == 0 || areas.size() < 2) {
                const double a = common_area(t, *leaf);
                if (a <= 0)
                    continue;
                sum += a;
                add_area(areas, leaf->state, a);
            }
            m_leaves.push_back(leaf);
        }
        const size_t end = m_leaves.size();
        if ((num_split == 0 || areas.size() < 2) && std::max({sides[0], sides[1], sides[2]}) > m_gap &&
            area - sum > SLIVER * (sides[0] + sides[1] + sides[2]) + 1e-3 * area)
            add_area(areas, 0, area - sum);

        int state = SPLIT;
        if (areas.empty()) {
            // too thin to measure, or a gap: what is painted next to its centre
            const Vec2d  centre = (t[0] + t[1] + t[2]) / 3.;
            const Leaf2 *best   = nullptr;
            double       best_distance = m_gap;
            for (size_t i = first; i < last; ++i)
                if (const double d = distance_outside(*m_leaves[i], centre); d < best_distance) {
                    best_distance = d;
                    best          = m_leaves[i];
                }
            state = this->leaf(best ? best->state : 0, area);
        } else if (areas.size() == 1)
            state = this->leaf(areas.front().first, area);
        else if (num_split == 0)
            state = this->leaf(std::max_element(areas.begin(), areas.end(), [](auto &x, auto &y) { return x.second < y.second; })->first, area);
        else {
            const size_t first_bit = m_bits.size();
            const int    special   = num_split == 1 ? split : num_split == 2 ? keep : 0;
            write_nibble(m_bits, num_split | (special << 2));
            Vec2d     children[4][3];
            int       states[4];
            const int count = split_children(t, num_split, special, children);
            if (end - last > SHARED)
                this->run_shared(children, count, last, states);
            else
                for (int i = count - 1; i >= 0; --i) // stored in reverse order
                    states[i] = this->run(children[i], last, end);
            if (states[0] != SPLIT && std::all_of(states + 1, states + count, [&states](int other) { return other == states[0]; })) {
                // the other states were too small to be kept
                m_bits.resize(first_bit);
                write_leaf(m_bits, state = states[0]);
            }
        }
        m_leaves.resize(last);
        return state;
    }

    // Every child gets its own writer, they are joined in the order they are stored in.
    void run_shared(const Vec2d (&children)[4][3], int count, size_t first, int (&states)[4])
    {
        struct Child
        {
            std::vector<bool>         bits;
            std::optional<TreeWriter> writer;
        };
        std::array<Child, 4> parts;
        tbb::parallel_for(0, count, [&](int i) {
            TreeWriter &writer = parts[i].writer.emplace(m_min_edge, m_gap, m_max_nodes, m_all_nodes, parts[i].bits);
            states[i] = writer.write(children[i], std::vector<const Leaf2 *>(m_leaves.begin() + first, m_leaves.end()));
        });
        for (int i = count - 1; i >= 0; --i) {
            const TreeWriter &writer = *parts[i].writer;
            m_bits.insert(m_bits.end(), parts[i].bits.begin(), parts[i].bits.end());
            painted_area += writer.painted_area;
            any_state |= writer.any_state;
            for (size_t k = 0; k < used.size(); ++k)
                used[k] |= writer.used[k];
        }
    }

    const double               m_min_edge;
    const double               m_gap;
    const int                  m_max_nodes;
    std::atomic<int>          &m_all_nodes; // of all writers of this triangle, counted in steps
    int                        m_nodes = 0; // not in there yet
    std::vector<bool>         &m_bits;
    std::vector<const Leaf2 *> m_leaves;    // a stack: behind the candidates of a triangle those of its child
};

using FaceTree = AABBTreeIndirect::Tree3f;

// one kind of paint of the new mesh
class KindTransfer
{
public:
    KindTransfer(const PaintSource &source, const PaintSource::Kind &kind, const indexed_triangle_set &mesh, const std::vector<int> *parents,
                 const FaceTree &tree, const std::vector<int> &lost, const PaintTransferOptions &options)
        : m_old(source.mesh()), m_kind(kind), m_mesh(mesh), m_parents(parents), m_tree(tree), m_lost(lost), m_options(options)
        // with parents only the very same surface counts, see find_lost()
        , m_max_distance(parents ? 0.001 : options.max_distance), m_min_cos(parents ? 0.999 : std::cos(options.max_angle * PI / 180.))
        , m_fill_gaps(!parents && options.fill_gaps), m_mirrored(source.mirrored())
    {}

    // false: more detail than there is room for
    bool run(double min_edge, TriangleSelector::TriangleSplittingData &out, double &painted_area, bool &truncated) const;

private:
    struct Chunk
    {
        std::vector<TriangleSelector::TriangleBitStreamMapping> faces;
        std::vector<bool>                                       bits;
        std::array<bool, MAX_STATE + 1>                         used{};
        double                                                  painted_area = 0.;
        bool                                                    truncated    = false;
    };
    struct Scratch
    {
        std::vector<int>           old_faces;
        std::vector<Leaf3>         leaves3;
        std::vector<Leaf2>         leaves2;
        std::vector<const Leaf2 *> candidates;
        std::vector<bool>          bits;
    };

    void old_corners(int face, Vec3f (&t)[3]) const
    {
        for (int k = 0; k < 3; ++k)
            t[k] = m_old.vertices[m_old.indices[face][k]];
    }
    void   collect(int node, const Vec3f (&t)[3], const Vec3f &lo, const Vec3f &hi, std::vector<Leaf3> &out) const;
    void   mark_used(int node, std::array<bool, MAX_STATE + 1> &used) const;
    void   copy_face(int face, int old_face, double area, Chunk &chunk) const;
    size_t transfer_face(int face, double min_edge, Chunk &chunk, Scratch &scratch) const; // returns the number of nodes

    const indexed_triangle_set &m_old;
    const PaintSource::Kind    &m_kind;
    const indexed_triangle_set &m_mesh;
    const std::vector<int>     *m_parents;
    const FaceTree             &m_tree; // of all old triangles, with parents of m_lost
    const std::vector<int>     &m_lost;
    const PaintTransferOptions &m_options;
    const double                m_max_distance;
    const double                m_min_cos;
    const bool                  m_fill_gaps;
    const bool                  m_mirrored;
};

// the leaves whose box touches the box lo to hi
void KindTransfer::collect(int node, const Vec3f (&t)[3], const Vec3f &lo, const Vec3f &hi, std::vector<Leaf3> &out) const
{
    if ((t[0].cwiseMin(t[1]).cwiseMin(t[2]).array() > hi.array()).any() || (t[0].cwiseMax(t[1]).cwiseMax(t[2]).array() < lo.array()).any())
        return;
    if (node < 0 || m_kind.nodes[node].sides == 0) {
        out.push_back({{t[0], t[1], t[2]}, node < 0 ? 0 : int(m_kind.nodes[node].state)});
        return;
    }
    const PaintSource::Node &n = m_kind.nodes[node];
    Vec3f                    children[4][3];
    const int                count = split_children(t, n.sides, n.special, children);
    for (int i = 0; i < count; ++i)
        this->collect(n.child + i, children[i], lo, hi, out);
}

void KindTransfer::mark_used(int node, std::array<bool, MAX_STATE + 1> &used) const
{
    const PaintSource::Node &n = m_kind.nodes[node];
    if (n.sides == 0)
        used[n.state] = true;
    else
        for (int i = 0; i <= n.sides; ++i)
            this->mark_used(n.child + i, used);
}

// The triangle did not change: bit by bit.
void KindTransfer::copy_face(int face, int old_face, double area, Chunk &chunk) const
{
    chunk.faces.emplace_back(face, int(chunk.bits.size()));
    chunk.bits.insert(chunk.bits.end(), m_kind.bits.begin() + m_kind.first[old_face], m_kind.bits.begin() + m_kind.last[old_face]);
    this->mark_used(m_kind.root[old_face], chunk.used);
    chunk.painted_area += area * m_kind.painted_share(m_kind.root[old_face]);
}

size_t KindTransfer::transfer_face(int face, double min_edge, Chunk &chunk, Scratch &s) const
{
    Vec3f t[3];
    for (int k = 0; k < 3; ++k)
        t[k] = m_mesh.vertices[m_mesh.indices[face][k]];
    Vec3d        normal = (t[1] - t[0]).cast<double>().cross((t[2] - t[0]).cast<double>());
    const double length = normal.norm();
    Vec3f        q[3];

    s.old_faces.clear();
    const int  parent     = m_parents ? (*m_parents)[face] : -1;
    const bool has_parent = parent >= 0;
    if (m_parents && !has_parent && m_lost.empty())
        return 0;
    if (has_parent) {
        if (m_kind.root[parent] < 0)
            return 0;
        this->old_corners(parent, q);
        if (q[0] == t[0] && q[1] == t[1] && q[2] == t[2]) {
            this->copy_face(face, parent, 0.5 * length, chunk);
            return 0;
        }
        // The normal of the old triangle: a new one may be a needle without a usable normal.
        const Vec3d  n = (q[1] - q[0]).cast<double>().cross((q[2] - q[0]).cast<double>());
        const double l = n.norm();
        if (l < 1e-14)
            return 0;
        normal = n / l;
        s.old_faces.push_back(parent);
    } else {
        if (length > 1e-14)
            normal /= length;
        else if (m_fill_gaps)
            normal = Vec3d::UnitZ(); // has no area, but it is listed as painted or not all the same
        else
            return 0;
        if (m_options.old_normals) {
            size_t nearest = 0;
            Vec3f  point;
            AABBTreeIndirect::squared_distance_to_indexed_triangle_set(m_old.vertices, m_old.indices, m_tree, Vec3f((t[0] + t[1] + t[2]) / 3.f), nearest, point);
            if (nearest < m_old.indices.size()) {
                this->old_corners(int(nearest), q);
                const Vec3d n = (q[1] - q[0]).cast<double>().cross((q[2] - q[0]).cast<double>());
                if (const double l = n.norm(); l > 1e-14)
                    normal = (m_mirrored ? -1. : 1.) / l * n;
            }
        }
        const Vec3f margin = Vec3f::Constant(float(m_max_distance));
        const Eigen::AlignedBox<float, 3> box(t[0].cwiseMin(t[1]).cwiseMin(t[2]) - margin, t[0].cwiseMax(t[1]).cwiseMax(t[2]) + margin);
        bool painted = false;
        int  same    = -1;
        AABBTreeIndirect::traverse(m_tree, AABBTreeIndirect::intersecting(box), [&](const FaceTree::Node &node) {
            const int old_face = m_parents ? m_lost[node.idx] : int(node.idx);
            this->old_corners(old_face, q);
            const Vec3d  n = (q[1] - q[0]).cast<double>().cross((q[2] - q[0]).cast<double>());
            const double l = n.norm();
            if (l < 1e-14 || (m_mirrored ? -1. : 1.) * n.dot(normal) < m_min_cos * l)
                return true;
            if (std::max({(q[0] - t[0]).cwiseAbs().maxCoeff(), (q[1] - t[1]).cwiseAbs().maxCoeff(), (q[2] - t[2]).cwiseAbs().maxCoeff()}) <= float(EPSILON)) {
                same = old_face;
                return false;
            }
            s.old_faces.push_back(old_face);
            painted |= m_kind.root[old_face] >= 0;
            return true;
        });
        if (same >= 0) {
            if (m_kind.root[same] >= 0)
                this->copy_face(face, same, 0.5 * length, chunk);
            return 0;
        }
        if (!painted && !(m_fill_gaps && s.old_faces.empty()))
            return 0;
    }

    double reach = has_parent ? 0.001 : m_max_distance;
    auto   collect_all = [&]() {
        const Vec3f margin = Vec3f::Constant(float(reach));
        const Vec3f lo = t[0].cwiseMin(t[1]).cwiseMin(t[2]) - margin, hi = t[0].cwiseMax(t[1]).cwiseMax(t[2]) + margin;
        s.leaves3.clear();
        for (int old_face : s.old_faces) {
            this->old_corners(old_face, q);
            this->collect(m_kind.root[old_face], q, lo, hi, s.leaves3);
        }
    };
    collect_all();

    // everything into the plane of the triangle, turned so that it is counter-clockwise
    const Vec3d origin = t[0].cast<double>();
    const Vec3d u      = normal.unitOrthogonal();
    Vec3d       v      = normal.cross(u);
    auto        project = [&origin, &u, &v](const Vec3f &p) {
        const Vec3d d = p.cast<double>() - origin;
        return Vec2d(d.dot(u), d.dot(v));
    };
    Vec2d corners[3] = {project(t[0]), project(t[1]), project(t[2])};
    if (cross2(corners[1] - corners[0], corners[2] - corners[0]) < 0) {
        v = -v;
        for (Vec2d &c : corners)
            c.y() = -c.y();
    }

    constexpr double SAME_SURFACE = 0.02;
    bool             all_same     = true;
    auto             flatten      = [&]() {
        s.leaves2.clear();
        for (const Leaf3 &leaf : s.leaves3) {
            Leaf2 l;
            l.same_surface = true;
            if (!has_parent) {
                double lowest = std::numeric_limits<double>::max(), highest = -lowest;
                for (const Vec3f &p : leaf.p) {
                    const double d = (p.cast<double>() - origin).dot(normal);
                    lowest         = std::min(lowest, d);
                    highest        = std::max(highest, d);
                }
                if (lowest > reach || highest < -reach)
                    continue;
                l.same_surface = lowest <= SAME_SURFACE && highest >= -SAME_SURFACE;
                all_same &= l.same_surface;
            }
            for (int k = 0; k < 3; ++k)
                l.p[k] = project(leaf.p[k]);
            if (cross2(l.p[1] - l.p[0], l.p[2] - l.p[0]) < 0)
                std::swap(l.p[1], l.p[2]);
            l.lo    = l.p[0].cwiseMin(l.p[1]).cwiseMin(l.p[2]);
            l.hi    = l.p[0].cwiseMax(l.p[1]).cwiseMax(l.p[2]);
            l.state = leaf.state;
            s.leaves2.push_back(l);
        }
    };
    flatten();
    if (s.leaves2.empty() && !has_parent && m_fill_gaps) {
        // nothing in reach: the nearest old triangle, whatever its direction
        size_t nearest = 0;
        Vec3f  point;
        AABBTreeIndirect::squared_distance_to_indexed_triangle_set(m_old.vertices, m_old.indices, m_tree, Vec3f((t[0] + t[1] + t[2]) / 3.f), nearest, point);
        if (nearest >= m_kind.root.size() || m_kind.root[nearest] < 0)
            return 0;
        s.old_faces.assign(1, int(nearest));
        reach = 1e6;
        collect_all();
        flatten();
    }
    // Where the surface did not move, what lies above or below it does not count.
    bool only_same = false;
    if (!all_same) {
        double covered = 0;
        for (const Leaf2 &l : s.leaves2)
            if (l.same_surface)
                covered += common_area(corners, l);
        only_same = covered >= 0.5 * length * (1. - 1e-3);
    }
    s.candidates.clear();
    for (const Leaf2 &l : s.leaves2)
        if (l.same_surface || !only_same)
            s.candidates.push_back(&l);

    // Very detailed triangles, as painted letters on a sign: the size the brush leaves is enough, for half the time and data.
    constexpr size_t MANY_LEAVES = 100000;
    if (s.candidates.size() > MANY_LEAVES)
        min_edge *= 2.;

    const double gap   = has_parent || m_fill_gaps ? std::numeric_limits<double>::max() : m_parents ? min_edge : m_max_distance;
    size_t       nodes = 0;
    for (;; min_edge *= 2.) {
        s.bits.clear();
        std::atomic<int> all_nodes{0};
        TreeWriter       writer(min_edge, gap, m_options.max_nodes_per_face, all_nodes, s.bits);
        writer.write(corners, std::vector<const Leaf2 *>(s.candidates));
        if (all_nodes > m_options.max_nodes_per_face) {
            nodes += m_options.max_nodes_per_face; // how far each thread got does not count
            chunk.truncated = true;
            continue;
        }
        nodes += all_nodes;
        // an unpainted triangle has no entry
        if (writer.any_state) {
            chunk.faces.emplace_back(face, int(chunk.bits.size()));
            chunk.bits.insert(chunk.bits.end(), s.bits.begin(), s.bits.end());
            for (size_t i = 0; i < writer.used.size(); ++i)
                chunk.used[i] |= writer.used[i];
            chunk.painted_area += writer.painted_area;
        }
        return nodes;
    }
}

bool KindTransfer::run(double min_edge, TriangleSelector::TriangleSplittingData &out, double &painted_area, bool &truncated) const
{
    // Fixed pieces of work, joined in their order: the result does not depend on the number of threads.
    constexpr size_t FACES     = 256;
    constexpr size_t MAX_NODES = 40000000;
    constexpr size_t MAX_BITS  = 1500000000; // the first bit of a triangle is stored as int

    const size_t        num_faces = m_mesh.indices.size();
    std::vector<Chunk>  chunks((num_faces + FACES - 1) / FACES);
    std::atomic<size_t> nodes{0};
    tbb::parallel_for(tbb::blocked_range<size_t>(0, chunks.size(), 1), [&](const tbb::blocked_range<size_t> &range) {
        Scratch scratch;
        for (size_t c = range.begin(); c < range.end(); ++c) {
            if (m_options.throw_on_cancel)
                m_options.throw_on_cancel();
            for (size_t face = c * FACES; face < std::min(num_faces, (c + 1) * FACES) && nodes <= MAX_NODES; ++face)
                if (const size_t added = this->transfer_face(int(face), min_edge, chunks[c], scratch); added > 0)
                    nodes += added;
        }
    });

    size_t num_painted = 0, num_bits = 0;
    for (const Chunk &chunk : chunks) {
        num_painted += chunk.faces.size();
        num_bits += chunk.bits.size();
    }
    out = {};
    painted_area = 0.;
    if (nodes > MAX_NODES || num_bits > MAX_BITS)
        return false;
    out.triangles_to_split.reserve(num_painted);
    out.bitstream.reserve(num_bits);
    for (Chunk &chunk : chunks) {
        const int offset = int(out.bitstream.size());
        for (const auto &face : chunk.faces)
            out.triangles_to_split.emplace_back(face.triangle_idx, face.bitstream_start_idx + offset);
        out.bitstream.insert(out.bitstream.end(), chunk.bits.begin(), chunk.bits.end());
        for (size_t i = 0; i < chunk.used.size(); ++i)
            if (chunk.used[i])
                out.used_states[i] = true;
        painted_area += chunk.painted_area;
        truncated |= chunk.truncated;
        chunk = Chunk();
    }
    return true;
}

// A face that lies exactly in the plane of a cut is left out by cut_mesh(), and the cap that takes its place has no parent.
// These are such painted triangles: no parent of any new one, and next to new ones without parent. For a cut that box is flat.
std::vector<int> find_lost(const PaintSource &source, const indexed_triangle_set &mesh, const std::vector<int> &parents)
{
    const indexed_triangle_set       &old = source.mesh();
    std::vector<bool>                 is_parent(old.indices.size());
    Eigen::AlignedBox<float, 3>       box;
    for (size_t face = 0; face < parents.size(); ++face)
        if (parents[face] >= 0)
            is_parent[parents[face]] = true;
        else
            for (int k = 0; k < 3; ++k)
                box.extend(mesh.vertices[mesh.indices[face][k]]);
    std::vector<int> lost;
    if (box.isEmpty())
        return lost;
    box.min() -= Vec3f::Constant(float(EPSILON));
    box.max() += Vec3f::Constant(float(EPSILON));
    for (size_t face = 0; face < old.indices.size(); ++face) {
        const auto &f = old.indices[face];
        if (!is_parent[face] && box.contains(old.vertices[f[0]]) && box.contains(old.vertices[f[1]]) && box.contains(old.vertices[f[2]]) &&
            std::any_of(source.kinds().begin(), source.kinds().end(), [face](const PaintSource::Kind &kind) { return !kind.empty() && kind.root[face] >= 0; }))
            lost.push_back(int(face));
    }
    return lost;
}

double face_area(const indexed_triangle_set &its, size_t face)
{
    const auto &f = its.indices[face];
    const Vec3d a = its.vertices[f[0]].cast<double>();
    return 0.5 * (its.vertices[f[1]].cast<double>() - a).cross(its.vertices[f[2]].cast<double>() - a).norm();
}

// Volume: ModelVolume or const ModelVolume
template<class Volume> auto annotations(Volume &volume)
{
    std::array<decltype(&volume.supported_facets), PAINT_KINDS> out{&volume.supported_facets, &volume.seam_facets, &volume.mmu_segmentation_facets,
                                                                    &volume.fuzzy_skin_facets};
    for (size_t i = FIRST_TEXTURE_PAINT; i < PAINT_KINDS; ++i)
        out[i] = &volume.texture_displacement_facet(int(i - FIRST_TEXTURE_PAINT));
    return out;
}

// The share of the painted area that arrives on `mesh`, 1 if there is none.
double try_transfer(const PaintSource &source, const indexed_triangle_set &mesh, const PaintTransferOptions &options, PaintSet &paint)
{
    PaintTransferStats stats;
    paint = transfer_paint(source, mesh, nullptr, options, &stats);
    double before = 0., after = 0.;
    for (size_t i = 0; i < paint.size(); ++i) {
        before += stats.area_before[i];
        after += std::min(stats.area_after[i], stats.area_before[i]);
    }
    return before > 0. ? after / before : 1.;
}

double largest_scale(const Transform3d &matrix) { return matrix.linear().colwise().norm().maxCoeff(); }

} // namespace

// Reads the tree of one triangle. False if the data is damaged.
bool PaintSource::Kind::parse(size_t &bit, int node, int depth)
{
    const int code = read_nibble(bits, bit);
    if (code < 0 || depth > 64)
        return false;
    const int sides = code & 3;
    if (sides == 0) {
        int state = code >> 2;
        if (state == 3) {
            int next;
            while ((next = read_nibble(bits, bit)) == 15)
                state += 15;
            if (next < 0)
                return false;
            state += next;
        }
        if (state > MAX_STATE)
            return false;
        nodes[node] = {-1, int16_t(state), 0, 0};
        return true;
    }
    const int special = sides == 3 ? 0 : code >> 2;
    if (special > 2)
        return false;
    const int child = int(nodes.size());
    nodes.resize(child + sides + 1);
    nodes[node] = {child, 0, uint8_t(sides), uint8_t(special)};
    for (int i = sides; i >= 0; --i) // stored in reverse order
        if (!this->parse(bit, child + i, depth + 1))
            return false;
    return true;
}

double PaintSource::Kind::painted_share(int node) const
{
    const Node &n = nodes[node];
    switch (n.sides) {
    case 0: return n.state == 0 ? 0. : 1.;
    case 1: return 0.5 * (this->painted_share(n.child) + this->painted_share(n.child + 1));
    case 2: return 0.25 * (this->painted_share(n.child) + this->painted_share(n.child + 1)) + 0.5 * this->painted_share(n.child + 2);
    default: {
        double sum = 0.;
        for (int i = 0; i < 4; ++i)
            sum += this->painted_share(n.child + i);
        return 0.25 * sum;
    }
    }
}

PaintSource::PaintSource(const ModelVolume &volume, const Transform3d &to_common)
    : m_mesh(volume.mesh().its), m_mirrored(to_common.linear().determinant() < 0.)
{
    its_transform(m_mesh, to_common);
    std::array<const TriangleSelector::TriangleSplittingData *, PAINT_KINDS> paint;
    const auto                                                              source = annotations(volume);
    for (size_t i = 0; i < PAINT_KINDS; ++i)
        paint[i] = &source[i]->get_data();
    this->load(paint);
}

PaintSource::PaintSource(indexed_triangle_set mesh, const PaintSet &paint) : m_mesh(std::move(mesh))
{
    std::array<const TriangleSelector::TriangleSplittingData *, PAINT_KINDS> pointers;
    for (size_t i = 0; i < PAINT_KINDS; ++i)
        pointers[i] = &paint[i];
    this->load(pointers);
}

void PaintSource::load(const std::array<const TriangleSelector::TriangleSplittingData *, PAINT_KINDS> &paint)
{
    for (size_t i = 0; i < paint.size(); ++i) {
        const TriangleSelector::TriangleSplittingData &data = *paint[i];
        if (data.triangles_to_split.empty())
            continue;
        Kind        &kind      = m_kinds[i];
        const size_t num_faces = m_mesh.indices.size();
        kind.root.assign(num_faces, -1);
        kind.first.assign(num_faces, -1);
        kind.last.assign(num_faces, -1);
        kind.bits = data.bitstream;
        kind.nodes.reserve(data.bitstream.size() / 4 + 1);
        for (const auto &face : data.triangles_to_split) {
            if (face.triangle_idx < 0 || size_t(face.triangle_idx) >= num_faces || face.bitstream_start_idx < 0)
                continue;
            const int root = int(kind.nodes.size());
            size_t    bit  = size_t(face.bitstream_start_idx);
            kind.nodes.emplace_back();
            if (kind.parse(bit, root, 0)) {
                kind.root[face.triangle_idx]  = root;
                kind.first[face.triangle_idx] = face.bitstream_start_idx;
                kind.last[face.triangle_idx]  = int(bit);
            } else
                kind.nodes.resize(root);
        }
    }
}

bool PaintSource::empty() const
{
    return std::all_of(m_kinds.begin(), m_kinds.end(), [](const Kind &kind) { return kind.empty(); });
}

void PaintSource::translate(const Vec3f &shift)
{
    for (stl_vertex &v : m_mesh.vertices)
        v += shift;
}

bool has_paint(const ModelVolume &volume)
{
    const auto kinds = annotations(volume);
    return std::any_of(kinds.begin(), kinds.end(), [](const FacetsAnnotation *kind) { return !kind->empty(); });
}

PaintSet transfer_paint(const PaintSource &source, const indexed_triangle_set &mesh, const std::vector<int> *parents,
                        const PaintTransferOptions &options, PaintTransferStats *stats)
{
    PaintSet           out;
    PaintTransferStats sums;
    if (stats)
        *stats = sums;
    if (source.empty() || mesh.indices.empty())
        return out;
    assert(parents == nullptr || parents->size() == mesh.indices.size());
    if (parents != nullptr && parents->size() != mesh.indices.size())
        return out;

    FaceTree         tree;
    std::vector<int> lost;
    if (parents == nullptr)
        tree = AABBTreeIndirect::build_aabb_tree_over_indexed_triangle_set(source.mesh().vertices, source.mesh().indices);
    else if (lost = find_lost(source, mesh, *parents); !lost.empty()) {
        std::vector<stl_triangle_vertex_indices> faces;
        for (int face : lost)
            faces.push_back(source.mesh().indices[face]);
        tree = AABBTreeIndirect::build_aabb_tree_over_indexed_triangle_set(source.mesh().vertices, faces);
    }

    for (size_t i = 0; i < out.size(); ++i) {
        const PaintSource::Kind &kind = source.kinds()[i];
        if (kind.empty())
            continue;
        for (size_t face = 0; stats != nullptr && face < kind.root.size(); ++face)
            if (kind.root[face] >= 0)
                sums.area_before[i] += face_area(source.mesh(), face) * kind.painted_share(kind.root[face]);
        const KindTransfer transfer(source, kind, mesh, parents, tree, lost, options);
        double             min_edge = options.min_edge;
        // Too much detail for the memory: coarser, and in the end not at all.
        for (int attempt = 0; attempt < 5 && !transfer.run(min_edge, out[i], sums.area_after[i], sums.truncated); ++attempt) {
            sums.truncated = true;
            min_edge *= 2.;
        }
    }
    if (stats)
        *stats = sums;
    return out;
}

PaintSet transfer_paint_to_relief(const PaintSource &source, const indexed_triangle_set &relief, PaintTransferOptions options, PaintTransferStats *stats)
{
    if (stats)
        *stats = {};
    if (source.empty() || source.mesh().indices.empty() || relief.indices.empty())
        return {};
    // Back onto the old surface. What the texture did not move stays exactly where it is, so its paint is copied bit by bit.
    const indexed_triangle_set &old  = source.mesh();
    const FaceTree              tree = AABBTreeIndirect::build_aabb_tree_over_indexed_triangle_set(old.vertices, old.indices);
    indexed_triangle_set        flat = relief;
    tbb::parallel_for(tbb::blocked_range<size_t>(0, flat.vertices.size(), 1024), [&](const tbb::blocked_range<size_t> &range) {
        if (options.throw_on_cancel)
            options.throw_on_cancel();
        for (size_t i = range.begin(); i < range.end(); ++i) {
            size_t       face = 0;
            Vec3f        point;
            const double distance2 = AABBTreeIndirect::squared_distance_to_indexed_triangle_set(old.vertices, old.indices, tree, flat.vertices[i], face, point);
            if (distance2 > EPSILON * EPSILON)
                flat.vertices[i] = point;
        }
    });
    options.max_angle   = 60.; // a triangle of the relief may reach around an edge of the model
    options.fill_gaps   = true;
    options.old_normals = true;
    return transfer_paint(source, flat, nullptr, options, stats);
}

PaintTransferOptions paint_transfer_options(const ModelVolume &volume)
{
    Transform3d matrix = volume.get_matrix();
    if (const ModelObject *object = volume.get_object(); object != nullptr && !object->instances.empty())
        matrix = object->instances.front()->get_matrix() * matrix;
    PaintTransferOptions options;
    if (const double scale = largest_scale(matrix); scale > 0. && std::isfinite(scale)) {
        options.min_edge /= scale;
        options.max_distance /= scale;
    }
    return options;
}

void apply_paint(ModelVolume &volume, PaintSet &&paint)
{
    const auto to = annotations(volume);
    for (size_t i = 0; i < paint.size(); ++i)
        to[i]->set_data(std::move(paint[i]));
}

void copy_texture_layers(const ModelVolume &from, ModelVolume &to)
{
    to.texture_displacement_layers  = from.texture_displacement_layers;
    to.texture_displacement_options = from.texture_displacement_options;
}

bool same_texture_layers(const ModelVolume &a, const ModelVolume &b)
{
    return std::equal(a.texture_displacement_layers.begin(), a.texture_displacement_layers.end(), b.texture_displacement_layers.begin(),
                      b.texture_displacement_layers.end(), [](const TextureDisplacementLayer &x, const TextureDisplacementLayer &y) {
                          return x.slot == y.slot && x.projection_method == y.projection_method && x.depth_mm == y.depth_mm &&
                                 x.tiling_scale == y.tiling_scale && x.rotation_deg == y.rotation_deg && x.invert == y.invert &&
                                 (x.image_data == y.image_data || (x.image_data && y.image_data && *x.image_data == *y.image_data));
                      });
}

void append_paint(TriangleSelector::TriangleSplittingData &to, const TriangleSelector::TriangleSplittingData &from, int first_face)
{
    if (from.triangles_to_split.empty())
        return;
    const int first_bit = int(to.bitstream.size());
    to.triangles_to_split.reserve(to.triangles_to_split.size() + from.triangles_to_split.size());
    for (const auto &face : from.triangles_to_split)
        to.triangles_to_split.emplace_back(face.triangle_idx + first_face, face.bitstream_start_idx + first_bit);
    to.bitstream.insert(to.bitstream.end(), from.bitstream.begin(), from.bitstream.end());
    for (size_t i = 0; i < std::min(to.used_states.size(), from.used_states.size()); ++i)
        if (from.used_states[i])
            to.used_states[i] = true;
}

void append_paint(PaintSet &to, const ModelVolume &from, int first_face, bool textures)
{
    const auto source = annotations(from);
    for (size_t i = 0; i < (textures ? PAINT_KINDS : FIRST_TEXTURE_PAINT); ++i)
        append_paint(to[i], source[i]->get_data(), first_face);
}

double carry_paint_over(const ModelVolume &from, ModelVolume &to)
{
    if (to.texture_displacement_layers.empty())
        copy_texture_layers(from, to);
    if (!has_paint(from) || to.mesh().empty())
        return 1.;
    PaintSource source(from, to.get_matrix().inverse() * from.get_matrix());
    const auto  target = annotations(to);
    for (size_t i = 0; i < target.size(); ++i)
        if (!target[i]->empty())
            source.drop(i);
    if (source.empty())
        return 1.;

    const PaintTransferOptions options = paint_transfer_options(to);
    PaintSet                   paint;
    double                     found = try_transfer(source, to.mesh().its, options, paint);
    if (found < 0.98) {
        // A file that was exported at another place, or with other units: the matrices say nothing about the shift. Only for a
        // model of the same size: if it got shorter or longer, the centre moved and the paint would move with it.
        auto box = [](const indexed_triangle_set &its) {
            Eigen::AlignedBox<float, 3> out;
            for (const stl_vertex &v : its.vertices)
                out.extend(v);
            return out;
        };
        const Eigen::AlignedBox<float, 3> before = box(source.mesh()), after = box(to.mesh().its);
        const Vec3f                       shift  = after.center() - before.center();
        if (shift.norm() > float(EPSILON) && (after.sizes() - before.sizes()).cwiseAbs().maxCoeff() <= float(options.max_distance)) {
            source.translate(shift);
            PaintSet second;
            if (const double share = try_transfer(source, to.mesh().its, options, second); share > found) {
                found = share;
                paint = std::move(second);
            }
        }
    }
    for (size_t i = 0; i < target.size(); ++i)
        if (!paint[i].triangles_to_split.empty())
            target[i]->set_data(std::move(paint[i]));
    return found;
}

double carry_paint_to_simplified(const PaintSource &source, ModelVolume &volume)
{
    PaintTransferOptions options = paint_transfer_options(volume);
    options.max_angle            = 60.; // details that were removed had steeper sides
    options.fill_gaps            = true;
    PaintSet paint;
    double   found = try_transfer(source, volume.mesh().its, options, paint);
    // Coarser: up to 1 and 3 mm away
    for (double factor : {10. / 3., 3.}) {
        if (found >= 0.995)
            break;
        options.max_distance *= factor;
        PaintSet further;
        if (const double share = try_transfer(source, volume.mesh().its, options, further); share > found) {
            found = share;
            paint = std::move(further);
        }
    }
    apply_paint(volume, std::move(paint));
    return found;
}

} // namespace Slic3r
