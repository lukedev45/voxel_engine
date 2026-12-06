#include "World.h"
#include <glm/gtc/matrix_transform.hpp>
#include <algorithm>
#include <cmath>

// All 8 horizontal neighbours. Meshing a section samples one block past its edges
// (faces and ambient occlusion), which reaches into the diagonal columns too.
static const glm::ivec2 COLUMN_NEIGHBORS[8] = {
    {1, 0}, {-1, 0}, {0, 1}, {0, -1},
    {1, 1}, {1, -1}, {-1, 1}, {-1, -1},
};

World::World() {
    noise.SetNoiseType(FastNoiseLite::NoiseType_OpenSimplex2);
    noise.SetFrequency(0.005f);
    noise.SetSeed(1337);
}

glm::ivec2 World::worldToColumn(const glm::vec3& worldPos) const {
    return glm::ivec2(
        (int)std::floor(worldPos.x / CHUNK_SIZE),
        (int)std::floor(worldPos.z / CHUNK_SIZE)
    );
}

bool World::isColumnLoaded(glm::ivec2 column) const {
    // Columns load whole, so the bottom section stands in for the column
    return chunks.find(glm::ivec3(column.x, 0, column.y)) != chunks.end();
}

void World::update(const glm::vec3& cameraPos) {
    glm::ivec2 cameraColumn = worldToColumn(cameraPos);

    // First call: synchronously load a small area so the first frame isn't empty.
    // One extra ring of terrain lets every column inside INITIAL_RADIUS mesh straight away.
    if (!initialized) {
        initialized = true;
        lastCameraColumn = cameraColumn;

        constexpr int INITIAL_RADIUS = 4;
        for (int x = -INITIAL_RADIUS - 1; x <= INITIAL_RADIUS + 1; x++)
            for (int z = -INITIAL_RADIUS - 1; z <= INITIAL_RADIUS + 1; z++)
                loadColumn(cameraColumn + glm::ivec2(x, z));

        for (int x = -INITIAL_RADIUS; x <= INITIAL_RADIUS; x++)
            for (int z = -INITIAL_RADIUS; z <= INITIAL_RADIUS; z++)
                tryMeshColumn(cameraColumn + glm::ivec2(x, z));

        rebuildLoadQueue(cameraColumn);
        return;
    }

    if (cameraColumn != lastCameraColumn) {
        lastCameraColumn = cameraColumn;
        rebuildLoadQueue(cameraColumn);
        unloadDistantColumns(cameraColumn);
    }

    processLoadQueue();
}

void World::loadColumn(glm::ivec2 column) {
    for (int sy = 0; sy < WORLD_HEIGHT_SECTIONS; sy++) {
        glm::ivec3 pos(column.x, sy, column.y);
        auto chunk = std::make_unique<Chunk>(pos);

        auto saved = editedChunks.find(pos);
        if (saved != editedChunks.end()) {
            chunk->loadVoxels(saved->second);
            chunk->modified = true;
            editedChunks.erase(saved);
        } else {
            chunk->fillTerrain(noise);
        }

        chunks[pos] = ChunkEntry{ std::move(chunk), ChunkState::TerrainReady };
    }
}

// Mesh a column's sections once it and all 8 neighbouring columns are loaded, so faces
// and AO along its edges are computed against real terrain instead of air.
void World::tryMeshColumn(glm::ivec2 column) {
    if (!isColumnLoaded(column)) return;
    for (const auto& offset : COLUMN_NEIGHBORS)
        if (!isColumnLoaded(column + offset))
            return;

    for (int sy = 0; sy < WORLD_HEIGHT_SECTIONS; sy++) {
        auto it = chunks.find(glm::ivec3(column.x, sy, column.y));
        if (it == chunks.end() || it->second.state == ChunkState::MeshReady) continue;
        it->second.chunk->buildMesh(this);
        it->second.state = ChunkState::MeshReady;
    }
}

void World::rebuildLoadQueue(glm::ivec2 cameraColumn) {
    loadQueue.clear();

    for (int x = -LOAD_RADIUS; x <= LOAD_RADIUS; x++) {
        for (int z = -LOAD_RADIUS; z <= LOAD_RADIUS; z++) {
            if (x * x + z * z > LOAD_RADIUS * LOAD_RADIUS)
                continue;

            glm::ivec2 column = cameraColumn + glm::ivec2(x, z);
            if (!isColumnLoaded(column))
                loadQueue.push_back(column);
        }
    }

    // Farthest first, so the nearest column is popped from the back
    std::sort(loadQueue.begin(), loadQueue.end(),
        [&cameraColumn](const glm::ivec2& a, const glm::ivec2& b) {
            glm::ivec2 da = a - cameraColumn, db = b - cameraColumn;
            return da.x * da.x + da.y * da.y > db.x * db.x + db.y * db.y;
        }
    );
}

void World::processLoadQueue() {
    int loaded = 0;

    while (!loadQueue.empty() && loaded < COLUMNS_PER_FRAME) {
        glm::ivec2 column = loadQueue.back();
        loadQueue.pop_back();

        if (isColumnLoaded(column))
            continue;

        loadColumn(column);

        // This column may have been the last missing neighbour of columns around it
        tryMeshColumn(column);
        for (const auto& offset : COLUMN_NEIGHBORS)
            tryMeshColumn(column + offset);

        loaded++;
    }
}

