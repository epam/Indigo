#include "molecule/mm_expand.h"

#include "graph/graph.h"
#include "layout/metalayout.h"
#include "math/algebra.h"
#include "molecule/ket_document.h"
#include "molecule/molecule.h"
#include "molecule/monomer_commons.h"
#include "molecule/monomer_footprint.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <queue>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace indigo
{
    namespace
    {
        constexpr float FALLBACK_MONOMER_SPAN = 3.f;
        constexpr float DEFAULT_ORIENTATION_WEIGHT = 1.f;
        constexpr float PREFERRED_PORT_ORIENTATION_WEIGHT = 2.f;
        constexpr float MIN_BACKBONE_FORWARD_STEP = EPSILON * 2;
        constexpr double FULL_TURN_RADIANS = 2.0 * M_PI;
        constexpr double RING_START_ANGLE = M_PI / 2;
        // A link that leaves no room for the next monomer is made longer, up to the last multiple of the usual length.
        constexpr std::array LINK_SPACINGS{1.f, 1.5f, 2.f, 3.f, 4.f};
        // Turns from the preferred direction of a link, tried when no length is enough.
        constexpr std::array LINK_TURNS{M_PI / 6, -M_PI / 6, M_PI / 3, -M_PI / 3, M_PI / 2, -M_PI / 2};
        // A circle grows as far as its members need, but only this much to keep a link off the monomers it joins.
        constexpr float MAX_SPACING_FOR_LINKS = 2.f;
        // The symbol of a collapsed monomer leaves a third of the usual distance between two such monomers free.
        constexpr float COLLAPSED_HALF_SIZE = LayoutOptions::DEFAULT_MONOMER_BOND_LENGTH / 3;

        // The anchor is the atom that makes the bond. Leaving-group geometry guides orientation but is not a bond endpoint.
        struct Port
        {
            int atom;
            Vec2f anchor;
            std::optional<Vec2f> leaving;
            Vec2f outward;
            std::vector<int> leaving_atoms;
        };

        // One read-only geometry entry per template; each occurrence owns its own displayed copy and pose.
        struct Geometry
        {
            std::vector<Vec2f> atoms;
            std::vector<std::pair<int, int>> bonds;
            Vec2f center;
            std::unordered_map<std::string, Port> ports;
            float dimension = FALLBACK_MONOMER_SPAN;
        };

        constexpr int NO_BLOCK = -1;

        struct Neighbor
        {
            int index;
            const Port* port;
            const Port* opposite;
            Vec2f direction;
            bool directed;
        };

        struct Occurrence
        {
            KetBaseMonomer* node = nullptr;
            // The same monomer unless it is ambiguous: such a monomer has a place but no pose.
            KetMonomer* monomer = nullptr;
            const Geometry* geometry = nullptr;
            Vec2f position{0, 0};
            Transformation transform;
            // Template atoms in the pose of the occurrence, relative to its position; empty while there is no pose.
            std::vector<Vec2f> displayed;
            std::vector<Neighbor> neighbors;
            std::unordered_set<int> removed_atoms;
            // Is asked for a new pose: a monomer to expand, or an expanded one to lay out.
            bool is_target = false;
            // Gets a new pose. The others keep theirs and may only be shifted, together with their block.
            bool movable = false;
            // Layout uses a centered origin even when an identity transform leaves the displayed copy in template coordinates.
            bool centered_without_transform = false;
            bool in_ring = false;
            bool on_circle = false;
            bool placed = false;
            bool drawn = false;
            bool shifted = false;
            int block = NO_BLOCK;
        };

        // Occurrences whose relative positions are settled before the walk along the links: a laid out ring with its branches, or monomers that
        // keep their place, connected through each other.
        using Blocks = std::vector<std::vector<int>>;

        Rect2f boundsOf(const std::vector<Vec2f>& points)
        {
            Vec2f lower = points.front(), upper = points.front();
            for (const auto& point : points)
            {
                lower.min(point);
                upper.max(point);
            }
            return Rect2f(lower, upper);
        }

        Geometry readGeometry(const MonomerTemplate& tmpl)
        {
            Geometry result;
            for (const auto& atom : tmpl.atoms())
                result.atoms.push_back(atom->location().value_or(Vec3f()).projectZ());
            // The template comes from the input as it is, so the atoms named by its bonds and attachment points are checked.
            auto has_atom = [&](int atom) { return atom >= 0 && atom < static_cast<int>(result.atoms.size()); };
            for (const auto& bond : tmpl.bonds())
                if (has_atom(bond.atoms().first) && has_atom(bond.atoms().second))
                    result.bonds.push_back(bond.atoms());
            result.center = boundsOf(result.atoms).center();
            std::unordered_map<std::string, Vec2f> leaving_positions;
            for (const auto& entry : tmpl.attachmentPoints())
            {
                const auto& ap = entry.second;
                if (!has_atom(ap.attachment_atom()))
                    continue;
                const Vec2f anchor = result.atoms[ap.attachment_atom()];
                std::optional<Vec2f> leaving_point;
                Vec2f outward = anchor - result.center;
                if (auto leaving = ap.leavingGroup(); leaving && !leaving->empty() && has_atom(leaving->front()))
                {
                    const Vec2f point = result.atoms[leaving->front()];
                    leaving_point = point;
                    leaving_positions.emplace(entry.first, point);
                    outward = point - anchor;
                }
                outward.normalize();
                std::vector<int> leaving_atoms;
                if (auto leaving = ap.leavingGroup())
                    leaving_atoms.assign(leaving->begin(), leaving->end());
                result.ports.emplace(entry.first, Port{ap.attachment_atom(), anchor, leaving_point, outward, std::move(leaving_atoms)});
            }
            auto left = leaving_positions.find(kAttachmentPointR1), right = leaving_positions.find(kAttachmentPointR2);
            if (left != leaving_positions.end() && right != leaving_positions.end())
                result.dimension = std::max(LayoutOptions::DEFAULT_BOND_LENGTH, (right->second - left->second).length());
            else if (leaving_positions.size() == 1)
                result.dimension = std::max(LayoutOptions::DEFAULT_BOND_LENGTH, 2.f * (leaving_positions.begin()->second - result.center).length());
            return result;
        }

        float spanOf(const Occurrence& item)
        {
            return item.geometry ? item.geometry->dimension : FALLBACK_MONOMER_SPAN;
        }

        const Port* findPort(const Occurrence& occurrence, const std::string& id)
        {
            if (!occurrence.geometry)
                return nullptr;
            const auto& ports = occurrence.geometry->ports;
            auto it = ports.find(id);
            return it == ports.end() ? nullptr : &it->second;
        }

        std::optional<Vec2f> preferredDirection(const std::string& first, const std::string& second)
        {
            if (first == kAttachmentPointR2 && second == kAttachmentPointR1)
                return Vec2f(1, 0);
            if (first == kAttachmentPointR1 && second == kAttachmentPointR2)
                return Vec2f(-1, 0);
            if (first == kAttachmentPointR3 && second == kAttachmentPointR1)
                return Vec2f(0, -1);
            if (first == kAttachmentPointR1 && second == kAttachmentPointR3)
                return Vec2f(0, 1);
            return std::nullopt;
        }

        Transformation orient(int index, const std::vector<Occurrence>& occurrences)
        {
            const auto& occurrence = occurrences[index];
            const bool backbone = !occurrence.in_ring && std::any_of(occurrence.neighbors.begin(), occurrence.neighbors.end(),
                                                                     [](const Neighbor& edge) { return edge.directed && is_zero(edge.direction.y); });
            const bool branch = !occurrence.in_ring && !backbone &&
                                std::any_of(occurrence.neighbors.begin(), occurrence.neighbors.end(),
                                            [](const Neighbor& edge) { return edge.directed && edge.direction.y > 0; });
            Transformation best;
            double best_score = 0;
            for (auto flip : {Transformation::FlipType::none, Transformation::FlipType::vertical})
            {
                float dot = 0, cross = 0;
                // The summed dot and cross terms give the best rotation for this reflection via atan2.
                auto fit = [&](Vec2f vector, const Vec2f& target, float weight = DEFAULT_ORIENTATION_WEIGHT) {
                    if (!vector.normalize())
                        return;
                    if (flip == Transformation::FlipType::vertical)
                        vector.y = -vector.y;
                    dot += weight * Vec2f::dot(vector, target);
                    cross += weight * Vec2f::cross(vector, target);
                };
                Vec2f axis(0, 0);
                // A horizontal connection selects the same template frame at both ends, regardless of occupied ports.
                if (!backbone && !branch)
                    for (const auto& edge : occurrence.neighbors)
                    {
                        if (!edge.port)
                            continue;
                        auto target = edge.direction;
                        if (occurrence.on_circle && occurrences[edge.index].on_circle)
                        {
                            target = occurrences[edge.index].position - occurrence.position;
                            if (!target.normalize())
                                continue;
                        }
                        fit(edge.port->outward, target);
                    }
                if (backbone)
                {
                    const auto* r1 = findPort(occurrence, kAttachmentPointR1);
                    const auto* r2 = findPort(occurrence, kAttachmentPointR2);
                    const auto* r3 = findPort(occurrence, kAttachmentPointR3);
                    if (r1 && r2)
                    {
                        axis = r2->anchor - r1->anchor;
                        Vec2f leaving_axis = r2->leaving.value_or(r2->anchor) - r1->leaving.value_or(r1->anchor);
                        if (is_zero(axis.lengthSqr()))
                            axis = leaving_axis;
                        fit(leaving_axis, Vec2f(1, 0), PREFERRED_PORT_ORIENTATION_WEIGHT);
                    }
                    else if (const auto* port = r1 ? r1 : r2)
                        fit(port->anchor - occurrence.geometry->center, Vec2f(r1 ? -1.f : 1.f, 0), PREFERRED_PORT_ORIENTATION_WEIGHT);
                    if (r1 && r1->leaving)
                        fit(*r1->leaving - r1->anchor, Vec2f(-1, 0));
                    if (r2 && r2->leaving)
                        fit(*r2->leaving - r2->anchor, Vec2f(1, 0));
                    if (r3)
                    {
                        Vec2f center = r1 && r2 ? (r1->anchor + r2->anchor) * 0.5f : occurrence.geometry->center;
                        fit(r3->anchor - center, Vec2f(0, -1), PREFERRED_PORT_ORIENTATION_WEIGHT);
                    }
                }
                if (branch)
                    if (const auto* r1 = findPort(occurrence, kAttachmentPointR1))
                    {
                        fit(r1->anchor - occurrence.geometry->center, Vec2f(0, 1), PREFERRED_PORT_ORIENTATION_WEIGHT);
                        fit(r1->outward, Vec2f(0, 1));
                    }
                double score = HYPOT(dot, cross);
                float rotation = ATAN2(cross, dot);
                if (axis.normalize())
                {
                    // Lock the backbone axis to +X and use the remaining preferences only to score the pose.
                    if (flip == Transformation::FlipType::vertical)
                        axis.y = -axis.y;
                    rotation = -ATAN2(axis.y, axis.x);
                    score = dot * axis.x - cross * axis.y;
                }
                if (flip == Transformation::FlipType::none || score > best_score + EPSILON)
                {
                    best_score = score;
                    best = {};
                    best.flip = flip;
                    best.turn(rotation);
                }
            }
            return best;
        }

        Vec2f portOffset(const Occurrence& occurrence, const Port* port)
        {
            if (!port || occurrence.displayed.empty())
                return Vec2f(0, 0);
            Vec2f offset = occurrence.displayed[port->atom];
            if (occurrence.centered_without_transform)
                offset -= occurrence.geometry->center;
            return offset;
        }

        void updateDisplayedPose(Occurrence& item)
        {
            // Wrap before checking for an identity transform: a full turn can change which origin is used.
            if (item.movable && std::abs(item.transform.rotate) > _2FLOAT(M_PI))
                item.transform.rotate = _2FLOAT(std::remainder(static_cast<double>(item.transform.rotate), FULL_TURN_RADIANS));
            const DrawingPlacement placement(item.transform, item.geometry->center, Vec2f(0, 0));
            item.displayed.clear();
            for (const auto& atom : item.geometry->atoms)
                item.displayed.push_back(placement.place(atom).projectZ());
            item.centered_without_transform = item.movable && !item.transform.hasTransformation();
        }

        void setDisplayedPose(Occurrence& item, const Vec2f& anchor, const Port* port)
        {
            updateDisplayedPose(item);
            item.position = anchor - portOffset(item, port);
        }

        // Where the coordinates of the displayed copy start. KET stores this point as the position of the monomer.
        Vec2f drawingOrigin(const Occurrence& item)
        {
            return item.centered_without_transform ? item.position - item.geometry->center : item.position;
        }

        Vec2f attachmentPoint(const Occurrence& occurrence, const Port* port)
        {
            return occurrence.position + portOffset(occurrence, port);
        }

        // Collision checks use world-space geometry without the leaving atoms of occupied ports.
        MonomerFootprint footprint(const Occurrence& item)
        {
            MonomerFootprint result;
            if (item.displayed.empty())
            {
                const Rect2f symbol(item.position - Vec2f(COLLAPSED_HALF_SIZE, COLLAPSED_HALF_SIZE),
                                    item.position + Vec2f(COLLAPSED_HALF_SIZE, COLLAPSED_HALF_SIZE));
                result.atoms.push_back(item.position);
                result.bonds = {{symbol.leftBottom(), symbol.leftTop()},
                                {symbol.leftTop(), symbol.rightTop()},
                                {symbol.rightTop(), symbol.rightBottom()},
                                {symbol.rightBottom(), symbol.leftBottom()}};
                return result;
            }
            const Vec2f origin = drawingOrigin(item);
            for (int atom = 0; atom < static_cast<int>(item.displayed.size()); ++atom)
                if (!item.removed_atoms.count(atom))
                    result.atoms.push_back(origin + item.displayed[atom]);
            for (auto [begin, end] : item.geometry->bonds)
                if (!item.removed_atoms.count(begin) && !item.removed_atoms.count(end))
                    result.bonds.emplace_back(origin + item.displayed[begin], origin + item.displayed[end]);
            return result;
        }

        MonomerFootprint linkFootprint(const Vec2f& begin, const Vec2f& end)
        {
            MonomerFootprint result;
            result.bonds.emplace_back(begin, end);
            return result;
        }

        bool overlapsAny(const FootprintIndex& index, const MonomerFootprint& shape)
        {
            return index.any(shape, [&](int, const MonomerFootprint& other) { return overlaps(shape, other); });
        }

        bool overlapsOther(const FootprintIndex& index, const MonomerFootprint& shape, int self)
        {
            return index.any(shape, [&](int owner, const MonomerFootprint& other) { return owner != self && overlaps(shape, other); });
        }

        // The monomers of a component that have found their place, and the links between them.
        class Drawing
        {
        public:
            explicit Drawing(const std::vector<Occurrence>& occurrences) : _occurrences(occurrences)
            {
            }

            void addMonomer(int index)
            {
                auto shape = footprint(_occurrences[index]);
                _bounds = _empty ? shape.bounds() : Rect2f(_bounds, shape.bounds());
                _empty = false;
                _monomers.set(index, std::move(shape));
            }

            void addLink(int from, const Neighbor& edge)
            {
                _links.set(_link_count++, _link(from, edge));
            }

            const Rect2f& bounds() const
            {
                return _bounds;
            }

            // Do the occurrences, not drawn yet, cover anything drawn?
            bool covers(const std::vector<int>& added) const
            {
                return std::any_of(added.begin(), added.end(), [&](int index) {
                    const auto shape = footprint(_occurrences[index]);
                    return overlapsAny(_monomers, shape) || overlapsAny(_links, shape);
                });
            }

            // Does the link from a drawn monomer to one of the added ones run over anything, the two monomers it joins included?
            bool isLinkCrossed(int from, const Neighbor& edge, const std::vector<int>& added) const
            {
                const auto link = _link(from, edge);
                auto runs_over = [&](int index, MonomerFootprint shape) {
                    if (index == from || index == edge.index)
                    {
                        if (_occurrences[index].displayed.empty())
                            return false;
                        // The atom that makes the link lies on it.
                        const Vec2f end = index == from ? link.bonds.front().first : link.bonds.front().second;
                        shape.atoms.erase(
                            std::remove_if(shape.atoms.begin(), shape.atoms.end(), [&](const Vec2f& atom) { return is_zero(Vec2f::distSqr(atom, end)); }),
                            shape.atoms.end());
                    }
                    return overlaps(link, shape);
                };
                return overlapsAny(_links, link) || _monomers.any(link, runs_over) ||
                       std::any_of(added.begin(), added.end(), [&](int index) { return runs_over(index, footprint(_occurrences[index])); });
            }

        private:
            MonomerFootprint _link(int from, const Neighbor& edge) const
            {
                return linkFootprint(attachmentPoint(_occurrences[from], edge.port), attachmentPoint(_occurrences[edge.index], edge.opposite));
            }

            const std::vector<Occurrence>& _occurrences;
            FootprintIndex _monomers, _links;
            int _link_count = 0;
            Rect2f _bounds;
            bool _empty = true;
        };

        // A monomer that hangs on R3 of a backbone ring member and has no other neighbor.
        struct RingBranch
        {
            int member;
            Neighbor edge;
        };

        // Alternate terminal branches inside and outside, trying the opposite side if the preferred side is crowded.
        bool placeRingBranches(const std::vector<int>& order, const std::vector<RingBranch>& branches, const Vec2f& center, double radius,
                               std::vector<Occurrence>& occurrences)
        {
            // Both indexes are keyed by the occurrence: a link belongs to the member it leads from or to the branch it leads to.
            FootprintIndex occupied, links;
            for (size_t i = 0; i < order.size(); ++i)
            {
                const auto& parent = occurrences[order[i]];
                const auto& next = occurrences[order[(i + 1) % order.size()]];
                occupied.set(order[i], footprint(parent));
                links.set(order[i], linkFootprint(attachmentPoint(parent, findPort(parent, kAttachmentPointR2)),
                                                  attachmentPoint(next, findPort(next, kAttachmentPointR1))));
            }

            bool prefer_inside = false;
            bool success = true;
            for (const auto& [member, edge] : branches)
            {
                auto& parent = occurrences[member];
                auto& branch = occurrences[edge.index];
                const auto* r1 = findPort(parent, kAttachmentPointR1);
                const auto* r2 = findPort(parent, kAttachmentPointR2);
                const Vec2f left = attachmentPoint(parent, r1), right = attachmentPoint(parent, r2);
                const auto saved_transform = parent.transform;
                for (bool inside : {prefer_inside, !prefer_inside})
                {
                    parent.transform = saved_transform;
                    setDisplayedPose(parent, left, r1);
                    Vec2f radial = (left + right) * 0.5f - center;
                    if (!radial.normalize())
                        break;
                    auto anchor = attachmentPoint(parent, edge.port);
                    auto direction = radial * (inside ? -1.f : 1.f);
                    if (Vec2f::dot(anchor - (left + right) * 0.5f, direction) < 0)
                    {
                        // Reflect the parent across its attachment chord without moving R1 or R2.
                        float chord_angle = ATAN2(right.y - left.y, right.x - left.x);
                        if (is_zero((right - left).lengthSqr()))
                            chord_angle = ATAN2(-radial.x, radial.y);
                        parent.transform.flip =
                            saved_transform.flip == Transformation::FlipType::none ? Transformation::FlipType::vertical : Transformation::FlipType::none;
                        parent.transform.turn(2 * chord_angle);
                        setDisplayedPose(parent, left, r1);
                        anchor = attachmentPoint(parent, edge.port);
                    }
                    Vec2f facing = edge.opposite->outward;
                    if (is_zero(facing.lengthSqr()))
                        facing = edge.opposite->anchor - branch.geometry->center;
                    branch.transform = {};
                    if (!is_zero(facing.lengthSqr()))
                        branch.transform.rotate = ATAN2(-direction.y, -direction.x) - ATAN2(facing.y, facing.x);
                    auto endpoint = anchor + direction * LayoutOptions::DEFAULT_BOND_LENGTH;
                    setDisplayedPose(branch, endpoint, edge.opposite);
                    auto branch_shape = footprint(branch);
                    auto parent_shape = footprint(parent);
                    const auto link = linkFootprint(anchor, endpoint);
                    if (inside && std::any_of(branch_shape.atoms.begin(), branch_shape.atoms.end(),
                                              [&](const Vec2f& point) { return (point - center).length() >= radius; }))
                        continue;
                    if (overlaps(branch_shape, parent_shape) || crosses(link, parent_shape) || crosses(link, branch_shape) ||
                        overlapsAny(links, branch_shape) || overlapsAny(links, link) ||
                        links.any(parent_shape, [&](int, const MonomerFootprint& other) { return crosses(parent_shape, other); }) ||
                        overlapsOther(occupied, branch_shape, member) || overlapsOther(occupied, parent_shape, member) || overlapsOther(occupied, link, member))
                        continue;
                    occupied.set(member, std::move(parent_shape));
                    occupied.set(edge.index, std::move(branch_shape));
                    links.set(edge.index, link);
                    branch.placed = true;
                    break;
                }
                if (!branch.placed)
                {
                    success = false;
                    parent.transform = saved_transform;
                    setDisplayedPose(parent, left, r1);
                    branch.displayed.clear();
                }
                prefer_inside = !prefer_inside;
            }
            auto is_clear = [&](int index) { return !overlapsOther(occupied, footprint(occurrences[index]), index); };
            return success && std::all_of(order.begin(), order.end(), is_clear) &&
                   std::all_of(branches.begin(), branches.end(), [&](const RingBranch& branch) { return is_clear(branch.edge.index); });
        }

        bool placeBackboneRing(const std::vector<int>& cycle, const Vec2f& center, std::vector<Occurrence>& occurrences)
        {
            const std::unordered_set<int> members(cycle.begin(), cycle.end());
            const int start = *std::min_element(cycle.begin(), cycle.end());
            // Recover the directed R2-to-R1 order; the graph's cycle order alone does not encode port direction.
            std::vector<int> order;
            std::vector<double> spans;
            double diameter = LayoutOptions::DEFAULT_BOND_LENGTH;
            int current = start;
            do
            {
                const auto& item = occurrences[current];
                const auto* r1 = findPort(item, kAttachmentPointR1);
                const auto* r2 = findPort(item, kAttachmentPointR2);
                if (!r1 || !r2)
                    return false;
                int next = -1, incoming = 0;
                for (const auto& edge : item.neighbors)
                {
                    if (!members.count(edge.index))
                        continue;
                    if (!edge.directed || !is_zero(edge.direction.y))
                        return false;
                    if (edge.port == r2 && edge.direction.x > 0 && next < 0)
                        next = edge.index;
                    else if (edge.port == r1 && edge.direction.x < 0)
                        ++incoming;
                    else
                        return false;
                }
                if (next < 0 || incoming != 1)
                    return false;
                order.push_back(current);
                double span = (r2->anchor - r1->anchor).length();
                spans.push_back(span);
                diameter = std::max(diameter, span);
                current = next;
            } while (current != start && order.size() < members.size());
            if (current != start || order.size() != members.size())
                return false;

            // The rigid R1–R2 spans and the inter-monomer bonds are chords whose angles must add up to one turn.
            auto arc = [](double chord, double radius) { return 2 * std::asin(std::min(1.0, chord / (2 * radius))); };
            auto sweep = [&](double radius, double bond) {
                double result = order.size() * arc(bond, radius);
                for (double span : spans)
                    result += arc(span, radius);
                return result;
            };
            auto bisect = [](double low, double high, auto raiseLowerBound) {
                // A fixed budget bounds runtime even if rounding stalls progress. In exact arithmetic,
                // 48 halvings leave roughly 3.6e-15 of the original interval width.
                constexpr int BISECTION_ITERATIONS = 48;
                for (int i = 0; i < BISECTION_ITERATIONS; ++i)
                {
                    const double mid = (low + high) / 2;
                    if (raiseLowerBound(mid))
                        low = mid;
                    else
                        high = mid;
                }
                return std::pair{low, high};
            };
            std::vector<RingBranch> branches;
            for (int v : order)
                for (const auto& edge : occurrences[v].neighbors)
                    if (const auto& branch = occurrences[edge.index]; branch.movable && !branch.placed && branch.neighbors.size() == 1 && edge.port &&
                                                                      edge.port == findPort(occurrences[v], kAttachmentPointR3) && edge.directed &&
                                                                      edge.direction.y < 0 && edge.opposite)
                        branches.push_back({v, edge});

            for (float spacing : LINK_SPACINGS)
            {
                double bond = spacing * LayoutOptions::DEFAULT_BOND_LENGTH;
                const double max_chord = std::max(diameter, bond);
                const double min_radius = max_chord / 2;
                // If one template dominates the circumference, spread the extra distance across the links.
                if (sweep(min_radius, bond) <= FULL_TURN_RADIANS)
                {
                    const double upper = bisect(bond, diameter, [&](double length) { return sweep(min_radius, length) <= FULL_TURN_RADIANS; }).second;
                    bond = std::min(diameter, upper + EPSILON * diameter);
                }
                const auto [low, high] = bisect(min_radius, max_chord * order.size(), [&](double radius) { return sweep(radius, bond) > FULL_TURN_RADIANS; });
                const double radius = (low + high) / 2;
                double angle = RING_START_ANGLE;
                auto point = [&]() { return Vec2f(_2FLOAT(radius * std::cos(angle)), _2FLOAT(radius * std::sin(angle))); };
                Vec2f mean(0, 0);
                for (size_t i = 0; i < order.size(); ++i)
                {
                    auto& item = occurrences[order[i]];
                    item.transform = {};
                    const auto* r1 = findPort(item, kAttachmentPointR1);
                    const auto* r2 = findPort(item, kAttachmentPointR2);
                    Vec2f left = point();
                    const double half_arc = arc(spans[i], radius) / 2;
                    Vec2f outward(_2FLOAT(std::cos(angle - half_arc)), _2FLOAT(std::sin(angle - half_arc)));
                    angle -= 2 * half_arc;
                    Vec2f right = point();
                    angle -= arc(bond, radius);

                    Vec2f axis = r2->anchor - r1->anchor;
                    if (is_zero(spans[i]))
                        axis = r2->leaving.value_or(r2->anchor) - r1->leaving.value_or(r1->anchor);
                    // For clockwise traversal the exterior is on the left of the R1-to-R2 chord.
                    Vec2f side = item.geometry->center - (r1->anchor + r2->anchor) * 0.5f;
                    if (const auto* r3 = findPort(item, kAttachmentPointR3))
                        side = r3->anchor - (r1->anchor + r2->anchor) * 0.5f;
                    if (Vec2f::cross(axis, side) < -EPSILON)
                    {
                        axis.y = -axis.y;
                        item.transform.flip = Transformation::FlipType::vertical;
                    }
                    Vec2f tangent(outward.y, -outward.x);
                    if (!is_zero(axis.length()))
                        item.transform.turn(ATAN2(tangent.y, tangent.x) - ATAN2(axis.y, axis.x));
                    updateDisplayedPose(item);
                    item.position = (left + right - portOffset(item, r1) - portOffset(item, r2)) * 0.5f;
                    mean += item.position;
                }
                // Preserve the original mean occurrence position.
                Vec2f translation = center - mean * (1.f / order.size());
                for (int v : order)
                    occurrences[v].position += translation;
                if (branches.empty() || placeRingBranches(order, branches, translation, radius, occurrences) || is_equal(spacing, LINK_SPACINGS.back()))
                    break;
                // Discard branch poses tied to this circle before retrying with longer backbone links.
                for (const auto& branch : branches)
                {
                    occurrences[branch.edge.index].placed = false;
                    occurrences[branch.edge.index].displayed.clear();
                }
            }
            return true;
        }

        // Members of a ring without one R2-to-R1 direction stand at equal angles on a circle, wide enough to keep them apart.
        void placeOnCircle(const std::vector<int>& cycle, const Vec2f& center, std::vector<Occurrence>& occurrences)
        {
            const double step = FULL_TURN_RADIANS / cycle.size();
            float radius = 0;
            for (int v : cycle)
            {
                radius = std::max(radius, _2FLOAT(spanOf(occurrences[v]) / (2 * std::sin(step / 2))));
                occurrences[v].on_circle = true;
            }
            auto arrange = [&](float spacing) {
                for (size_t i = 0; i < cycle.size(); ++i)
                    occurrences[cycle[i]].position =
                        center + Vec2f(_2FLOAT(radius * spacing * std::cos(i * step)), _2FLOAT(radius * spacing * std::sin(i * step)));
                for (int v : cycle)
                    if (auto& item = occurrences[v]; item.geometry)
                    {
                        item.transform = orient(v, occurrences);
                        updateDisplayedPose(item);
                    }
            };
            auto is_clear = [&](bool links_may_cross) {
                Drawing ring(occurrences);
                for (int v : cycle)
                {
                    if (ring.covers({v}))
                        return false;
                    ring.addMonomer(v);
                }
                return links_may_cross || std::none_of(cycle.begin(), cycle.end(), [&](int v) {
                           const auto& neighbors = occurrences[v].neighbors;
                           return std::any_of(neighbors.begin(), neighbors.end(),
                                              [&](const Neighbor& edge) { return occurrences[edge.index].on_circle && ring.isLinkCrossed(v, edge, {}); });
                       });
            };
            for (bool links_may_cross : {false, true})
                for (float spacing : LINK_SPACINGS)
                {
                    if (!links_may_cross && spacing > MAX_SPACING_FOR_LINKS)
                        break;
                    arrange(spacing);
                    if (is_clear(links_may_cross))
                        return;
                }
            arrange(LINK_SPACINGS.front());
        }

        bool isMovable(const std::vector<int>& members, const std::vector<Occurrence>& occurrences)
        {
            return std::all_of(members.begin(), members.end(), [&](int v) { return occurrences[v].movable; });
        }

        bool hasTargets(const std::vector<int>& members, const std::vector<Occurrence>& occurrences)
        {
            return std::any_of(members.begin(), members.end(), [&](int v) { return occurrences[v].is_target; });
        }

        // The members of a cycle in the order of its links: the graph lists them in no particular order.
        std::vector<int> walkAround(const List<int>& cycle, const std::vector<Occurrence>& occurrences)
        {
            std::unordered_map<int, int> not_visited;
            for (int i = cycle.begin(); i != cycle.end(); i = cycle.next(i))
                not_visited.emplace(cycle[i], static_cast<int>(not_visited.size()));
            std::vector<int> result;
            for (std::optional<int> next = cycle[cycle.begin()]; next;)
            {
                result.push_back(*next);
                not_visited.erase(*next);
                next.reset();
                // Of the two ways around, take the one listed first.
                for (const auto& edge : occurrences[result.back()].neighbors)
                    if (auto found = not_visited.find(edge.index); found != not_visited.end() && (!next || found->second < not_visited.at(*next)))
                        next = edge.index;
            }
            return result;
        }

        // An occurrence that kept its pose so far gets a new one. Its position becomes the center of its drawing, as for a collapsed monomer.
        void release(Occurrence& item)
        {
            if (item.movable)
                return;
            if (item.geometry)
                item.position += item.transform.hasTransformation() ? item.transform.shift : item.geometry->center;
            item.transform = {};
            item.movable = true;
        }

        void placeRings(Graph& graph, std::vector<Occurrence>& occurrences, Blocks& blocks)
        {
            std::vector<std::vector<int>> cycles;
            for (int c = 0, count = graph.sssrCount(); c < count; ++c)
            {
                const auto& vertices = graph.sssrVertices(c);
                if (vertices.size() < 3)
                    continue;
                for (int v : cycles.emplace_back(walkAround(vertices, occurrences)))
                    occurrences[v].in_ring = true;
            }
            // A closed ring has no room for a longer member, so a ring that gets one is laid out anew as a whole, single branches included.
            for (const auto& cycle : cycles)
                if (hasTargets(cycle, occurrences))
                    for (int v : cycle)
                    {
                        release(occurrences[v]);
                        for (const auto& edge : occurrences[v].neighbors)
                            if (occurrences[edge.index].neighbors.size() == 1)
                                release(occurrences[edge.index]);
                    }
            for (const auto& cycle : cycles)
            {
                if (!std::all_of(cycle.begin(), cycle.end(), [&](int v) { return occurrences[v].movable && !occurrences[v].placed; }))
                    continue;
                Vec2f center(0, 0);
                for (int v : cycle)
                    center += occurrences[v].position;
                center.scale(1.f / cycle.size());
                if (!placeBackboneRing(cycle, center, occurrences))
                    placeOnCircle(cycle, center, occurrences);
                auto& block = blocks.emplace_back(cycle);
                for (int v : cycle)
                {
                    occurrences[v].placed = true;
                    for (const auto& edge : occurrences[v].neighbors)
                        if (occurrences[edge.index].placed && occurrences[edge.index].neighbors.size() == 1)
                            block.push_back(edge.index);
                }
                for (int v : block)
                    occurrences[v].block = static_cast<int>(blocks.size()) - 1;
            }
        }

        // Monomers that keep their place and are connected through each other move together or not at all.
        void collectKeptBlocks(std::vector<Occurrence>& occurrences, Blocks& blocks)
        {
            for (size_t seed = 0; seed < occurrences.size(); ++seed)
            {
                if (occurrences[seed].movable || occurrences[seed].block != NO_BLOCK)
                    continue;
                const int number = static_cast<int>(blocks.size());
                auto& block = blocks.emplace_back(1, static_cast<int>(seed));
                occurrences[seed].block = number;
                for (size_t i = 0; i < block.size(); ++i)
                    for (const auto& edge : occurrences[block[i]].neighbors)
                        if (auto& next = occurrences[edge.index]; !next.movable && next.block == NO_BLOCK)
                        {
                            next.block = number;
                            block.push_back(edge.index);
                        }
            }
        }

        // Where the monomer at the end of a link belongs when the link has the given direction and spacing.
        Vec2f linkedPosition(const Occurrence& item, const Neighbor& edge, const Occurrence& next, const Vec2f& direction, float spacing)
        {
            if (!edge.directed)
                return item.position + direction * ((spanOf(item) + spanOf(next)) * 0.5f * spacing);
            // Place attachment atom to attachment atom, not center to center.
            const auto offset = portOffset(item, edge.port) - portOffset(next, edge.opposite);
            const bool are_symbols = !item.geometry && !next.geometry;
            float length = (are_symbols ? LayoutOptions::DEFAULT_MONOMER_BOND_LENGTH : LayoutOptions::DEFAULT_BOND_LENGTH) * spacing;
            // Keep the backbone centers in sequence order even when their port offsets oppose the link direction.
            if (is_zero(direction.y) && item.movable && !item.in_ring && !next.in_ring)
                length = std::max(length, MIN_BACKBONE_FORWARD_STEP - Vec2f::dot(offset, direction));
            return item.position + offset + direction * length;
        }

        // The turn from the preferred direction of a link to where its port looks in the displayed pose.
        double turnToPort(const Occurrence& item, const Neighbor& edge)
        {
            if (!edge.port || item.displayed.empty())
                return 0;
            const Vec2f origin = edge.port->leaving ? item.displayed[edge.port->atom] : boundsOf(item.displayed).center();
            const Vec2f outward = item.displayed[edge.port->leaving ? edge.port->leaving_atoms.front() : edge.port->atom] - origin;
            if (is_zero(outward.lengthSqr()))
                return 0;
            return ATAN2(Vec2f::cross(edge.direction, outward), Vec2f::dot(edge.direction, outward));
        }

        // Adds the monomers of one component to its drawing, link by link.
        class ComponentWalk
        {
        public:
            ComponentWalk(std::vector<Occurrence>& occurrences, const Blocks& blocks) : _occurrences(occurrences), _blocks(blocks), _drawing(occurrences)
            {
            }

            void run(const std::vector<int>& members)
            {
                _draw(_anchor(members));
                while (!_pending.empty())
                {
                    const int current = _pending.front();
                    _pending.pop();
                    for (const auto& edge : _occurrences[current].neighbors)
                    {
                        if (_occurrences[edge.index].drawn)
                            continue;
                        _settle(current, edge);
                        _drawing.addLink(current, edge);
                        _draw(edge.index);
                    }
                }
            }

        private:
            // The rest of the component is arranged around the first monomer that keeps its place, or around the first ring.
            int _anchor(const std::vector<int>& members) const
            {
                for (bool kept_only : {true, false})
                    for (int v : members)
                        if (_occurrences[v].block != NO_BLOCK && !(kept_only && _occurrences[v].movable))
                            return v;
                return members.front();
            }

            std::vector<int> _blockOf(int index) const
            {
                const int block = _occurrences[index].block;
                return block == NO_BLOCK ? std::vector<int>{index} : _blocks[block];
            }

            void _draw(int index)
            {
                const auto added = _blockOf(index);
                for (int v : added)
                {
                    _drawing.addMonomer(v);
                    _occurrences[v].drawn = true;
                    _pending.push(v);
                }
                if (added.size() > 1)
                    for (int v : added)
                        for (const auto& edge : _occurrences[v].neighbors)
                            if (edge.index > v && _occurrences[edge.index].block == _occurrences[v].block)
                                _drawing.addLink(v, edge);
            }

            bool _fits(int from, const Neighbor& edge, const std::vector<int>& added, bool link_may_cross) const
            {
                return !_drawing.covers(added) && (link_may_cross || !_drawing.isLinkCrossed(from, edge, added));
            }

            // Finds a place for the monomer at the end of a link. A block stays where it is unless the monomers drawn before need its place.
            // Otherwise the link gets its preferred direction and length; a longer link comes next, then another direction. A single
            // monomer turns with the link, a block keeps its poses.
            void _settle(int from, const Neighbor& edge)
            {
                const auto& item = _occurrences[from];
                auto& next = _occurrences[edge.index];
                const auto added = _blockOf(edge.index);
                const bool is_single = next.block == NO_BLOCK;
                std::vector<Vec2f> start;
                for (int v : added)
                    start.push_back(_occurrences[v].position);
                const Vec2f next_start = next.position;
                const Transformation start_transform = next.transform;
                // Every place is counted from the start, so a block that comes back is exactly where it was.
                auto move_to = [&](const Vec2f& position) {
                    const Vec2f shift = position - next_start;
                    for (size_t i = 0; i < added.size(); ++i)
                        _occurrences[added[i]].position = start[i] + shift;
                    next.position = position;
                };
                auto place = [&](double turn, float spacing) {
                    Vec2f direction = edge.direction;
                    if (turn != 0)
                        direction.rotate(_2FLOAT(turn));
                    Transformation turned = start_transform;
                    turned.turn(_2FLOAT(turn));
                    if (is_single && next.geometry && next.transform.rotate != turned.rotate)
                    {
                        next.transform = turned;
                        updateDisplayedPose(next);
                    }
                    move_to(linkedPosition(item, edge, next, direction, spacing));
                };
                std::vector<double> turns{0, turnToPort(item, edge)};
                turns.insert(turns.end(), LINK_TURNS.begin(), LINK_TURNS.end());
                for (bool link_may_cross : {false, true})
                {
                    if (!is_single)
                    {
                        move_to(next_start);
                        if (_fits(from, edge, added, link_may_cross))
                            return;
                    }
                    for (int v : added)
                        _occurrences[v].shifted = true;
                    for (double turn : turns)
                        for (float spacing : LINK_SPACINGS)
                        {
                            place(turn, spacing);
                            if (_fits(from, edge, added, link_may_cross))
                                return;
                        }
                }
                place(0, LINK_SPACINGS.front());
                move_to(next.position + _wayOut(added, edge.direction));
            }

            // The shortest shift along the direction that takes the added monomers off the bounds of the drawing.
            Vec2f _wayOut(const std::vector<int>& added, const Vec2f& direction) const
            {
                Rect2f bounds = footprint(_occurrences[added.front()]).bounds();
                for (int v : added)
                    bounds.extend(footprint(_occurrences[v]).bounds());
                const auto& drawn = _drawing.bounds();
                float distance = std::numeric_limits<float>::max();
                auto leave = [&](float step, float forward, float backward) {
                    if (!is_zero(step))
                        distance = std::min(distance, ((step > 0 ? forward : backward) + LayoutOptions::DEFAULT_BOND_LENGTH) / std::abs(step));
                };
                leave(direction.x, drawn.right() - bounds.left(), bounds.right() - drawn.left());
                leave(direction.y, drawn.top() - bounds.bottom(), bounds.top() - drawn.bottom());
                return direction * std::max(distance, 0.f);
            }

            std::vector<Occurrence>& _occurrences;
            const Blocks& _blocks;
            Drawing _drawing;
            std::queue<int> _pending;
        };

        std::vector<std::vector<int>> componentsOf(Graph& graph)
        {
            std::vector<std::vector<int>> result(graph.countComponents());
            const auto& numbers = graph.getDecomposition();
            for (int v : graph.vertices())
                result[numbers[v]].push_back(v);
            return result;
        }

        std::vector<std::pair<int, int>> placeHydrogenPairedBranches(Graph& graph, const std::vector<std::pair<int, int>>& hydrogen_links,
                                                                     std::vector<Occurrence>& occurrences)
        {
            if (hydrogen_links.empty())
                return {};
            const auto strands = componentsOf(graph);
            const auto& components = graph.getDecomposition();

            const auto is_branch = [&](int v) {
                const auto& item = occurrences[v];
                return !item.displayed.empty() && item.neighbors.size() == 1 && item.neighbors.front().directed && item.neighbors.front().direction.y > 0;
            };
            std::map<std::pair<int, int>, std::vector<std::pair<int, int>>> pairs;
            std::vector<std::set<int>> partners(strands.size());
            for (auto [a, b] : hydrogen_links)
            {
                int ca = components[a], cb = components[b];
                if (ca == cb || !is_branch(a) || !is_branch(b))
                    continue;
                if (ca > cb)
                {
                    std::swap(a, b);
                    std::swap(ca, cb);
                }
                pairs[{ca, cb}].emplace_back(a, b);
                partners[ca].insert(cb);
                partners[cb].insert(ca);
            }

            std::vector<std::pair<int, int>> packed_links;
            for (const auto& group : pairs)
            {
                auto [upper, lower] = group.first;
                if (partners[upper].size() != 1 || partners[lower].size() != 1)
                    continue;
                auto is_acyclic = [&](int strand) {
                    return std::none_of(strands[strand].begin(), strands[strand].end(), [&](int v) { return occurrences[v].in_ring; });
                };
                // A strand can be turned if all its poses are new; one that keeps a monomer in place stays as it is.
                auto can_turn = [&](int strand) {
                    return isMovable(strands[strand], occurrences) &&
                           std::none_of(strands[strand].begin(), strands[strand].end(), [&](int v) { return occurrences[v].displayed.empty(); });
                };
                if (!is_acyclic(upper) || !is_acyclic(lower) || (!can_turn(upper) && !can_turn(lower)))
                    continue;
                if (can_turn(upper) && can_turn(lower))
                {
                    // The covalent walk can shift a branch relative to its input row, depending on which vertex seeded the strand.
                    auto input_y = [&](int v) { return static_cast<double>(occurrences[v].node->position().value_or(Vec2f(0, 0)).y); };
                    double separation = 0;
                    for (auto [a, b] : group.second)
                        separation += input_y(a) - input_y(b);
                    if (is_zero(separation) ? strands[lower].front() < strands[upper].front() : separation < 0)
                        std::swap(upper, lower);
                }
                else
                {
                    // The strand that stays decides the side: its partner goes where its branches look.
                    const int fixed = can_turn(upper) ? lower : upper;
                    Vec2f facing(0, 0);
                    for (auto [a, b] : group.second)
                    {
                        const auto& branch = occurrences[components[a] == fixed ? a : b];
                        facing += footprint(branch).bounds().center() - attachmentPoint(branch, branch.neighbors.front().port);
                    }
                    if (std::abs(facing.y) <= std::abs(facing.x))
                        continue;
                    if ((facing.y < 0) != (fixed == upper))
                        std::swap(upper, lower);
                }

                const bool move_lower = can_turn(lower);
                if (move_lower)
                    // Turn the entire lower strand so its covalent geometry is unchanged and its bases face up.
                    for (int v : strands[lower])
                    {
                        auto& item = occurrences[v];
                        item.position.scale(-1.f);
                        item.transform.turn(_2FLOAT(M_PI));
                        updateDisplayedPose(item);
                    }
                // Use one translation for the whole strand: align paired R1 atoms on average, then leave a gap between visible bounds.
                float dx = 0;
                auto attachmentX = [&](int v) { return attachmentPoint(occurrences[v], occurrences[v].neighbors.front().port).x; };
                for (auto [a, b] : group.second)
                {
                    if (components[a] != upper)
                        std::swap(a, b);
                    dx += attachmentX(a) - attachmentX(b);
                }
                dx /= static_cast<float>(group.second.size());

                float upper_bottom = std::numeric_limits<float>::max();
                float lower_top = std::numeric_limits<float>::lowest();
                for (int v : strands[upper])
                    upper_bottom = std::min(upper_bottom, footprint(occurrences[v]).bounds().bottom());
                for (int v : strands[lower])
                    lower_top = std::max(lower_top, footprint(occurrences[v]).bounds().top());
                const Vec2f translation(dx, upper_bottom - lower_top - LayoutOptions::DEFAULT_BOND_LENGTH);
                for (int v : strands[move_lower ? lower : upper])
                    occurrences[v].position += move_lower ? translation : translation * -1.f;
                packed_links.push_back(group.second.front());
            }
            return packed_links;
        }

        Rect2f drawnBounds(const std::vector<int>& members, const std::vector<Occurrence>& occurrences)
        {
            std::optional<Rect2f> result;
            for (int v : members)
            {
                const auto& item = occurrences[v];
                Rect2f box(item.position, item.position);
                if (!item.displayed.empty())
                {
                    const auto drawn = boundsOf(item.displayed);
                    const Vec2f origin = drawingOrigin(item);
                    box = Rect2f(drawn.leftBottom() + origin, drawn.rightTop() + origin);
                }
                result = result ? Rect2f(*result, box) : box;
            }
            return *result;
        }

        // Shifts components to the right until they are apart. One without targets stays; one that keeps monomers in place, or belongs to a
        // partial arrangement, moves only if it covers another; the rest is packed by bounds.
        void separateComponents(Graph& graph, std::vector<Occurrence>& occurrences, bool is_partial)
        {
            const auto components = componentsOf(graph);
            if (components.size() < 2)
                return;
            std::vector<Rect2f> packed;
            auto pack = [&](const std::vector<int>& members) {
                auto box = drawnBounds(members, occurrences);
                float shift = 0;
                bool moved;
                do
                {
                    moved = false;
                    for (const auto& other : packed)
                    {
                        if (box.bottom() >= other.top() + LayoutOptions::DEFAULT_BOND_LENGTH ||
                            box.top() <= other.bottom() - LayoutOptions::DEFAULT_BOND_LENGTH ||
                            box.left() + shift >= other.right() + LayoutOptions::DEFAULT_BOND_LENGTH ||
                            box.right() + shift <= other.left() - LayoutOptions::DEFAULT_BOND_LENGTH)
                            continue;
                        const float needed = other.right() + LayoutOptions::DEFAULT_BOND_LENGTH - box.left();
                        if (needed > shift + EPSILON)
                        {
                            shift = needed;
                            moved = true;
                        }
                    }
                } while (moved);
                for (int v : members)
                {
                    occurrences[v].position.x += shift;
                    occurrences[v].shifted |= shift > 0;
                }
                box.offset(Vec2f(shift, 0));
                packed.push_back(box);
            };

            enum class Kind
            {
                fixed,
                yielding,
                free
            };
            std::vector<Kind> kinds;
            for (const auto& members : components)
                if (!hasTargets(members, occurrences))
                    kinds.push_back(Kind::fixed);
                else
                    kinds.push_back(is_partial || !isMovable(members, occurrences) ? Kind::yielding : Kind::free);
            const bool has_yielding = std::count(kinds.begin(), kinds.end(), Kind::yielding) > 0;
            Drawing settled(occurrences);
            for (auto kind : {Kind::fixed, Kind::yielding, Kind::free})
                for (size_t i = 0; i < components.size(); ++i)
                {
                    if (kinds[i] != kind)
                        continue;
                    if (kind == Kind::free || (kind == Kind::yielding && settled.covers(components[i])))
                        pack(components[i]);
                    else
                        packed.push_back(drawnBounds(components[i], occurrences));
                    if (has_yielding && kind != Kind::free)
                        for (int v : components[i])
                            settled.addMonomer(v);
                }
        }

        // Reads the covalent links of monomers into the occurrences and the graph. Hydrogen links stay out of the graph, so they cannot create
        // false rings, and are returned.
        std::vector<std::pair<int, int>> readConnections(KetDocument& mol, const std::unordered_map<std::string, int>& indices, Graph& graph,
                                                         std::vector<Occurrence>& occurrences)
        {
            std::vector<std::pair<int, int>> hydrogen_links;
            for (const auto& connection : mol.connections())
            {
                const auto& first = connection.ep1();
                const auto& second = connection.ep2();
                if (!hasKetStrProp(first, monomerId) || !hasKetStrProp(second, monomerId))
                    continue;
                const bool hydrogen = connection.connectionType() == KetConnectionHydro;
                if (!hydrogen && (connection.connectionType() != KetConnectionSingle || !hasKetStrProp(first, attachmentPointId) ||
                                  !hasKetStrProp(second, attachmentPointId)))
                    continue;
                int a = indices.at(mol.monomerIdByRef(getKetStrProp(first, monomerId)));
                int b = indices.at(mol.monomerIdByRef(getKetStrProp(second, monomerId)));
                if (a == b)
                    continue;
                if (hydrogen)
                {
                    hydrogen_links.emplace_back(a, b);
                    continue;
                }
                auto& one = occurrences[a];
                auto& two = occurrences[b];
                const auto& ap1 = getKetStrProp(first, attachmentPointId);
                const auto& ap2 = getKetStrProp(second, attachmentPointId);
                auto preferred = preferredDirection(ap1, ap2);
                auto direction = preferred.value_or(two.position - one.position);
                if (!direction.normalize())
                    direction.set(1, 0);
                auto* port1 = findPort(one, ap1);
                auto* port2 = findPort(two, ap2);
                if (port1)
                    one.removed_atoms.insert(port1->leaving_atoms.begin(), port1->leaving_atoms.end());
                if (port2)
                    two.removed_atoms.insert(port2->leaving_atoms.begin(), port2->leaving_atoms.end());
                one.neighbors.push_back({b, port1, port2, direction, preferred.has_value()});
                two.neighbors.push_back({a, port2, port1, direction * -1.f, preferred.has_value()});
                if (graph.findEdgeIndex(a, b) < 0)
                    graph.addEdge(a, b);
            }
            return hydrogen_links;
        }

        void savePose(Occurrence& item)
        {
            if (item.is_target)
                setKetBoolProp(*item.monomer, expanded, true);
            if (!item.movable && !item.shifted)
                return;
            item.node->setPosition(drawingOrigin(item));
            if (item.movable && (item.is_target || item.geometry))
                item.monomer->setTransformation(item.transform);
        }

        KetMonomer* asMonomer(KetBaseMonomer& node)
        {
            return node.monomerType() == KetBaseMonomer::MonomerType::Monomer ? &static_cast<KetMonomer&>(node) : nullptr;
        }

        // What an arrangement is about besides its targets.
        enum class Scope
        {
            // The caller has chosen the monomers: a component stays in place unless it covers another one.
            chosen_monomers,
            // Whatever is new in the drawing; the rest keeps its place and moves only to make room.
            new_monomers,
            // The whole drawing: collapsed monomers linked to the targets follow the links as well.
            whole_drawing
        };

        // Gives the target monomers, numbered as those of the document, new poses and places. The others keep their poses.
        void arrange(KetDocument& mol, const std::set<size_t>& targets, Scope scope)
        {
            if (targets.empty())
                return;
            const auto& ids = mol.monomersIds();
            std::vector<Occurrence> occurrences(ids.size());
            std::unordered_map<std::string, Geometry> geometries;
            std::unordered_map<std::string, int> indices;
            Graph graph;
            for (size_t i = 0; i < ids.size(); ++i)
            {
                graph.addVertex();
                indices.emplace(ids[i], static_cast<int>(i));
                auto& item = occurrences[i];
                item.node = mol.getMonomerById(ids[i]).get();
                item.monomer = asMonomer(*item.node);
                item.position = item.node->position().value_or(Vec2f(0, 0));
                item.is_target = targets.count(i) > 0;
                const bool is_expanded = item.monomer && isKetBoolPropTrue(*item.monomer, expanded);
                item.movable = item.is_target && !is_expanded;
                if (!item.is_target && !is_expanded)
                    continue;
                const auto& tmpl = mol.templates().at(item.monomer->templateId());
                if (tmpl.atoms().empty())
                    continue;
                auto found = geometries.find(item.monomer->templateId());
                if (found == geometries.end())
                    found = geometries.emplace(item.monomer->templateId(), readGeometry(tmpl)).first;
                item.geometry = &found->second;
                if (is_expanded)
                    item.transform = item.monomer->getTransformation();
                if (item.is_target)
                    release(item);
            }

            const auto hydrogen_links = readConnections(mol, indices, graph, occurrences);
            if (scope == Scope::whole_drawing)
                for (const auto& members : componentsOf(graph))
                    if (hasTargets(members, occurrences))
                        for (int v : members)
                            if (!occurrences[v].geometry)
                                release(occurrences[v]);
            Blocks blocks;
            placeRings(graph, occurrences, blocks);
            collectKeptBlocks(occurrences, blocks);
            for (size_t i = 0; i < occurrences.size(); ++i)
                if (auto& item = occurrences[i]; item.geometry && item.displayed.empty())
                {
                    if (item.movable)
                        item.transform = orient(static_cast<int>(i), occurrences);
                    updateDisplayedPose(item);
                }
            for (const auto& members : componentsOf(graph))
                if (hasTargets(members, occurrences))
                    ComponentWalk(occurrences, blocks).run(members);

            const bool has_external_connections = std::any_of(mol.connections().begin(), mol.connections().end(), [](const KetConnection& connection) {
                return hasKetStrProp(connection.ep1(), monomerId) != hasKetStrProp(connection.ep2(), monomerId);
            });
            if (!has_external_connections)
            {
                // Join successfully arranged duplexes for packing only, after all ring and strand layout is finished.
                for (auto [a, b] : placeHydrogenPairedBranches(graph, hydrogen_links, occurrences))
                    graph.addEdge(a, b);
                separateComponents(graph, occurrences, scope == Scope::chosen_monomers);
            }

            for (auto& item : occurrences)
                savePose(item);
            mol.updateMolecule();
        }

        std::vector<int> monomerAtoms(const BaseMolecule& mol)
        {
            std::vector<int> result;
            for (int v : mol.vertices())
                if (mol.isTemplateAtom(v))
                    result.push_back(v);
            return result;
        }

        // Arranges the monomers of a molecule as those of a document, and draws them in place: objects of the API address atoms by index.
        void arrangeInMolecule(BaseMolecule& mol, const std::function<void(KetDocument&)>& arrange_document)
        {
            const auto atoms = monomerAtoms(mol);
            KetDocument document(mol);
            // A document made of a molecule lists the monomers in the order of its atoms.
            const auto& ids = document.monomersIds();
            if (ids.size() != atoms.size())
                throw Exception("monomer layout: the molecule has %d monomers, its document %d", static_cast<int>(atoms.size()), static_cast<int>(ids.size()));
            arrange_document(document);
            for (size_t i = 0; i < ids.size(); ++i)
            {
                auto& node = *document.getMonomerById(ids[i]);
                const Vec2f position = node.position().value_or(Vec2f(0, 0));
                mol.setAtomXyz(atoms[i], position.x, position.y, 0);
                const auto* monomer = asMonomer(node);
                if (!monomer || !isKetBoolPropTrue(*monomer, expanded))
                    continue;
                mol.setTemplateAtomTransform(atoms[i], monomer->getTransformation());
                mol.setTemplateAtomDisplayOption(atoms[i], DisplayOption::Expanded);
            }
        }
    }

    void indigoExpand(KetDocument& mol)
    {
        const auto& ids = mol.monomersIds();
        auto is_selected = [&](const std::string& id) {
            const auto* monomer = asMonomer(*mol.getMonomerById(id));
            return monomer && isKetBoolPropTrue(*monomer, selected);
        };
        const bool selected_only = std::any_of(ids.begin(), ids.end(), is_selected);
        std::set<size_t> targets;
        for (size_t i = 0; i < ids.size(); ++i)
            if (const auto* monomer = asMonomer(*mol.getMonomerById(ids[i]));
                monomer && !isKetBoolPropTrue(*monomer, expanded) && (!selected_only || is_selected(ids[i])))
                targets.insert(i);
        arrange(mol, targets, selected_only ? Scope::chosen_monomers : Scope::new_monomers);
    }

    void indigoExpand(BaseMolecule& mol)
    {
        if (!monomerAtoms(mol).empty())
            arrangeInMolecule(mol, [](KetDocument& document) { indigoExpand(document); });
    }

    void layoutExpandedMonomers(BaseMolecule& mol, const std::optional<std::set<int>>& atoms)
    {
        const auto monomers = monomerAtoms(mol);
        std::set<size_t> targets;
        for (size_t i = 0; i < monomers.size(); ++i)
            if (mol.getTemplateAtomDisplayOption(monomers[i]) == DisplayOption::Expanded && (!atoms || atoms->count(monomers[i])))
                targets.insert(i);
        if (!targets.empty())
            arrangeInMolecule(mol, [&](KetDocument& document) { arrange(document, targets, atoms ? Scope::chosen_monomers : Scope::whole_drawing); });
    }
} // namespace indigo
