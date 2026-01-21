//
// Created by creeper on 7/20/24.
//
#include <format>
#include <meshark/mesh-simplifier.h>

namespace meshark {

Vertex MeshSimplifier::collapseEdge(Edge e) {
    HalfEdge e12 = e->halfEdge();
    HalfEdge e21 = e12->twin;
    Vertex v1 = e12->tail;
    Vertex v2 = e12->tip;

    // Neighbors
    Face fX = e12->face;
    Face fY = e21->face;

    HalfEdge e2X, eX1, eX2, e1X;
    Vertex vX;
    if (fX) {
        e2X = e12->next;
        eX1 = e2X->next;
        eX2 = e2X->twin;
        e1X = eX1->twin;
        vX = e2X->tip;
        eX2->tip = v1; // Update tip to v1
    }

    HalfEdge e1Y, eY2, eY1, e2Y;
    Vertex vY;
    if (fY) {
        e1Y = e21->next;
        eY2 = e1Y->next;
        eY1 = e1Y->twin;
        e2Y = eY2->twin;
        vY = e1Y->tip;
        eY1->tip = v1; // Update tip to v1
    }

    // Determine the new half-edge for v1 BEFORE deleting anything
    HalfEdge new_v1_he{};
    if (fX) {
        new_v1_he = e1X;
    } else if (fY) {
        new_v1_he = eY2->twin; 
    } else {
        for (auto h : v1->outgoingHalfEdges()) {
            if (h != e12) {
                new_v1_he = h;
                break;
            }
        }
        if (!new_v1_he) {
            for (auto h : v2->outgoingHalfEdges()) {
                if (h != e21) {
                    new_v1_he = h;
                    break;
                }
            }
        }
    }

    // Redirect v2's neighbors to v1
    std::vector<HalfEdge> v2_outgoing;
    for (auto h : v2->outgoingHalfEdges()) {
        v2_outgoing.push_back(h);
    }

    for (auto h : v2_outgoing) {
        if (fX && h == e2X) continue;
        if (h == e21) continue;
        
        h->tail = v1;
        h->twin->tip = v1;
    }

    // Boundary Patching
    if (!fX) {
        HalfEdge prev_boundary{};
        for (auto h : v1->outgoingHalfEdges()) {
            if (!h->twin->face && h->twin->next == e12) {
                prev_boundary = h->twin;
                break;
            }
        }
        if (prev_boundary) {
            prev_boundary->next = e12->next;
        }
    }

    if (!fY) {
        HalfEdge prev_boundary{};
        for (auto h : v2_outgoing) { 
             if (!h->twin->face && h->twin->next == e21) {
                 prev_boundary = h->twin;
                 break;
             }
        }
        if (prev_boundary) {
            prev_boundary->next = e21->next;
        }
    }

    // Helper to bind two half-edges into one edge
    auto bind = [&](HalfEdge h1, HalfEdge h2) {
        h1->twin = h2;
        h2->twin = h1;

        eraseEdgeMapping(h1->edge);
        edge_collapse_cost.removeEdgeData(h1->edge);
        mesh.removeEdge(h1->edge);

        h1->edge = h2->edge;
        h2->edge->halfEdge() = h2;
    };

    if (fX) bind(e1X, eX2);
    if (fY) bind(eY1, e2Y);

    // Remove faces and internal half-edges
    if (fX) {
        mesh.removeFace(fX);
        mesh.removeHalfEdge(eX1);
        mesh.removeHalfEdge(e2X);
    }
    mesh.removeHalfEdge(e12);

    if (fY) {
        mesh.removeFace(fY);
        mesh.removeHalfEdge(eY2);
        mesh.removeHalfEdge(e1Y);
    }
    mesh.removeHalfEdge(e21);

    // Update vertex half-edge pointers
    if (new_v1_he) v1->halfEdge() = new_v1_he;
    if (fX) vX->halfEdge() = eX2;
    if (fY) vY->halfEdge() = eY1;

    // Remove v2 and the original edge e
    Q.removeVertexData(v2);
    mesh.removeVertex(v2);

    eraseEdgeMapping(e);
    edge_collapse_cost.removeEdgeData(e);
    mesh.removeEdge(e);

    return v1;
}

MeshSimplifier::MinCostEdgeCollapsingResult
MeshSimplifier::collapseMinCostEdge() {
    auto min_cost_edge = cost_edge_map.begin()->second;
    if (mesh.isCollapsable(min_cost_edge)) {
        auto optimal_pos = computeOptimalCollapsePosition(min_cost_edge);
        auto vertex = collapseEdge(min_cost_edge);
        updateVertexPos(vertex, optimal_pos);
        return {Edge(), true};
    } else {
        return {min_cost_edge, false};
    }
}

Real MeshSimplifier::computeEdgeCost(Edge e) const {
    auto v1 = e->firstVertex();
    auto v2 = e->secondVertex();
    auto qmat = Q(v1) + Q(v2);
    auto merged = computeOptimalCollapsePosition(e);
    auto homo = glm::vec4(merged, 1.0f);
    auto cost = glm::dot(homo, qmat * homo);
    return cost;
}

void MeshSimplifier::runSimplify(Real alpha) {
    for (auto v : mesh.vertices())
        Q(v) = computeQuadricMatrix(v);
    for (auto e : mesh.edges()) {
        edge_collapse_cost(e) = computeEdgeCost(e);
        cost_edge_map.insert({edge_collapse_cost(e), e});
    }
    int round = 0;
    while (mesh.numEdges() > alpha * num_original_edges) {
        auto result = collapseMinCostEdge();
        round++;
        // std::cout << std::format("Round {}: ", round);
        if (!result.is_collapsable) {
            auto e = result.failed_edge;
            updateEdgeCost(e, std::numeric_limits<Real>::infinity());
            // std::cout << "Min-cost edge is not collapsable, skip\n";
            continue;
        }
        // std::cout << std::format("{} edges left\n", mesh.numEdges());
    }
}

glm::vec3 MeshSimplifier::computeOptimalCollapsePosition(Edge e) const {
    auto v1 = e->firstVertex();
    auto v2 = e->secondVertex();
    glm::mat4 qmat = Q(v1) + Q(v2);
    glm::mat3 coef(qmat);
    glm::vec3 rhs(qmat[3][0], qmat[3][1], qmat[3][2]);
    if (std::abs(glm::determinant(coef)) < 1e-6) {
        return (mesh.pos(v1) + mesh.pos(v2)) * 0.5f;
    }
    auto pos = -glm::inverse(coef) * rhs;
    return pos;
}

void MeshSimplifier::updateVertexPos(Vertex v, const glm::vec3 &pos) {
    mesh.setVertexPos(v, pos);
    Q(v) = computeQuadricMatrix(v);
    for (auto h : v->outgoingHalfEdges()) {
        Q(h->tip) = computeQuadricMatrix(h->tip);
    }
    for (auto h : v->outgoingHalfEdges()) {
        for (auto h2 : h->tip->outgoingHalfEdges()) {
            auto e = h2->edge;
            updateEdgeCost(e, computeEdgeCost(e));
        }
    }
}

glm::mat4 MeshSimplifier::computeQuadricMatrix(Vertex v) const {
    auto result = glm::mat4(0.0f);
    for (auto h : v->outgoingHalfEdges()) {
        auto f = h->face;
        if (f) {
            auto n = glm::normalize(mesh.normal(f));
            auto p = mesh.pos(h->tip);
            Real d = -glm::dot(n, p);
            glm::vec4 plane(n, d);
            result += glm::outerProduct(plane, plane);
        }
        
        // Boundary Penalty Plane
        // If the *twin* has no face, then 'h' is an edge on the boundary loop.
        // We want to constrain v to stay on the line defined by this edge.
        if (!h->twin->face && f) {
             // Vector along the boundary edge
             auto p1 = mesh.pos(v);
             auto p2 = mesh.pos(h->tip);
             auto edge_vec = p2 - p1;
             
             // Normal of the triangle adjacent to the boundary
             auto face_normal = glm::normalize(mesh.normal(f));
             
             // The penalty plane is perpendicular to the face and contains the edge.
             // Its normal is the cross product of the edge vector and the face normal.
             auto penalty_normal = glm::cross(edge_vec, face_normal);
             
             // Safety check for degenerate geometry
             if (glm::length(penalty_normal) > 1e-6f) {
                 penalty_normal = glm::normalize(penalty_normal);
                 Real d = -glm::dot(penalty_normal, p1);
                 glm::vec4 plane(penalty_normal, d);
                 
                 // High weight to penalize moving away from the boundary
                 const Real boundary_weight = 1000.0; 
                 result += static_cast<float>(boundary_weight) * glm::outerProduct(plane, plane);
             }
        }
    }
    return result;
}

void MeshSimplifier::eraseEdgeMapping(Edge e) {
    Real cost = edge_collapse_cost(e);
    auto range = cost_edge_map.equal_range(cost);
    assert(range.first != cost_edge_map.end());
    for (auto it = range.first; it != range.second; ++it) {
        if (it->second == e) {
            cost_edge_map.erase(it);
            break;
        }
    }
}
} // namespace meshark
