#pragma once
#include <cstdint>
#include <vector>
#include <glad/gl.h>
#include <glm/glm.hpp>
#include "FastNoiseLite.h"

constexpr int CHUNK_SIZE = 16;
constexpr int CHUNK_VOLUME = CHUNK_SIZE * CHUNK_SIZE * CHUNK_SIZE;

// Integer division and modulo that round towards negative infinity, so that
// world coordinate -1 maps to chunk -1, local 15 (plain / and % give chunk 0, local -1).
constexpr int floorDiv(int a, int b) { return (a >= 0 ? a : a - b + 1) / b; }
constexpr int floorMod(int a, int b) { return a - floorDiv(a, b) * b; }

class World;

// A 16x16x16 section of the world. Columns of these are stacked vertically by World.
class Chunk {
public:
    glm::ivec3 position;   // in chunk coordinates
    bool modified = false; // edited by the player since it was generated

    explicit Chunk(glm::ivec3 position);
    ~Chunk();

    // Owns GL buffers: copying would delete them twice.
    Chunk(const Chunk&) = delete;
    Chunk& operator=(const Chunk&) = delete;

    uint8_t getVoxel(int x, int y, int z) const;
    void setVoxel(int x, int y, int z, uint8_t type);
    bool isInBounds(int x, int y, int z) const;
    bool isEmpty() const { return solidCount == 0; }

    void fillTerrain(const FastNoiseLite& noise);
    std::vector<uint8_t> copyVoxels() const;
    void loadVoxels(const std::vector<uint8_t>& data);

    void buildMesh(World* world = nullptr);
    bool hasMesh() const { return vertexCount > 0; }
    void render() const;

private:
    uint8_t voxels[CHUNK_VOLUME];
    int solidCount = 0; // number of non-air voxels, so empty sections can skip meshing

    unsigned int VAO = 0, VBO = 0; // created on first non-empty mesh
    int vertexCount = 0;

    int indexOf(int x, int y, int z) const;
    void addFace(std::vector<float>& vertices, float x, float y, float z, int face, int tileIndex, const int ao[4]);
};
