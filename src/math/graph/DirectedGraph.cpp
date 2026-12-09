#include "DirectedGraph.hpp"

#include <algorithm>
#include <stdexcept>

namespace math {

DirectedGraph::DirectedGraph(std::size_t vertexCount)
    : adjacency_(vertexCount) {}

void DirectedGraph::reset(std::size_t vertexCount) {
    adjacency_.assign(vertexCount, {});
}

std::size_t DirectedGraph::addVertex() {
    const std::size_t id = adjacency_.size();
    adjacency_.emplace_back();
    return id;
}

void DirectedGraph::addEdge(std::size_t from, std::size_t to) {
    if (from >= adjacency_.size() || to >= adjacency_.size()) {
        throw std::out_of_range("Sommet hors bornes dans DirectedGraph.");
    }
    auto& edges = adjacency_[from];
    if (std::find(edges.begin(), edges.end(), to) == edges.end()) {
        edges.push_back(to);
    }
}

const std::vector<std::size_t>& DirectedGraph::neighbors(std::size_t vertex) const {
    return adjacency_.at(vertex);
}

std::optional<std::vector<std::size_t>> DirectedGraph::findCycle() const {
    const std::size_t n = adjacency_.size();
    std::vector<Color> colors(n, Color::White);
    std::vector<std::size_t> stack;
    std::vector<std::size_t> cycle;

    for (std::size_t v = 0; v < n; ++v) {
        if (colors[v] == Color::White && dfsCycle(v, colors, stack, cycle)) {
            return cycle;
        }
    }
    return std::nullopt;
}

bool DirectedGraph::dfsCycle(std::size_t u,
                             std::vector<Color>& colors,
                             std::vector<std::size_t>& stack,
                             std::vector<std::size_t>& cycle) const {
    colors[u] = Color::Gray;
    stack.push_back(u);

    for (const std::size_t v : adjacency_[u]) {
        if (colors[v] == Color::Gray) {
            const auto it = std::find(stack.begin(), stack.end(), v);
            cycle.assign(it, stack.end());
            return true;
        }
        if (colors[v] == Color::White && dfsCycle(v, colors, stack, cycle)) {
            return true;
        }
    }

    stack.pop_back();
    colors[u] = Color::Black;
    return false;
}

} // namespace math