void World::unloadDistantColumns(glm::ivec2 cameraColumn) {
    for (auto it = chunks.begin(); it != chunks.end(); ) {
        int dx = it->first.x - cameraColumn.x;
        int dz = it->first.z - cameraColumn.y;

        if (dx * dx + dz * dz > UNLOAD_RADIUS * UNLOAD_RADIUS) {
            // Keep the player's edits so they come back when the chunk reloads
            if (it->second.chunk->modified)
                editedChunks[it->first] = it->second.chunk->copyVoxels();
            it = chunks.erase(it);
        } else {
            ++it;
        }
    }
}

void World::render(Shader& shader, const glm::mat4& view, const glm::mat4& projection) {
    shader.setMat4("view",       view);
    shader.setMat4("projection", projection);

    for (auto& [pos, entry] : chunks) {
        if (entry.state != ChunkState::MeshReady || !entry.chunk->hasMesh()) continue;

        glm::mat4 model = glm::translate(glm::mat4(1.0f), glm::vec3(pos * CHUNK_SIZE));
        shader.setMat4("model", model);

        entry.chunk->render();
    }
}

Chunk* World::getChunk(glm::ivec3 chunkPos) {
    auto it = chunks.find(chunkPos);
    if (it != chunks.end())
        return it->second.chunk.get();
    return nullptr;
}

void World::setVoxel(int worldX, int worldY, int worldZ, uint8_t type) {
    if (worldY < 0 || worldY >= WORLD_HEIGHT) return;

    glm::ivec3 chunkPos(
        floorDiv(worldX, CHUNK_SIZE),
        floorDiv(worldY, CHUNK_SIZE),
        floorDiv(worldZ, CHUNK_SIZE)
    );
    Chunk* chunk = getChunk(chunkPos);
    if (!chunk) return;

    chunk->setVoxel(floorMod(worldX, CHUNK_SIZE), floorMod(worldY, CHUNK_SIZE), floorMod(worldZ, CHUNK_SIZE), type);
    chunk->modified = true;

    // Rebuild every chunk whose mesh depends on this voxel: meshing looks one block past a
    // chunk's edges, so that's every chunk containing a block within 1 of it (up to 8, with diagonals).
    glm::ivec3 affected[27];
    int count = 0;
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            for (int dz = -1; dz <= 1; dz++) {
                glm::ivec3 pos(
                    floorDiv(worldX + dx, CHUNK_SIZE),
                    floorDiv(worldY + dy, CHUNK_SIZE),
                    floorDiv(worldZ + dz, CHUNK_SIZE)
                );
                if (std::find(affected, affected + count, pos) == affected + count)
                    affected[count++] = pos;
            }

    for (int i = 0; i < count; i++) {
        auto it = chunks.find(affected[i]);
        if (it != chunks.end() && it->second.state == ChunkState::MeshReady)
            it->second.chunk->buildMesh(this);
    }
}

RaycastHit World::raycast(const glm::vec3& origin, const glm::vec3& direction, float maxDistance) {
    RaycastHit result;

    // DDA voxel traversal algorithm
    glm::vec3 dir = glm::normalize(direction);

    glm::ivec3 blockPos(
        (int)floor(origin.x),
        (int)floor(origin.y),
        (int)floor(origin.z)
    );

    glm::ivec3 step(
        dir.x >= 0 ? 1 : -1,
        dir.y >= 0 ? 1 : -1,
        dir.z >= 0 ? 1 : -1
    );

    // Distance along the ray to reach the next voxel boundary on each axis
    glm::vec3 tMax(
        dir.x != 0 ? ((dir.x > 0 ? blockPos.x + 1 : blockPos.x) - origin.x) / dir.x : 1e30f,
        dir.y != 0 ? ((dir.y > 0 ? blockPos.y + 1 : blockPos.y) - origin.y) / dir.y : 1e30f,
        dir.z != 0 ? ((dir.z > 0 ? blockPos.z + 1 : blockPos.z) - origin.z) / dir.z : 1e30f
    );

    // How far along the ray we must move to cross one voxel on each axis
    glm::vec3 tDelta(
        dir.x != 0 ? (float)step.x / dir.x : 1e30f,
        dir.y != 0 ? (float)step.y / dir.y : 1e30f,
        dir.z != 0 ? (float)step.z / dir.z : 1e30f
    );

    float distance = 0.0f;

    while (distance < maxDistance) {
        uint8_t voxel = getVoxel(blockPos.x, blockPos.y, blockPos.z);
        if (voxel != 0) {
            result.hit = true;
            result.blockPos = blockPos;
            return result;
        }

        // Step to the next voxel boundary
        if (tMax.x < tMax.y && tMax.x < tMax.z) {
            distance = tMax.x;
            blockPos.x += step.x;
            tMax.x += tDelta.x;
            result.normal = glm::ivec3(-step.x, 0, 0);
        } else if (tMax.y < tMax.z) {
            distance = tMax.y;
            blockPos.y += step.y;
            tMax.y += tDelta.y;
            result.normal = glm::ivec3(0, -step.y, 0);
        } else {
            distance = tMax.z;
            blockPos.z += step.z;
            tMax.z += tDelta.z;
            result.normal = glm::ivec3(0, 0, -step.z);
        }
    }

    return result;
}

uint8_t World::getVoxel(int worldX, int worldY, int worldZ) {
    if (worldY < 0 || worldY >= WORLD_HEIGHT) return 0;

    Chunk* chunk = getChunk(glm::ivec3(
        floorDiv(worldX, CHUNK_SIZE),
        floorDiv(worldY, CHUNK_SIZE),
        floorDiv(worldZ, CHUNK_SIZE)
    ));
    if (!chunk) return 0;
    return chunk->getVoxel(floorMod(worldX, CHUNK_SIZE), floorMod(worldY, CHUNK_SIZE), floorMod(worldZ, CHUNK_SIZE));
}
