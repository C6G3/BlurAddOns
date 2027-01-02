#pragma once
// A 3D model of a car in the game's memory, as it is drawn: only what LampLook.cpp needs. The comments say where each thing is.

#include <cstddef>
#include <cstdint>

struct IDirect3DIndexBuffer9;
struct IDirect3DTexture9;
struct IDirect3DVertexBuffer9;

namespace blur {

/// What is drawn of a piece at one distance. Without vertices there is nothing of it.
struct PieceRange {
    std::uint32_t firstIndex, indexCount, leastVertex, vertexCount;
};
static_assert(sizeof(PieceRange) == 0x10);

/// Where the corners of a piece come from, and the values of its material.
struct PieceStream {
    std::int16_t buffer;    // 00  which vertex buffer
    std::int16_t stream;    // 02  as which stream
    std::uint32_t offset;   // 04  where the first corner is in there, in bytes
    std::uint32_t unknown08;
    std::uint32_t values;   // 0C  which MaterialValues. The upper four bits say in whose list: 0 is the model's own
};
static_assert(sizeof(PieceStream) == 0x10);

/// A part of the model that is drawn at once, with one material.
struct Piece {
    static constexpr int kTriangles = 4; ///< every three corners are one

    int effect;                 // 00
    int corner;                 // 04
    int primitive;              // 08
    int indices;                // 0C  which index buffer
    std::uint16_t element;      // 10  which part of the car it belongs to: see elementNumber()
    std::byte unknown12[0xE];
    const PieceRange* ranges;   // 20  from near to far
    int rangeCount;             // 24
    const PieceStream* streams; // 28
    int streamCount;            // 2C
};
static_assert(sizeof(Piece) == 0x30 && offsetof(Piece, element) == 0x10 && offsetof(Piece, ranges) == 0x20);

struct MaterialValues {
    std::uint16_t unknown00;
    std::uint16_t kind;    // 02  which MaterialKind, in the lower eleven bits
    const std::byte* data; // 04
};
static_assert(sizeof(MaterialValues) == 8);

struct MaterialInput {
    static constexpr std::uint32_t kPicture = 7;

    std::uint32_t unknown00[2];
    std::uint32_t type;   // 08
    std::uint16_t count;  // 0C
    std::uint16_t offset; // 0E  where it is in MaterialValues::data: of a picture its number
};
static_assert(sizeof(MaterialInput) == 0x10);

struct MaterialKind {
    const MaterialInput* inputs;
    int count;
    std::uint32_t unknown08;
};
static_assert(sizeof(MaterialKind) == 0xC);

struct Model {
    struct VertexBuffer {
        IDirect3DVertexBuffer9* const* buffer;
        std::uint32_t stride;
    };
    struct Picture {
        std::uint32_t unknown00;
        IDirect3DTexture9* picture; // 04  a plugin may have put another one here
    };

    std::byte unknown000[0x80];
    const Piece* pieces;                            // 080
    int pieceCount;                                 // 084
    std::byte unknown088[0x100];
    const MaterialValues* values;                   // 188
    std::byte unknown18C[0x34];
    IDirect3DIndexBuffer9* const* const* indexBuffers; // 1C0
    std::byte unknown1C4[4];
    const VertexBuffer* vertexBuffers;              // 1C8
    std::byte unknown1CC[4];
    const Picture* pictures;                        // 1D0
    std::byte unknown1D4[0x6C];
    const MaterialKind* kinds;                      // 240
};
static_assert(offsetof(Model, pieces) == 0x80 && offsetof(Model, values) == 0x188 && offsetof(Model, indexBuffers) == 0x1C0 && offsetof(Model, vertexBuffers) == 0x1C8);
static_assert(offsetof(Model, pictures) == 0x1D0 && offsetof(Model, kinds) == 0x240);

/// What Part::mesh is.
struct Mesh {
    std::byte unknown00[0xC];
    const Model* model; // 0C
};
static_assert(offsetof(Mesh, model) == 0xC);

/// By what Piece::element tells the parts of a car apart.
inline int elementNumber(const void* element) { return *reinterpret_cast<const int*>(static_cast<const std::byte*>(element) + 0x5C); }

} // namespace blur
