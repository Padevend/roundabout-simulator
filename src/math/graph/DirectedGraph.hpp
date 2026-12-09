#pragma once

#include <cstddef>
#include <optional>
#include <vector>

namespace math {

// Graphe orienté pour l'analyse des attentes et la détection de circuit (§6).
class DirectedGraph {
public:
    explicit DirectedGraph(std::size_t vertexCount = 0);

    void reset(std::size_t vertexCount);
    std::size_t addVertex();
    void addEdge(std::size_t from, std::size_t to);

    std::size_t vertexCount() const noexcept { return adjacency_.size(); }
    const std::vector<std::size_t>& neighbors(std::size_t vertex) const;

    // Retourne le premier circuit élémentaire trouvé [v0, v1, ..., vk] avec arête vk -> v0.
    std::optional<std::vector<std::size_t>> findCycle() const;

private:
    enum class Color { White, Gray, Black };

    bool dfsCycle(std::size_t u,
                  std::vector<Color>& colors,
                  std::vector<std::size_t>& stack,
                  std::vector<std::size_t>& cycle) const;

    std::vector<std::vector<std::size_t>> adjacency_;
};

} // namespace math
