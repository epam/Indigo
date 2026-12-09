#include "molecule/mm_expand.h"

#include "graph/graph.h"
#include "math/algebra.h"
#include "molecule/ket_document.h"
#include "molecule/molecule.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <queue>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace indigo
{
    namespace
    {
        constexpr float DEFAULT_DIMENSION = 3.f;
        constexpr float CONNECTION_LENGTH = 1.f;

        struct Port
        {
            int atom;
            Vec2f anchor;
            std::optional<Vec2f> leaving;
            Vec2f outward;
            std::vector<int> leaving_atoms;
        };

        struct Geometry
        {
            std::unique_ptr<TGroup> group;
            Vec2f center;
            std::unordered_map<std::string, Port> ports;
            float dimension = DEFAULT_DIMENSION;
        };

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
            KetMonomer* monomer = nullptr;
            const Geometry* geometry = nullptr;
            Vec2f position{0, 0};
            Transformation transform;
            std::unique_ptr<BaseMolecule> displayed;
            std::vector<Neighbor> neighbors;
            std::unordered_set<int> removed_atoms;
            bool movable = false;
            bool centered_without_transform = false;
        };

        Vec2f inputPosition(const Occurrence& item)
        {
            auto position = item.monomer->position().value_or(Vec2f(0, 0));
            if (item.geometry && isKetBoolPropTrue(*item.monomer, expanded))
            {
                const auto& transform = item.monomer->getTransformation();
                position += transform.hasTransformation() ? transform.shift : item.geometry->center;
            }
            return position;
        }

        Geometry readGeometry(const MonomerTemplate& tmpl)
        {
            Geometry result;
            result.group = tmpl.getTGroup();
            auto& fragment = *result.group->fragment;
            Rect2f bounds;
            fragment.getBoundingBox(bounds);
            result.center = bounds.center();
            std::unordered_map<std::string, Vec2f> leaving_positions;
            for (const auto& entry : tmpl.attachmentPoints())
            {
                const auto& ap = entry.second;
                if (!fragment.hasVertex(ap.attachment_atom()))
                    continue;
                Vec2f anchor = fragment.getAtomXyz(ap.attachment_atom()).projectZ();
                std::optional<Vec2f> leaving_point;
                Vec2f outward = anchor - result.center;
                if (auto leaving = ap.leavingGroup(); leaving && !leaving->empty() && fragment.hasVertex(leaving->front()))
                {
                    Vec2f point = fragment.getAtomXyz(leaving->front()).projectZ();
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
            auto left = leaving_positions.find("R1"), right = leaving_positions.find("R2");
            if (left != leaving_positions.end() && right != leaving_positions.end())
                result.dimension = std::max(CONNECTION_LENGTH, (right->second - left->second).length());
            else if (leaving_positions.size() == 1)
                result.dimension = std::max(CONNECTION_LENGTH, 2.f * (leaving_positions.begin()->second - result.center).length());
            return result;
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
            if (first == "R2" && second == "R1")
                return Vec2f(1, 0);
            if (first == "R1" && second == "R2")
                return Vec2f(-1, 0);
            if (first == "R3" && second == "R1")
                return Vec2f(0, -1);
            if (first == "R1" && second == "R3")
                return Vec2f(0, 1);
            return std::nullopt;
        }

        Transformation orient(int index, const std::vector<Occurrence>& occurrences, const std::vector<bool>& ring_position, bool in_ring)
        {
            const auto& occurrence = occurrences[index];
            const bool backbone = !in_ring && std::any_of(occurrence.neighbors.begin(), occurrence.neighbors.end(),
                                                          [](const Neighbor& edge) { return edge.directed && is_zero(edge.direction.y); });
            const bool branch = !in_ring && !backbone && std::any_of(occurrence.neighbors.begin(), occurrence.neighbors.end(), [](const Neighbor& edge) {
                return edge.directed && edge.direction.y > 0;
            });
            Transformation best;
            double best_score = 0;
            for (auto flip : {Transformation::FlipType::none, Transformation::FlipType::vertical})
            {
                float dot = 0, cross = 0;
                auto fit = [&](Vec2f vector, const Vec2f& target, float weight = 1.f) {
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
                        if (ring_position[index] && ring_position[edge.index])
                        {
                            target = occurrences[edge.index].position - occurrence.position;
                            if (!target.normalize())
                                continue;
                        }
                        fit(edge.port->outward, target);
                    }
                if (backbone)
                {
                    const auto* r1 = findPort(occurrence, "R1");
                    const auto* r2 = findPort(occurrence, "R2");
                    const auto* r3 = findPort(occurrence, "R3");
                    if (r1 && r2)
                    {
                        axis = r2->anchor - r1->anchor;
                        Vec2f leaving_axis = r2->leaving.value_or(r2->anchor) - r1->leaving.value_or(r1->anchor);
                        if (is_zero(axis.lengthSqr()))
                            axis = leaving_axis;
                        fit(leaving_axis, Vec2f(1, 0), 2.f);
                    }
                    else if (const auto* port = r1 ? r1 : r2)
                        fit(port->anchor - occurrence.geometry->center, Vec2f(r1 ? -1.f : 1.f, 0), 2.f);
                    if (r1 && r1->leaving)
                        fit(*r1->leaving - r1->anchor, Vec2f(-1, 0));
                    if (r2 && r2->leaving)
                        fit(*r2->leaving - r2->anchor, Vec2f(1, 0));
                    if (r3)
                    {
                        Vec2f center = r1 && r2 ? (r1->anchor + r2->anchor) * 0.5f : occurrence.geometry->center;
                        fit(r3->anchor - center, Vec2f(0, -1), 2.f);
                    }
                }
                if (branch)
                    if (const auto* r1 = findPort(occurrence, "R1"))
                    {
                        fit(r1->anchor - occurrence.geometry->center, Vec2f(0, 1), 2.f);
                        fit(r1->outward, Vec2f(0, 1));
                    }
                double score = HYPOT(static_cast<double>(dot), static_cast<double>(cross));
                float rotation = ATAN2(cross, dot);
                if (axis.normalize())
                {
                    if (flip == Transformation::FlipType::vertical)
                        axis.y = -axis.y;
                    rotation = -ATAN2(axis.y, axis.x);
                    score = dot * axis.x - cross * axis.y;
                }
                if (flip == Transformation::FlipType::none || score > best_score + EPSILON)
                {
                    best_score = score;
                    best.rotate = rotation;
                    best.flip = flip;
                }
            }
            return best;
        }

        Vec2f portOffset(const Occurrence& occurrence, const Port* port)
        {
            if (!port || !occurrence.displayed)
                return Vec2f(0, 0);
            Vec2f offset = occurrence.displayed->getAtomXyz(port->atom).projectZ();
            if (occurrence.centered_without_transform)
                offset -= occurrence.geometry->center;
            return offset;
        }

        void setDisplayedPose(Occurrence& item, const Vec2f& anchor, const Port* port)
        {
            item.displayed = item.geometry->group->fragment->applyTransformation(item.transform, Vec2f(0, 0));
            item.centered_without_transform = !item.transform.hasTransformation();
            item.position = anchor - portOffset(item, port);
        }

        struct Footprint
        {
            std::vector<Vec2f> atoms;
            std::vector<std::pair<Vec2f, Vec2f>> bonds;
        };

        Footprint footprint(const Occurrence& item)
        {
            Footprint result;
            Vec2f origin = item.position;
            if (item.centered_without_transform)
                origin -= item.geometry->center;
            auto point = [&](int atom) { return origin + item.displayed->getAtomXyz(atom).projectZ(); };
            for (int atom : item.displayed->vertices())
                if (!item.removed_atoms.count(atom))
                    result.atoms.push_back(point(atom));
            for (int index : item.displayed->edges())
            {
                const auto& edge = item.displayed->getEdge(index);
                if (!item.removed_atoms.count(edge.beg) && !item.removed_atoms.count(edge.end))
                    result.bonds.emplace_back(point(edge.beg), point(edge.end));
            }
            return result;
        }

        bool overlaps(const Footprint& first, const Footprint& second)
        {
            constexpr float clearance = 0.25f;
            for (const auto& a : first.atoms)
            {
                for (const auto& b : second.atoms)
                    if ((a - b).lengthSqr() < clearance * clearance)
                        return true;
                for (const auto& bond : second.bonds)
                    if (Vec2f::distPointSegment(a, bond.first, bond.second) < clearance)
                        return true;
            }
            for (const auto& bond : first.bonds)
            {
                for (const auto& atom : second.atoms)
                    if (Vec2f::distPointSegment(atom, bond.first, bond.second) < clearance)
                        return true;
                for (const auto& other : second.bonds)
                    if (Vec2f::segmentsIntersectInternal(bond.first, bond.second, other.first, other.second))
                        return true;
            }
            return false;
        }

        bool crosses(const Footprint& first, const Footprint& second)
        {
            for (const auto& a : first.bonds)
                for (const auto& b : second.bonds)
                    if (Vec2f::segmentsIntersectInternal(a.first, a.second, b.first, b.second))
                        return true;
            return false;
        }

        void preserveExistingChains(Graph& graph, const std::vector<std::pair<int, int>>& hydrogen_links, std::vector<Occurrence>& occurrences)
        {
            const int count = graph.countComponents();
            const auto& components = graph.getDecomposition();
            std::vector<std::vector<int>> chains(count);
            std::vector<bool> acceptable(count, true);
            std::vector<Footprint> shapes(occurrences.size());
            for (int v : graph.vertices())
            {
                auto& item = occurrences[v];
                const int component = components[v];
                chains[component].push_back(v);
                if (!item.geometry || !item.monomer->position() || !isKetBoolPropTrue(*item.monomer, expanded) || !std::isfinite(item.position.x) ||
                    !std::isfinite(item.position.y))
                {
                    acceptable[component] = false;
                    continue;
                }
                item.transform = item.monomer->getTransformation();
                if (std::isfinite(item.transform.rotate) && std::isfinite(item.transform.shift.x) && std::isfinite(item.transform.shift.y))
                {
                    item.displayed = item.geometry->group->fragment->applyTransformation(item.transform, Vec2f(0, 0));
                    item.position = *item.monomer->position();
                    shapes[v] = footprint(item);
                }
                else
                    acceptable[component] = false;
            }

            for (int c = 0; c < count; ++c)
            {
                if (!acceptable[c])
                    continue;
                Footprint links;
                for (int v : chains[c])
                {
                    const auto& item = occurrences[v];
                    for (int other : chains[c])
                        if (other < v && overlaps(shapes[v], shapes[other]))
                            acceptable[c] = false;
                    for (const auto& edge : item.neighbors)
                    {
                        if (edge.index <= v)
                            continue;
                        const auto& next = occurrences[edge.index];
                        if (!edge.port || !edge.opposite)
                        {
                            acceptable[c] = false;
                            continue;
                        }
                        auto a = item.position + portOffset(item, edge.port);
                        auto b = next.position + portOffset(next, edge.opposite);
                        float length = (b - a).length();
                        if (length < 0.5f * CONNECTION_LENGTH || length > 2.f * CONNECTION_LENGTH)
                            acceptable[c] = false;
                        Footprint link;
                        link.bonds.emplace_back(a, b);
                        if (crosses(link, links))
                            acceptable[c] = false;
                        for (int other : chains[c])
                            if (other == v || other == edge.index ? crosses(link, shapes[other]) : overlaps(link, shapes[other]))
                                acceptable[c] = false;
                        links.bonds.emplace_back(a, b);
                    }
                }
            }

            // Keep duplexes together when either strand needs layout. Already facing partners can stay in place.
            for (auto [a, b] : hydrogen_links)
            {
                auto faces = [&](int v, int partner) {
                    const auto& item = occurrences[v];
                    const auto* port = findPort(item, "R1");
                    if (!item.displayed || !port || shapes[v].atoms.empty() || shapes[partner].atoms.empty())
                        return false;
                    Vec2f center(0, 0), other(0, 0);
                    for (const auto& p : shapes[v].atoms)
                        center += p;
                    for (const auto& p : shapes[partner].atoms)
                        other += p;
                    center.scale(1.f / shapes[v].atoms.size());
                    other.scale(1.f / shapes[partner].atoms.size());
                    return Vec2f::dot(item.position + portOffset(item, port) - center, other - center) < -EPSILON;
                };
                if (!faces(a, b) || !faces(b, a) || overlaps(shapes[a], shapes[b]))
                    acceptable[components[a]] = acceptable[components[b]] = false;
            }
            for (int c = 0; c < count; ++c)
                if (acceptable[c])
                    for (int d = c + 1; d < count; ++d)
                        if (acceptable[d])
                            for (int v : chains[c])
                                for (int w : chains[d])
                                    if (overlaps(shapes[v], shapes[w]))
                                        acceptable[d] = false;
            bool changed;
            do
            {
                changed = false;
                for (auto [a, b] : hydrogen_links)
                    if (acceptable[components[a]] != acceptable[components[b]])
                    {
                        acceptable[components[a]] = acceptable[components[b]] = false;
                        changed = true;
                    }
            } while (changed);

            for (int v : graph.vertices())
            {
                auto& item = occurrences[v];
                if (acceptable[components[v]])
                    item.movable = false;
                else if (item.movable && item.geometry)
                {
                    item.position = inputPosition(item);
                    item.displayed.reset();
                }
            }
        }

        bool placeRingBranches(const std::vector<int>& order, const Vec2f& center, double radius, std::vector<Occurrence>& occurrences,
                               std::vector<bool>& placed, const std::vector<bool>& in_ring)
        {
            std::vector<Footprint> occupied;
            Footprint links;
            for (size_t i = 0; i < order.size(); ++i)
            {
                const auto& parent = occurrences[order[i]];
                const auto& next = occurrences[order[(i + 1) % order.size()]];
                occupied.push_back(footprint(parent));
                links.bonds.emplace_back(parent.position + portOffset(parent, findPort(parent, "R2")), next.position + portOffset(next, findPort(next, "R1")));
            }

            bool prefer_inside = false;
            bool success = true;
            for (size_t i = 0; i < order.size(); ++i)
            {
                auto& parent = occurrences[order[i]];
                const auto* r3 = findPort(parent, "R3");
                for (const auto& edge : parent.neighbors)
                {
                    auto& branch = occurrences[edge.index];
                    if (placed[edge.index] || in_ring[edge.index] || !branch.movable || !edge.port || edge.port != r3 || !edge.directed ||
                        edge.direction.y >= 0 || !edge.opposite || branch.neighbors.size() != 1)
                        continue;
                    const auto* r1 = findPort(parent, "R1");
                    const auto* r2 = findPort(parent, "R2");
                    Vec2f left = parent.position + portOffset(parent, r1), right = parent.position + portOffset(parent, r2);
                    auto saved_transform = parent.transform;
                    for (bool inside : {prefer_inside, !prefer_inside})
                    {
                        parent.transform = saved_transform;
                        setDisplayedPose(parent, left, r1);
                        Vec2f radial = (left + right) * 0.5f - center;
                        if (!radial.normalize())
                            break;
                        auto anchor = parent.position + portOffset(parent, r3);
                        auto direction = radial * (inside ? -1.f : 1.f);
                        if (Vec2f::dot(anchor - (left + right) * 0.5f, direction) < 0)
                        {
                            // Reflect the parent across its attachment chord without moving R1 or R2.
                            float chord_angle = ATAN2(right.y - left.y, right.x - left.x);
                            if (is_zero((right - left).lengthSqr()))
                                chord_angle = ATAN2(-radial.x, radial.y);
                            parent.transform.rotate = 2 * chord_angle - saved_transform.rotate;
                            parent.transform.flip =
                                saved_transform.flip == Transformation::FlipType::none ? Transformation::FlipType::vertical : Transformation::FlipType::none;
                            setDisplayedPose(parent, left, r1);
                            anchor = parent.position + portOffset(parent, r3);
                        }
                        Vec2f facing = edge.opposite->outward;
                        if (is_zero(facing.lengthSqr()))
                            facing = edge.opposite->anchor - branch.geometry->center;
                        branch.transform = {};
                        if (!is_zero(facing.lengthSqr()))
                            branch.transform.rotate = ATAN2(-direction.y, -direction.x) - ATAN2(facing.y, facing.x);
                        auto endpoint = anchor + direction * CONNECTION_LENGTH;
                        setDisplayedPose(branch, endpoint, edge.opposite);
                        auto child_shape = footprint(branch);
                        auto parent_shape = footprint(parent);
                        Footprint connection;
                        connection.bonds.emplace_back(anchor, endpoint);
                        if (inside && std::any_of(child_shape.atoms.begin(), child_shape.atoms.end(),
                                                  [&](const Vec2f& point) { return (point - center).length() >= radius; }))
                            continue;
                        if (overlaps(child_shape, parent_shape) || overlaps(child_shape, links) || crosses(parent_shape, links) ||
                            crosses(connection, parent_shape) || crosses(connection, child_shape) || overlaps(connection, links) ||
                            std::any_of(occupied.begin(), occupied.end(), [&](const Footprint& shape) {
                                return &shape != &occupied[i] && (overlaps(child_shape, shape) || overlaps(parent_shape, shape) || overlaps(connection, shape));
                            }))
                            continue;
                        occupied[i] = std::move(parent_shape);
                        occupied.push_back(std::move(child_shape));
                        links.bonds.emplace_back(anchor, endpoint);
                        placed[edge.index] = true;
                        break;
                    }
                    if (!placed[edge.index])
                    {
                        success = false;
                        parent.transform = saved_transform;
                        setDisplayedPose(parent, left, r1);
                        branch.displayed.reset();
                    }
                    prefer_inside = !prefer_inside;
                }
            }
            for (size_t i = 0; i < occupied.size(); ++i)
                for (size_t j = 0; j < i; ++j)
                    if (overlaps(occupied[i], occupied[j]))
                        return false;
            return success;
        }

        bool placeBackboneRing(const List<int>& cycle, const Vec2f& center, std::vector<Occurrence>& occurrences, std::vector<bool>& placed,
                               const std::vector<bool>& in_ring)
        {
            std::unordered_set<int> members;
            for (int i = cycle.begin(); i != cycle.end(); i = cycle.next(i))
                members.insert(cycle[i]);
            const int start = *std::min_element(members.begin(), members.end());
            std::vector<int> order;
            std::vector<double> spans;
            double diameter = CONNECTION_LENGTH;
            int current = start;
            do
            {
                const auto& item = occurrences[current];
                const auto* r1 = findPort(item, "R1");
                const auto* r2 = findPort(item, "R2");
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

            auto arc = [](double chord, double radius) { return 2 * std::asin(std::min(1.0, chord / (2 * radius))); };
            auto sweep = [&](double radius, double bond) {
                double result = order.size() * arc(bond, radius);
                for (double span : spans)
                    result += arc(span, radius);
                return result;
            };
            std::vector<int> branches;
            for (int v : order)
                for (const auto& edge : occurrences[v].neighbors)
                    if (!members.count(edge.index) && !placed[edge.index] && edge.port && edge.port == findPort(occurrences[v], "R3") && edge.directed &&
                        edge.direction.y < 0 && edge.opposite && occurrences[edge.index].movable && occurrences[edge.index].neighbors.size() == 1)
                        branches.push_back(edge.index);

            for (float spacing : {1.f, 1.5f, 2.f, 3.f, 4.f})
            {
                double bond = spacing * CONNECTION_LENGTH;
                double max_chord = std::max(diameter, bond);
                double low = max_chord / 2;
                // If one template dominates the circumference, spread the extra distance across the links.
                if (sweep(low, bond) <= 2 * M_PI)
                {
                    double upper = diameter;
                    for (int i = 0; i < 48; ++i)
                    {
                        double mid = (bond + upper) / 2;
                        if (sweep(low, mid) <= 2 * M_PI)
                            bond = mid;
                        else
                            upper = mid;
                    }
                    bond = std::min(diameter, upper + EPSILON * diameter);
                }
                double high = max_chord * order.size();
                for (int i = 0; i < 48; ++i)
                {
                    double mid = (low + high) / 2;
                    if (sweep(mid, bond) > 2 * M_PI)
                        low = mid;
                    else
                        high = mid;
                }
                const double radius = (low + high) / 2;
                double angle = M_PI / 2;
                auto point = [&]() { return Vec2f(_2FLOAT(radius * std::cos(angle)), _2FLOAT(radius * std::sin(angle))); };
                Vec2f mean(0, 0);
                for (size_t i = 0; i < order.size(); ++i)
                {
                    auto& item = occurrences[order[i]];
                    item.transform = {};
                    const auto* r1 = findPort(item, "R1");
                    const auto* r2 = findPort(item, "R2");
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
                    if (const auto* r3 = findPort(item, "R3"))
                        side = r3->anchor - (r1->anchor + r2->anchor) * 0.5f;
                    if (Vec2f::cross(axis, side) < -EPSILON)
                    {
                        axis.y = -axis.y;
                        item.transform.flip = Transformation::FlipType::vertical;
                    }
                    Vec2f tangent(outward.y, -outward.x);
                    if (!is_zero(axis.length()))
                        item.transform.rotate = ATAN2(tangent.y, tangent.x) - ATAN2(axis.y, axis.x);
                    item.displayed = item.geometry->group->fragment->applyTransformation(item.transform, Vec2f(0, 0));
                    item.centered_without_transform = !item.transform.hasTransformation();
                    item.position = (left + right - portOffset(item, r1) - portOffset(item, r2)) * 0.5f;
                    mean += item.position;
                }
                // Preserve the original mean occurrence position, including when expanding again.
                Vec2f translation = center - mean * (1.f / order.size());
                for (int v : order)
                    occurrences[v].position += translation;
                if (branches.empty() || placeRingBranches(order, translation, radius, occurrences, placed, in_ring) || is_equal(spacing, 4.f))
                    break;
                for (int v : branches)
                {
                    placed[v] = false;
                    occurrences[v].displayed.reset();
                }
            }
            return true;
        }

        std::vector<std::pair<int, int>> placeHydrogenPairedBranches(Graph& graph, const std::vector<std::pair<int, int>>& hydrogen_links,
                                                                     const std::vector<bool>& in_ring, std::vector<Occurrence>& occurrences)
        {
            if (hydrogen_links.empty())
                return {};
            int count = graph.countComponents();
            const auto& components = graph.getDecomposition();
            std::vector<std::vector<int>> strands(count);
            for (int v : graph.vertices())
                strands[components[v]].push_back(v);

            const auto is_branch = [&](int v) {
                const auto& item = occurrences[v];
                return item.displayed && item.neighbors.size() == 1 && item.neighbors.front().directed && item.neighbors.front().direction.y > 0;
            };
            std::map<std::pair<int, int>, std::vector<std::pair<int, int>>> pairs;
            std::vector<std::set<int>> partners(count);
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
                auto eligible = [&](int strand) {
                    return std::all_of(strands[strand].begin(), strands[strand].end(),
                                       [&](int v) { return occurrences[v].movable && occurrences[v].displayed && !in_ring[v]; });
                };
                if (!eligible(upper) || !eligible(lower))
                    continue;
                // The covalent walk can shift a branch relative to its input row, depending on which vertex seeded the strand.
                double separation = 0;
                for (auto [a, b] : group.second)
                    separation += static_cast<double>(inputPosition(occurrences[a]).y) - inputPosition(occurrences[b]).y;
                if (is_zero(separation) ? strands[lower].front() < strands[upper].front() : separation < 0)
                    std::swap(upper, lower);

                // Turn the entire lower strand so its covalent geometry is unchanged and its bases face up.
                for (int v : strands[lower])
                {
                    auto& item = occurrences[v];
                    item.position.scale(-1.f);
                    item.transform.rotate += _2FLOAT(M_PI);
                    item.displayed = item.geometry->group->fragment->applyTransformation(item.transform, Vec2f(0, 0));
                    item.centered_without_transform = !item.transform.hasTransformation();
                }
                float dx = 0;
                auto attachmentX = [&](int v) {
                    const auto& item = occurrences[v];
                    return item.position.x + portOffset(item, item.neighbors.front().port).x;
                };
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
                    for (const auto& p : footprint(occurrences[v]).atoms)
                        upper_bottom = std::min(upper_bottom, p.y);
                for (int v : strands[lower])
                    for (const auto& p : footprint(occurrences[v]).atoms)
                        lower_top = std::max(lower_top, p.y);
                Vec2f translation(dx, upper_bottom - lower_top - CONNECTION_LENGTH);
                for (int v : strands[lower])
                    occurrences[v].position += translation;
                packed_links.push_back(group.second.front());
            }
            return packed_links;
        }

        void separateComponents(Graph& graph, std::vector<Occurrence>& occurrences)
        {
            int count = graph.countComponents();
            if (count < 2)
                return;
            const auto& components = graph.getDecomposition();
            struct Bounds
            {
                Vec2f lower, upper;
                bool initialized = false;
                bool movable = true;
                float shift = 0;
            };
            std::vector<Bounds> bounds(count);
            for (int v : graph.vertices())
            {
                const auto& item = occurrences[v];
                auto& box = bounds[components[v]];
                box.movable &= item.movable;
                Vec2f lower = item.position, upper = item.position;
                if (item.displayed)
                {
                    item.displayed->getBoundingBox(lower, upper);
                    Vec2f origin = item.position;
                    if (item.centered_without_transform)
                        origin -= item.geometry->center;
                    lower += origin;
                    upper += origin;
                }
                if (!box.initialized)
                {
                    box.lower = lower;
                    box.upper = upper;
                    box.initialized = true;
                }
                box.lower.min(lower);
                box.upper.max(upper);
            }
            std::vector<int> packed;
            for (int i = 0; i < count; ++i)
                if (!bounds[i].movable)
                    packed.push_back(i);
            for (int i = 0; i < count; ++i)
            {
                auto& box = bounds[i];
                if (!box.movable)
                    continue;
                bool moved;
                do
                {
                    moved = false;
                    for (int j : packed)
                    {
                        const auto& other = bounds[j];
                        if (box.lower.y >= other.upper.y + CONNECTION_LENGTH || box.upper.y <= other.lower.y - CONNECTION_LENGTH ||
                            box.lower.x + box.shift >= other.upper.x + other.shift + CONNECTION_LENGTH ||
                            box.upper.x + box.shift <= other.lower.x + other.shift - CONNECTION_LENGTH)
                            continue;
                        float shift = other.upper.x + other.shift + CONNECTION_LENGTH - box.lower.x;
                        if (shift > box.shift + EPSILON)
                        {
                            box.shift = shift;
                            moved = true;
                        }
                    }
                } while (moved);
                packed.push_back(i);
            }
            for (int v : graph.vertices())
                occurrences[v].position.x += bounds[components[v]].shift;
        }
    }

    void indigoExpand(KetDocument& mol)
    {
        const auto& ids = mol.monomersIds();
        if (ids.empty())
            return;

        const bool selected_only = std::any_of(ids.begin(), ids.end(), [&](const std::string& id) {
            const auto& monomer = *mol.getMonomerById(id);
            return monomer.monomerType() == KetBaseMonomer::MonomerType::Monomer && isKetBoolPropTrue(static_cast<const KetMonomer&>(monomer), selected);
        });
        std::unordered_map<std::string, Geometry> geometries;
        std::unordered_map<std::string, int> indices;
        std::vector<Occurrence> occurrences(ids.size());
        Graph graph;
        for (size_t i = 0; i < ids.size(); ++i)
        {
            graph.addVertex();
            indices.emplace(ids[i], static_cast<int>(i));
            auto& item = occurrences[i];
            auto& monomer = *mol.getMonomerById(ids[i]);
            item.position = monomer.position().value_or(Vec2f(0, 0));
            if (monomer.monomerType() != KetBaseMonomer::MonomerType::Monomer)
                continue;
            item.monomer = &static_cast<KetMonomer&>(monomer);
            item.movable = !selected_only || isKetBoolPropTrue(*item.monomer, selected);
            const auto& tmpl = mol.templates().at(item.monomer->templateId());
            if (!tmpl.atoms().empty() && (item.movable || isKetBoolPropTrue(*item.monomer, expanded)))
            {
                auto found = geometries.find(item.monomer->templateId());
                if (found == geometries.end())
                    found = geometries.emplace(item.monomer->templateId(), readGeometry(tmpl)).first;
                item.geometry = &found->second;
                if (item.movable)
                    item.position = inputPosition(item);
            }
        }

        bool has_external_connections = false;
        std::vector<std::pair<int, int>> hydrogen_links;
        for (const auto& connection : mol.connections())
        {
            const auto& first = connection.ep1();
            const auto& second = connection.ep2();
            const bool first_monomer = hasKetStrProp(first, monomerId), second_monomer = hasKetStrProp(second, monomerId);
            has_external_connections |= first_monomer != second_monomer;
            if (!first_monomer || !second_monomer)
                continue;
            const bool hydrogen = connection.connectionType() == KetConnectionHydro;
            if (!hydrogen &&
                (connection.connectionType() != KetConnectionSingle || !hasKetStrProp(first, attachmentPointId) || !hasKetStrProp(second, attachmentPointId)))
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

        preserveExistingChains(graph, hydrogen_links, occurrences);
        std::vector<bool> placed(ids.size()), ring_position(ids.size()), in_ring(ids.size());
        for (int c = 0, count = graph.sssrCount(); c < count; ++c)
        {
            const auto& cycle = graph.sssrVertices(c);
            if (cycle.size() < 3)
                continue;
            Vec2f center(0, 0);
            float radius = 0;
            bool free = true;
            double step = 2 * M_PI / cycle.size();
            for (int i = cycle.begin(); i != cycle.end(); i = cycle.next(i))
            {
                int v = cycle[i];
                in_ring[v] = true;
                free &= occurrences[v].movable && !placed[v];
                center += occurrences[v].position;
                float dimension = occurrences[v].geometry ? occurrences[v].geometry->dimension : DEFAULT_DIMENSION;
                radius = std::max(radius, _2FLOAT(dimension / (2 * std::sin(step / 2))));
            }
            if (!free)
                continue;
            center.scale(1.f / cycle.size());
            const bool backbone_ring = placeBackboneRing(cycle, center, occurrences, placed, in_ring);
            int ordinal = 0;
            for (int i = cycle.begin(); i != cycle.end(); i = cycle.next(i), ++ordinal)
            {
                int v = cycle[i];
                if (!backbone_ring)
                    occurrences[v].position = center + Vec2f(_2FLOAT(radius * std::cos(ordinal * step)), _2FLOAT(radius * std::sin(ordinal * step)));
                placed[v] = ring_position[v] = true;
            }
        }

        std::queue<int> pending;
        for (size_t i = 0; i < ids.size(); ++i)
        {
            auto& item = occurrences[i];
            if (!item.displayed)
            {
                if (item.movable)
                    item.transform = orient(static_cast<int>(i), occurrences, ring_position, in_ring[i]);
                else if (item.monomer)
                    item.transform = item.monomer->getTransformation();
                if (item.geometry)
                {
                    item.displayed = item.geometry->group->fragment->applyTransformation(item.transform, Vec2f(0, 0));
                    item.centered_without_transform = item.movable && !item.transform.hasTransformation();
                }
            }
            if (placed[i] || !item.movable)
            {
                placed[i] = true;
                pending.push(static_cast<int>(i));
            }
        }

        for (size_t seed = 0; seed < ids.size(); ++seed)
        {
            if (pending.empty() && !placed[seed])
            {
                placed[seed] = true;
                pending.push(static_cast<int>(seed));
            }
            while (!pending.empty())
            {
                int current = pending.front();
                pending.pop();
                const auto& item = occurrences[current];
                for (const auto& edge : item.neighbors)
                {
                    if (placed[edge.index])
                        continue;
                    auto& next = occurrences[edge.index];
                    if (edge.directed)
                    {
                        auto offset = portOffset(item, edge.port) - portOffset(next, edge.opposite);
                        float length = CONNECTION_LENGTH;
                        if (is_zero(edge.direction.y) && item.movable && !in_ring[current] && !in_ring[edge.index])
                            length = std::max(length, EPSILON * 2 - Vec2f::dot(offset, edge.direction));
                        next.position = item.position + offset + edge.direction * length;
                    }
                    else
                    {
                        float du = item.geometry ? item.geometry->dimension : DEFAULT_DIMENSION;
                        float dv = next.geometry ? next.geometry->dimension : DEFAULT_DIMENSION;
                        next.position = item.position + edge.direction * ((du + dv) * 0.5f);
                    }
                    placed[edge.index] = true;
                    pending.push(edge.index);
                }
            }
        }

        if (!selected_only && !has_external_connections)
        {
            for (auto [a, b] : placeHydrogenPairedBranches(graph, hydrogen_links, in_ring, occurrences))
                graph.addEdge(a, b);
            separateComponents(graph, occurrences);
        }

        for (auto& item : occurrences)
            if (item.movable)
            {
                setKetBoolProp(*item.monomer, expanded, true);
                if (item.centered_without_transform)
                    item.position -= item.geometry->center;
                item.monomer->setPosition(item.position);
                item.monomer->setTransformation(item.transform);
            }
        mol.updateMolecule();
    }
} // namespace indigo
