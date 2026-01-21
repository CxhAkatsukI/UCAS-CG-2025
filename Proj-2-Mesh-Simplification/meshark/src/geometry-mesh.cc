//
// Created by creeper on 7/22/24.
//
#include <format>
#include <fstream>
#include <iostream>
#include <map>
#include <meshark/geometry-mesh.h>
#include <meshark/mesh-io.h>

namespace meshark {

void GeometryMesh::buildFromWavefrontObj(const WavefrontObj &obj) {
    for (auto v : obj.positions)
        createVertex(v);
    std::map<std::pair<int, int>, int> half_edge_indices{};
    for (int i = 0; i < obj.face_splits.size() - 1; i++) {
        int start = obj.face_splits[i];
        int end = obj.face_splits[i + 1];
        HalfEdge prev, starter;
        auto f = createFace(glm::vec3());
        for (int j = start; j < end; j++) {
            int nxt = j == end - 1 ? start : j + 1;
            auto h = createHalfEdge();
            
            // Explicitly initialize pointers
            h->twin = nullHalfEdge();
            h->next = nullHalfEdge();
            
            int cur = obj.face_vertices[j].v;
            int next = obj.face_vertices[nxt].v;
            h->tail = vertex(cur);
            vertex(cur)->halfEdge() = h;
            h->tip = vertex(next);
            h->face = f;
            if (prev)
                prev->next = h;
            else
                starter = h;
            prev = h;
            assert(!half_edge_indices.contains({cur, next}));
            half_edge_indices[{cur, next}] = numHalfEdges() - 1;
            if (half_edge_indices.contains({next, cur})) {
                auto rev = halfEdge(half_edge_indices[{next, cur}]);
                h->twin = rev;
                h->edge = rev->edge;
                rev->twin = h;
            } else {
                auto e = createEdge();
                h->edge = e;
                e->halfEdge() = h;
            }
        }
        prev->next = starter;
        f->halfEdge() = starter;
        normals(f) = computeFaceNormal(f);
    }

    // Handle Boundaries
    std::vector<HalfEdge> open_half_edges;
    for (auto h : halfEdges()) {
        if (!h->twin) {
            open_half_edges.push_back(h);
        }
    }

    std::vector<HalfEdge> boundary_half_edges;
    boundary_half_edges.reserve(open_half_edges.size());

    for (auto h : open_half_edges) {
        auto hb = createHalfEdge();
        hb->twin = h;
        h->twin = hb;
        
        hb->tail = h->tip;
        hb->tip = h->tail;
        hb->edge = h->edge;
        hb->face = nullFace();
        
        boundary_half_edges.push_back(hb);
    }

    // Link boundary half-edges
    // Map: start_vertex_index -> boundary_half_edge
    std::map<int, HalfEdge> boundary_map;
    for (auto hb : boundary_half_edges) {
        boundary_map[index(hb->tail)] = hb;
    }

    for (auto hb : boundary_half_edges) {
        // The next boundary edge should start where this one ends
        int tip_idx = index(hb->tip);
        if (boundary_map.count(tip_idx)) {
            hb->next = boundary_map[tip_idx];
        } else {
            // This happens if the boundary is not a closed loop (e.g. non-manifold geometry or isolated edges)
            // Ideally we should warn, but for now we leave next as nullptr or handle gracefully
            hb->next = nullHalfEdge(); 
        }
    }
}

void GeometryMesh::writeWavefrontObj(const std::filesystem::path &path) const {
    std::ofstream file(path);
    if (!file.is_open()) {
        std::cerr << "Failed to open file: " << path << std::endl;
        return;
    }
    for (auto v : vertices()) {
        auto p = position(v);
        file << std::format("v {} {} {}", p.x, p.y, p.z) << std::endl;
    }
    for (auto f : faces()) {
        file << "f ";
        for (auto h : f->boundaryHalfEdges()) {
            auto v = index(h->tail) + 1;
            file << v << " ";
        }
        file << "\n";
    }
    file.close();
}
} // namespace meshark
