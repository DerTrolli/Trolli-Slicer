#include "GradientField.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <set>

#include "MixedGradient.hpp"
#include "Model.hpp"

namespace Slic3r {

namespace {

unsigned int own_filament(const ModelVolume &volume) { return unsigned(std::max(volume.extruder_id(), 1)); }

// painted with this filament somewhere, or assigned to it
bool prints_in(const ModelVolume &volume, unsigned int filament)
{
    if (own_filament(volume) == filament)
        return true;
    const auto &used = volume.mmu_segmentation_facets.get_data().used_states;
    return !volume.mmu_segmentation_facets.empty() && size_t(filament) < used.size() && used[filament];
}

// A gradient is a set of planes, so its direction is a plane normal and maps with the inverse transpose.
std::optional<Vec3d> map_direction(const Matrix3d &linear, const Vec3d &direction)
{
    if (std::abs(linear.determinant()) < 1e-12)
        return std::nullopt;
    const Vec3d mapped = linear.inverse().transpose() * direction;
    const double length = mapped.norm();
    if (!std::isfinite(length) || length < 1e-12)
        return std::nullopt;
    return Vec3d(mapped / length);
}

} // namespace

std::vector<std::vector<Vec3f>> gradient_points(const ModelVolume &volume, const std::vector<unsigned int> &filaments)
{
    std::vector<std::vector<Vec3f>> points(filaments.size());
    if (!volume.is_model_part())
        return points;
    const unsigned int own = own_filament(volume);

    if (volume.mmu_segmentation_facets.empty()) {
        for (size_t i = 0; i < filaments.size(); ++i)
            if (filaments[i] == own) {
                // the hull has the same outermost points as the mesh, and far fewer of them
                const bool has_hull = volume.get_convex_hull_shared_ptr() != nullptr && !volume.get_convex_hull().empty();
                points[i] = has_hull ? volume.get_convex_hull().its.vertices : volume.mesh().its.vertices;
            }
        return points;
    }

    // One mesh per paint state, state 0 is the unpainted rest. Its vertices are the ones its facets use, no others.
    std::vector<indexed_triangle_set> per_state;
    volume.mmu_segmentation_facets.get_facets(volume, per_state);
    for (size_t i = 0; i < filaments.size(); ++i) {
        if (filaments[i] < per_state.size() && filaments[i] > 0)
            points[i] = per_state[filaments[i]].vertices;
        if (filaments[i] == own && !per_state.empty())
            points[i].insert(points[i].end(), per_state.front().vertices.begin(), per_state.front().vertices.end());
    }
    return points;
}

GradientPieces gradient_pieces(const ModelVolume &volume, unsigned int filament)
{
    GradientPieces out;
    if (!volume.is_model_part() || !prints_in(volume, filament))
        return out;
    if (own_filament(volume) == filament) {
        std::vector<std::vector<Vec3f>> points = gradient_points(volume, {filament});
        if (!points.front().empty()) {
            out.assigned = true;
            out.pieces.emplace_back();
            out.pieces.back().vertices = std::move(points.front());
        }
        return out;
    }
    out.pieces = volume.mmu_segmentation_facets.get_connected_facets(volume, EnforcerBlockerType(filament));
    return out;
}

// The way a flat patch runs, if it is at least `shortest` long: along the axis of its part on which it is longest, so that it
// turns with the model. If the axes are about equal the first one counts: a square top face runs from left to right.
static std::optional<GradientLine> flat_line(const indexed_triangle_set &patch, const Transform3d &trafo, const Vec3d &normal, double shortest)
{
    // A low stripe around a wall is short along the gradient as well, but not flat against it.
    double facing = 0., all = 0.;
    for (const auto &facet : patch.indices) {
        const Vec3d a = trafo * patch.vertices[facet(0)].cast<double>(), b = trafo * patch.vertices[facet(1)].cast<double>(),
                    c = trafo * patch.vertices[facet(2)].cast<double>();
        const Vec3d cross = (b - a).cross(c - a);
        facing += std::abs(cross.dot(normal));
        all += cross.norm();
    }
    if (facing <= 0.9 * all)
        return std::nullopt;
    const std::vector<Vec3f> &points = patch.vertices;
    std::optional<GradientLine> best;
    for (int axis = 0; axis < 3; ++axis) {
        Vec3d along = trafo.linear() * Vec3d::Unit(axis);
        const double length = along.norm();
        if (length < 1e-9)
            continue;
        along = along / length;
        along -= normal * normal.dot(along);
        if (along.norm() < 0.5) // stands on the patch
            continue;
        along.normalize();
        GradientLine line;
        line.lo = std::numeric_limits<double>::max();
        line.hi = std::numeric_limits<double>::lowest();
        for (const Vec3f &point : points) {
            const double at = along.dot(trafo * point.cast<double>());
            line.lo = std::min(line.lo, at);
            line.hi = std::max(line.hi, at);
        }
        if (line.hi - line.lo >= shortest - 1e-3 && (!best || line.hi - line.lo > 1.1 * (best->hi - best->lo))) {
            line.direction = along;
            best           = std::move(line);
        }
    }
    return best;
}

std::vector<GradientLine> gradient_lines(const std::vector<GradientPieces> &parts, const std::vector<Transform3d> &trafos, const Vec3d &direction)
{
    std::vector<const GradientPieces*> pointers;
    for (const GradientPieces &part : parts)
        pointers.emplace_back(&part);
    return gradient_lines(pointers, trafos, direction);
}

std::vector<GradientLine> gradient_lines(const std::vector<const GradientPieces*> &parts, const std::vector<Transform3d> &trafos, const Vec3d &direction)
{
    constexpr double SPECK = 1.; // mm
    constexpr double FLAT  = 6.; // mm, the shortest flat patch that runs by itself

    std::vector<GradientLine> lines;
    std::vector<GradientLine> specks;
    GradientLine              assigned;
    assigned.lo = std::numeric_limits<double>::max();
    assigned.hi = std::numeric_limits<double>::lowest();
    size_t num_points = 0;
    for (size_t part = 0; part < parts.size(); ++part) {
        const Vec3d  along  = trafos[part].linear().transpose() * direction;
        const double offset = direction.dot(trafos[part].translation());
        for (size_t piece = 0; piece < parts[part]->pieces.size(); ++piece) {
            const std::vector<Vec3f> &points = parts[part]->pieces[piece].vertices;
            if (points.empty())
                continue;
            num_points += points.size();
            GradientLine  own;
            GradientLine &line = parts[part]->assigned ? assigned : own;
            if (!parts[part]->assigned) {
                own.lo = std::numeric_limits<double>::max();
                own.hi = std::numeric_limits<double>::lowest();
            }
            for (const Vec3f &point : points) {
                const double at = along.dot(point.cast<double>()) + offset;
                line.lo = std::min(line.lo, at);
                line.hi = std::max(line.hi, at);
            }
            line.pieces.emplace_back(part, piece);
            if (!parts[part]->assigned)
                (own.hi - own.lo < SPECK ? specks : lines).emplace_back(std::move(own));
        }
    }
    // Flat patches first leave the specks. With too many lines they count as before, along the direction of the gradient.
    std::vector<GradientLine> flat, rest;
    for (const GradientLine &speck : specks) {
        const auto [part, piece] = speck.pieces.front();
        if (std::optional<GradientLine> line = flat_line(parts[part]->pieces[piece], trafos[part], direction, FLAT)) {
            line->pieces = speck.pieces;
            flat.emplace_back(std::move(*line));
        } else
            rest.emplace_back(speck);
    }
    if (!flat.empty() && lines.size() + (assigned.pieces.empty() ? 0 : 1) + flat.size() <= MAX_GRADIENT_LINES) {
        specks = std::move(rest);
        lines.insert(lines.end(), std::make_move_iterator(flat.begin()), std::make_move_iterator(flat.end()));
    }
    if (!assigned.pieces.empty())
        lines.insert(lines.begin(), std::move(assigned));

    // Nothing long enough for a gradient, or far too much: one range for all of it.
    if (lines.empty() || lines.size() > MAX_GRADIENT_LINES) {
        lines.insert(lines.end(), std::make_move_iterator(specks.begin()), std::make_move_iterator(specks.end()));
        for (size_t i = 1; i < lines.size(); ++i) {
            lines.front().lo = std::min(lines.front().lo, lines[i].lo);
            lines.front().hi = std::max(lines.front().hi, lines[i].hi);
            append(lines.front().pieces, std::move(lines[i].pieces));
        }
        if (lines.size() > 1)
            lines.resize(1);
        return lines;
    }
    if (lines.size() == 1) {
        for (GradientLine &speck : specks)
            append(lines.front().pieces, std::move(speck.pieces));
        return lines;
    }

    // every speck to the line with the nearest point; not every point counts when there are very many
    const size_t                    step = 1 + num_points * specks.size() / 20000000;
    std::vector<std::vector<Vec3d>> points_of(lines.size());
    if (!specks.empty())
        for (size_t i = 0; i < lines.size(); ++i)
            for (const auto &[part, piece] : lines[i].pieces) {
                const std::vector<Vec3f> &points = parts[part]->pieces[piece].vertices;
                for (size_t k = 0; k < points.size(); k += step)
                    points_of[i].emplace_back(trafos[part] * points[k].cast<double>());
            }
    for (GradientLine &speck : specks) {
        const auto [part, piece] = speck.pieces.front();
        const Vec3d at           = trafos[part] * parts[part]->pieces[piece].vertices.front().cast<double>();
        size_t      nearest      = 0;
        double      distance     = std::numeric_limits<double>::max();
        for (size_t i = 0; i < points_of.size(); ++i)
            for (const Vec3d &point : points_of[i])
                if (const double d = (point - at).squaredNorm(); d < distance) {
                    distance = d;
                    nearest  = i;
                }
        append(lines[nearest].pieces, std::move(speck.pieces));
    }
    return lines;
}

std::optional<std::pair<double, double>> gradient_extent(const ModelObject &object, const Transform3d &trafo, unsigned int filament,
                                                         const Vec3d &direction)
{
    double lo = std::numeric_limits<double>::max();
    double hi = std::numeric_limits<double>::lowest();
    for (const ModelVolume *volume : object.volumes) {
        const Transform3d matrix = trafo * volume->get_matrix();
        const std::vector<std::vector<Vec3f>> points = gradient_points(*volume, {filament}); // must outlive the loop
        for (const Vec3f &point : points.front()) {
            const double along = direction.dot(matrix * point.cast<double>());
            lo = std::min(lo, along);
            hi = std::max(hi, along);
        }
    }
    if (hi < lo)
        return std::nullopt;
    return std::make_pair(lo, hi);
}

std::optional<Vec3d> gradient_direction(const ModelObject &object, const Transform3d &trafo, unsigned int filament)
{
    for (const ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part() || volume->mmu_segmentation_facets.gradient_anchors().empty() || !prints_in(*volume, filament))
            continue;
        const MixedGradient::Anchors anchors = MixedGradient::parse_anchors(volume->mmu_segmentation_facets.gradient_anchors());
        const auto                   it      = anchors.find(int(filament));
        if (it == anchors.end())
            continue;
        const Matrix3d linear = (trafo * volume->get_matrix()).linear();
        if (const auto direction = map_direction(linear, Vec3d(it->second[0], it->second[1], it->second[2])))
            return direction;
    }
    return std::nullopt;
}

