#include "world/MapTopology.hpp"
#include <algorithm>

namespace
{
constexpr int NEIGHBOR_X[4] = {0, 0, -1, 1};
constexpr int NEIGHBOR_Y[4] = {-1, 1, 0, 0};
}

void MapTopology::build(const Map& map)
{
    width = static_cast<int>(map.getWidth());
    const int height = static_cast<int>(map.getHeight());
    const std::size_t cellCount = static_cast<std::size_t>(width) * height;

    landRegion.assign(cellCount, -1);
    waterBody.assign(cellCount, -1);
    regions.clear();

    int bodies = 0;
    std::vector<int> queue;
    queue.reserve(cellCount);

    // Componentes conexas (4-vecindad) de tierra y de agua por separado
    for (std::size_t start = 0; start < cellCount; ++start) {
        const bool water = map.getCellFromIndex(start).isWater;
        std::vector<int>& ids = water ? waterBody : landRegion;
        if (ids[start] != -1) continue;

        const int id = water ? bodies++ : static_cast<int>(regions.size());
        if (!water) regions.emplace_back();

        queue.clear();
        queue.push_back(static_cast<int>(start));
        ids[start] = id;

        for (std::size_t head = 0; head < queue.size(); ++head) {
            const int current = queue[head];
            const int cx = current % width;
            const int cy = current / width;
            for (int i = 0; i < 4; ++i) {
                const int nx = cx + NEIGHBOR_X[i];
                const int ny = cy + NEIGHBOR_Y[i];
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                const int neighbor = ny * width + nx;
                if (map.getCellFromIndex(neighbor).isWater != water || ids[neighbor] != -1) continue;
                ids[neighbor] = id;
                queue.push_back(neighbor);
            }
        }

        if (!water) {
            Region& region = regions.back();
            region.cells = queue;
            std::sort(region.cells.begin(), region.cells.end());
            region.neutralCells = static_cast<int>(region.cells.size());
        }
    }

    // Agua costera de cada región
    for (Region& region : regions) {
        for (int cell : region.cells) {
            const int cx = cell % width;
            const int cy = cell / width;
            for (int i = 0; i < 4; ++i) {
                const int nx = cx + NEIGHBOR_X[i];
                const int ny = cy + NEIGHBOR_Y[i];
                if (nx < 0 || ny < 0 || nx >= width || ny >= height) continue;
                const int neighbor = ny * width + nx;
                if (map.getCellFromIndex(neighbor).isWater) region.coastWater.push_back(neighbor);
            }
        }
        std::sort(region.coastWater.begin(), region.coastWater.end());
        region.coastWater.erase(std::unique(region.coastWater.begin(), region.coastWater.end()),
                                region.coastWater.end());
    }
}
