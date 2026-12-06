#pragma once
#include <memory>
#include <unordered_map>
#include <vector>
#include <glm/glm.hpp>
#include "Chunk.h"
#include "Shader.h"
#include "FastNoiseLite.h"

struct RaycastHit {
    bool hit = false;
    glm::ivec3 blockPos{0}; // world-space block coordinates of the hit block
    glm::ivec3 normal{0};   // face normal (place at blockPos + normal); zero if the ray started inside the block
};

struct IVec3Hash {
    size_t operator()(const glm::ivec3& v) const {
        size_t seed = 0;
        auto hash = std::hash<int>{};
        seed ^= hash(v.x) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        seed ^= hash(v.y) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        seed ^= hash(v.z) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
        return seed;
    }
};

enum class ChunkState {
    TerrainReady,  // voxel data filled, mesh not yet built
    MeshReady      // fully renderable
};

struct ChunkEntry {
    std::unique_ptr<Chunk> chunk;
    ChunkState state = ChunkState::TerrainReady;
};

// The world is a grid of columns, each a stack of WORLD_HEIGHT_SECTIONS chunks.
// Columns are always loaded and unloaded whole.
class World {
public:
    FastNoiseLite noise;

    static constexpr int LOAD_RADIUS           = 12; // in columns
    static constexpr int UNLOAD_RADIUS         = 14;
    static constexpr int COLUMNS_PER_FRAME     = 2;
    static constexpr int WORLD_HEIGHT_SECTIONS = 8;
    static constexpr int WORLD_HEIGHT          = WORLD_HEIGHT_SECTIONS * CHUNK_SIZE;

    World();

    void update(const glm::vec3& cameraPos);
    void render(Shader& shader, const glm::mat4& view, const glm::mat4& projection);

    Chunk* getChunk(glm::ivec3 chunkPos);
    uint8_t getVoxel(int worldX, int worldY, int worldZ);
    void setVoxel(int worldX, int worldY, int worldZ, uint8_t type);

    RaycastHit raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance = 8.0f);

private:
    std::unordered_map<glm::ivec3, ChunkEntry, IVec3Hash> chunks;

    // Voxels of player-edited chunks that have been unloaded, restored when they load again.
    std::unordered_map<glm::ivec3, std::vector<uint8_t>, IVec3Hash> editedChunks;

    std::vector<glm::ivec2> loadQueue; // columns waiting to load, nearest first
    glm::ivec2 lastCameraColumn{0};
    bool initialized = false;

    glm::ivec2 worldToColumn(const glm::vec3& worldPos) const;
    bool isColumnLoaded(glm::ivec2 column) const;
    void loadColumn(glm::ivec2 column);
    void tryMeshColumn(glm::ivec2 column);
    void rebuildLoadQueue(glm::ivec2 cameraColumn);
    void processLoadQueue();
    void unloadDistantColumns(glm::ivec2 cameraColumn);
};