bool lock_gradients(ModelObject &object, const std::function<GradientLock(unsigned int)> &rule, bool drop_unused)
{
    if (object.instances.empty())
        return false;

    // the directions this object has already, in object coordinates; the first part counts, as above
    std::map<unsigned int, Vec3d> locked;
    for (const ModelVolume *volume : object.volumes)
        if (volume->is_model_part())
            for (const auto &[id, d] : MixedGradient::parse_anchors(volume->mmu_segmentation_facets.gradient_anchors()))
                if (prints_in(*volume, unsigned(id)))
                    if (const auto direction = map_direction(volume->get_matrix().linear(), Vec3d(d[0], d[1], d[2])))
                        locked.emplace(unsigned(id), *direction);
    // The height over the bed of an object point q is e_z . (linear q) = (linear^T e_z) . q
    const Vec3d up = object.instances.front()->get_matrix().linear().transpose() * Vec3d::UnitZ();

    bool changed = false;
    for (ModelVolume *volume : object.volumes) {
        if (!volume->is_model_part())
            continue;
        FacetsAnnotation            &paint = volume->mmu_segmentation_facets;
        const MixedGradient::Anchors old   = MixedGradient::parse_anchors(paint.gradient_anchors());
        MixedGradient::Anchors       now;

        std::set<unsigned int> in_use{own_filament(*volume)};
        if (!paint.empty()) {
            const auto &used = paint.get_data().used_states;
            for (size_t id = 1; id < used.size(); ++id)
                if (used[id])
                    in_use.insert(unsigned(id));
        }
        if (!drop_unused)
            for (const auto &[id, d] : old)
                if (in_use.count(unsigned(id)) == 0)
                    now.emplace(id, d);
        for (const unsigned int id : in_use) {
            const GradientLock what = rule(id);
            if (what == GradientLock::Release)
                continue;
            // A lock stays, also while its filament is no gradient for the moment. Otherwise a model that was turned in the
            // meantime would be locked anew, in another direction.
            if (const auto it = old.find(int(id)); it != old.end()) {
                now.emplace(int(id), it->second);
                continue;
            }
            if (what != GradientLock::Lock)
                continue;
            // A part painted or added later follows the direction the rest of the object has.
            const auto  other = locked.find(id);
            const Vec3d d     = volume->get_matrix().linear().transpose() * (other != locked.end() ? other->second : up);
            if (const double length = d.norm(); std::isfinite(length) && length > 1e-12)
                now.emplace(int(id), std::array<double, 3>{d.x() / length, d.y() / length, d.z() / length});
        }
        changed |= paint.set_gradient_anchors(MixedGradient::format_anchors(now));
    }
    return changed;
}

std::string transformed_gradient_anchors(const std::string &anchors, const Matrix3d &linear)
{
    MixedGradient::Anchors out;
    for (const auto &[id, d] : MixedGradient::parse_anchors(anchors))
        if (const auto direction = map_direction(linear, Vec3d(d[0], d[1], d[2])))
            out.emplace(id, std::array<double, 3>{direction->x(), direction->y(), direction->z()});
    return MixedGradient::format_anchors(out);
}

} // namespace Slic3r
