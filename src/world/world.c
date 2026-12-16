#include "raylib.h"
#include "raymath.h"
#include "world.h"

#include <math.h>
#include <stdbool.h>
#include <stddef.h>

#define CHUNK_SIZE 16
#define HEIGHTMAP_CHUNK_SPAN 500.0f
#define HEIGHTMAP_HEIGHT_SCALE 120.0f

#define VIEW_RADIUS 16
#define GRID_SIZE (VIEW_RADIUS * 2 + 1)

#define TEXTURE_TILE_SIZE 8.0f

#define TERRAIN_BASE_R 205
#define TERRAIN_BASE_G 210
#define TERRAIN_BASE_B 175

#define LIGHT_STRENGTH 0.32f
#define AMBIENT_LIGHT 0.68f

typedef struct TerrainChunk
{
    int chunkX;
    int chunkZ;

    Mesh mesh;

    bool loaded;

} TerrainChunk;

static TerrainChunk chunks[GRID_SIZE][GRID_SIZE];

static Material terrainMaterial;

static bool worldReady = false;

static Texture2D terrainTexture = {0};
static Shader terrainShader = {0};
static Image terrainHeightmap = {0};
static bool terrainHeightmapReady = false;

static float ProceduralTerrainHeight(float worldX, float worldZ)
{

    float zone =
        sinf(worldX * 0.012f + 1.3f) *
        cosf(worldZ * 0.0009f + 0.7f);

    zone = (zone + 1.0f) * 0.5f;

    zone = zone * zone * (3.0f - 2.0f * zone);

    float relief = 0.0f;

    relief +=
        sinf(worldX * 0.05f) *
        cosf(worldZ * 0.05f) * 8.0f;

    relief +=
        sinf(worldX * 0.15f + worldZ * 0.1f) * 2.0f;

    float detail =
        cosf(worldZ * 0.12f + worldX * 0.09f) * 0.35f;

    return (relief + detail) * zone;
}

static float TerrainHeightFromMap(float worldX, float worldZ)
{
    const float mapWorldSize = HEIGHTMAP_CHUNK_SPAN * CHUNK_SIZE;
    float u = worldX / mapWorldSize + 0.5f;
    float v = worldZ / mapWorldSize + 0.5f;
    u -= floorf(u);
    v -= floorf(v);

    float mapX = u * (terrainHeightmap.width - 1);
    float mapZ = v * (terrainHeightmap.height - 1);

    int x0 = (int)floorf(mapX);
    int z0 = (int)floorf(mapZ);
    int x1 = (x0 + 1 < terrainHeightmap.width) ? x0 + 1 : x0;
    int z1 = (z0 + 1 < terrainHeightmap.height) ? z0 + 1 : z0;
    float tx = mapX - x0;
    float tz = mapZ - z0;

    float h00 = GetImageColor(terrainHeightmap, x0, z0).r / 255.0f;
    float h10 = GetImageColor(terrainHeightmap, x1, z0).r / 255.0f;
    float h01 = GetImageColor(terrainHeightmap, x0, z1).r / 255.0f;
    float h11 = GetImageColor(terrainHeightmap, x1, z1).r / 255.0f;
    float top = h00 + (h10 - h00) * tx;
    float bottom = h01 + (h11 - h01) * tx;
    float height = top + (bottom - top) * tz;

    // Fade the height to the same baseline at each tile edge so repeats join smoothly.
    const float seamWidth = 0.02f;
    float edgeDistance = fminf(fminf(u, 1.0f - u),
                               fminf(v, 1.0f - v));
    float fade = Clamp(edgeDistance / seamWidth, 0.0f, 1.0f);
    fade = fade * fade * (3.0f - 2.0f * fade);

    return (height - 0.5f) * HEIGHTMAP_HEIGHT_SCALE * fade;
}

static float TerrainHeight(float worldX, float worldZ)
{
    if (terrainHeightmapReady)
        return TerrainHeightFromMap(worldX, worldZ);

    return ProceduralTerrainHeight(worldX, worldZ);
}

float WorldGetHeight(float x, float z)
{
    return TerrainHeight(x, z);
}

bool WorldRaycastTerrain(Ray ray, float maxDistance, Vector3 *hitPoint)
{
    const float stepSize = 0.5f;
    float previousDistance = 0.0f;
    float previousGap = ray.position.y - TerrainHeight(ray.position.x, ray.position.z);

    if (previousGap <= 0.0f)
    {
        if (hitPoint != NULL)
            *hitPoint = ray.position;
        return true;
    }

    for (float distance = stepSize; distance <= maxDistance; distance += stepSize)
    {
        Vector3 point = Vector3Add(ray.position, Vector3Scale(ray.direction, distance));
        float gap = point.y - TerrainHeight(point.x, point.z);

        if (gap <= 0.0f && previousGap > 0.0f)
        {
            float low = previousDistance;
            float high = distance;
            for (int iteration = 0; iteration < 8; iteration++)
            {
                float middle = (low + high) * 0.5f;
                Vector3 sample = Vector3Add(ray.position,
                                            Vector3Scale(ray.direction, middle));
                float sampleGap = sample.y - TerrainHeight(sample.x, sample.z);
                if (sampleGap > 0.0f)
                    low = middle;
                else
                    high = middle;
            }

            if (hitPoint != NULL)
                *hitPoint = Vector3Add(ray.position,
                                       Vector3Scale(ray.direction, high));
            return true;
        }

        previousDistance = distance;
        previousGap = gap;
    }

    return false;
}

static int PositiveModulo(int value, int divisor)
{
    int remainder = value % divisor;

    return remainder < 0
               ? remainder + divisor
               : remainder;
}

static void FreeMeshMemory(Mesh *mesh)
{
    if (mesh->vertices)
        MemFree(mesh->vertices);

    if (mesh->normals)
        MemFree(mesh->normals);

    if (mesh->texcoords)
        MemFree(mesh->texcoords);

    if (mesh->colors)
        MemFree(mesh->colors);

    mesh->vertices = NULL;
    mesh->normals = NULL;
    mesh->texcoords = NULL;
    mesh->colors = NULL;
}

static void UnloadTerrainChunk(TerrainChunk *chunk)
{
    if (!chunk->loaded)
        return;

    UnloadMesh(chunk->mesh);

    *chunk = (TerrainChunk){0};
}

static void AddTriangle(
    Mesh *mesh,
    int *vertexIndex,
    Vector3 a,
    Vector3 b,
    Vector3 c,
    Vector3 normalA,
    Vector3 normalB,
    Vector3 normalC,
    float originX,
    float originZ,
    Vector3 lightDirection)
{

    Vector3 vertices[3] = {
        a, b, c};
    Vector3 normals[3] = {
        normalA, normalB, normalC};

    for (int i = 0; i < 3; i++)
    {
        int vertex = (*vertexIndex)++;

        Vector3 position = vertices[i];

        Vector3 normal = normals[i];

        float light = Vector3DotProduct(normal, lightDirection);
        if (light < 0.0f)
            light = 0.0f;

        float brightness = AMBIENT_LIGHT + LIGHT_STRENGTH * light;
        Color color = {
            (unsigned char)(TERRAIN_BASE_R * brightness),
            (unsigned char)(TERRAIN_BASE_G * brightness),
            (unsigned char)(TERRAIN_BASE_B * brightness),
            255};

        mesh->vertices[vertex * 3 + 0] = position.x;
        mesh->vertices[vertex * 3 + 1] = position.y;
        mesh->vertices[vertex * 3 + 2] = position.z;

        mesh->normals[vertex * 3 + 0] = normal.x;
        mesh->normals[vertex * 3 + 1] = normal.y;
        mesh->normals[vertex * 3 + 2] = normal.z;

        mesh->colors[vertex * 4 + 0] = color.r;
        mesh->colors[vertex * 4 + 1] = color.g;
        mesh->colors[vertex * 4 + 2] = color.b;
        mesh->colors[vertex * 4 + 3] = color.a;

        mesh->texcoords[vertex * 2 + 0] =
            (originX + position.x) / TEXTURE_TILE_SIZE;

        mesh->texcoords[vertex * 2 + 1] =
            (originZ + position.z) / TEXTURE_TILE_SIZE;
    }
}

static bool CreateChunkMesh(TerrainChunk *chunk)
{
    const int resolution = CHUNK_SIZE + 1;

    const int quadCount =
        CHUNK_SIZE * CHUNK_SIZE;

    const int vertexCount = quadCount * 6;

    Mesh mesh = {0};

    mesh.vertexCount = vertexCount;
    mesh.triangleCount = quadCount * 2;

    mesh.vertices = MemAlloc(
        vertexCount * 3 * sizeof(float));

    mesh.normals = MemAlloc(
        vertexCount * 3 * sizeof(float));

    mesh.texcoords = MemAlloc(
        vertexCount * 2 * sizeof(float));

    mesh.colors = MemAlloc(
        vertexCount * 4 * sizeof(unsigned char));

    if (!mesh.vertices ||
        !mesh.normals ||
        !mesh.texcoords ||
        !mesh.colors)
    {
        TraceLog(
            LOG_ERROR,
            "Failed to allocate chunk memory.");

        FreeMeshMemory(&mesh);
        return false;
    }

    float heights[CHUNK_SIZE + 3][CHUNK_SIZE + 3];
    Vector3 normals[CHUNK_SIZE + 1][CHUNK_SIZE + 1];

    float originX =
        (float)(chunk->chunkX * CHUNK_SIZE);

    float originZ =
        (float)(chunk->chunkZ * CHUNK_SIZE);

    for (int x = -1; x <= CHUNK_SIZE + 1; x++)
    {
        for (int z = -1; z <= CHUNK_SIZE + 1; z++)
        {
            float worldX = originX + x;
            float worldZ = originZ + z;

            heights[x + 1][z + 1] = TerrainHeight(
                worldX,
                worldZ);
        }
    }

    for (int x = 0; x < resolution; x++)
    {
        for (int z = 0; z < resolution; z++)
        {
            float slopeX = (heights[x + 2][z + 1] -
                            heights[x][z + 1]) *
                           0.5f;
            float slopeZ = (heights[x + 1][z + 2] -
                            heights[x + 1][z]) *
                           0.5f;
            normals[x][z] = Vector3Normalize(
                (Vector3){-slopeX, 1.0f, -slopeZ});
        }
    }

    Vector3 lightDirection = Vector3Normalize(
        (Vector3){0.5f, 1.0f, 0.3f});

    int vertexIndex = 0;

    for (int x = 0; x < CHUNK_SIZE; x++)
    {
        for (int z = 0; z < CHUNK_SIZE; z++)
        {

            Vector3 a = {
                (float)x,
                heights[x + 1][z + 1],
                (float)z};

            Vector3 b = {
                (float)x + 1.0f,
                heights[x + 2][z + 1],
                (float)z};

            Vector3 c = {
                (float)x,
                heights[x + 1][z + 2],
                (float)z + 1.0f};

            Vector3 d = {
                (float)x + 1.0f,
                heights[x + 2][z + 2],
                (float)z + 1.0f};

            AddTriangle(
                &mesh,
                &vertexIndex,
                a, c, b,
                normals[x][z],
                normals[x][z + 1],
                normals[x + 1][z],
                originX,
                originZ,
                lightDirection);

            AddTriangle(
                &mesh,
                &vertexIndex,
                b, c, d,
                normals[x + 1][z],
                normals[x][z + 1],
                normals[x + 1][z + 1],
                originX,
                originZ,
                lightDirection);
        }
    }

    if (vertexIndex != vertexCount)
    {
        TraceLog(
            LOG_ERROR,
            "Invalid chunk vertex count.");

        FreeMeshMemory(&mesh);
        return false;
    }

    UploadMesh(&mesh, false);

    chunk->mesh = mesh;
    chunk->loaded = true;

    return true;
}

static bool CreateChunk(int chunkX, int chunkZ)
{
    int slotX = PositiveModulo(chunkX, GRID_SIZE);
    int slotZ = PositiveModulo(chunkZ, GRID_SIZE);

    TerrainChunk *chunk = &chunks[slotX][slotZ];

    UnloadTerrainChunk(chunk);

    chunk->chunkX = chunkX;
    chunk->chunkZ = chunkZ;

    if (!CreateChunkMesh(chunk))
    {
        *chunk = (TerrainChunk){0};
        return false;
    }

    TraceLog(
        LOG_INFO,
        "Chunk created: %d, %d",
        chunkX,
        chunkZ);

    return true;
}

void WorldInit(void)
{
    if (worldReady)
        return;

    terrainMaterial = LoadMaterialDefault();

    if (terrainMaterial.maps == NULL)
    {
        TraceLog(LOG_ERROR, "Failed to create material.");
        return;
    }

    terrainHeightmap = LoadImage("assets/terrain-heightmap.png");
    if (terrainHeightmap.data != NULL)
    {
        ImageFormat(&terrainHeightmap, PIXELFORMAT_UNCOMPRESSED_GRAYSCALE);
        terrainHeightmapReady = true;
        TraceLog(LOG_INFO, "Terrain heightmap loaded: %d x %d; covering %g chunks.",
                 terrainHeightmap.width, terrainHeightmap.height,
                 HEIGHTMAP_CHUNK_SPAN * HEIGHTMAP_CHUNK_SPAN);
    }
    else
    {
        TraceLog(LOG_WARNING, "Terrain heightmap not found; using procedural terrain.");
    }

    terrainTexture = LoadTexture(
        "assets/textures/ground.png");

    if (terrainTexture.id != 0)
    {
        GenTextureMipmaps(&terrainTexture);

        SetTextureFilter(
            terrainTexture,
            TEXTURE_FILTER_TRILINEAR);

        SetTextureWrap(
            terrainTexture,
            TEXTURE_WRAP_REPEAT);

        SetMaterialTexture(
            &terrainMaterial,
            MATERIAL_MAP_DIFFUSE,
            terrainTexture);

        terrainMaterial.maps[MATERIAL_MAP_DIFFUSE].color = WHITE;
    }
    else
    {
        TraceLog(
            LOG_WARNING,
            "Terrain texture not found.");
    }

    terrainShader = LoadShader(
        "assets/shaders/terrain.vs",
        "assets/shaders/terrain.fs");

    if (terrainShader.id > 0)
    {
        terrainShader.locs[SHADER_LOC_MATRIX_MODEL] =
            GetShaderLocation(terrainShader, "matModel");

        terrainMaterial.shader = terrainShader;
    }
    else
    {
        TraceLog(LOG_WARNING, "Shader de terreno indisponivel.");
    }

    worldReady = true;

    TraceLog(LOG_INFO, "World initialized.");
}

void WorldUpdate(Vector3 playerPosition)
{
    if (!worldReady)
        return;

    int playerChunkX = (int)floorf(
        playerPosition.x / (float)CHUNK_SIZE);

    int playerChunkZ = (int)floorf(
        playerPosition.z / (float)CHUNK_SIZE);

    for (int offsetX = -VIEW_RADIUS;
         offsetX <= VIEW_RADIUS;
         offsetX++)
    {
        for (int offsetZ = -VIEW_RADIUS;
             offsetZ <= VIEW_RADIUS;
             offsetZ++)
        {
            int chunkX = playerChunkX + offsetX;
            int chunkZ = playerChunkZ + offsetZ;

            int slotX = PositiveModulo(
                chunkX,
                GRID_SIZE);

            int slotZ = PositiveModulo(
                chunkZ,
                GRID_SIZE);

            TerrainChunk *chunk = &chunks[slotX][slotZ];

            if (chunk->loaded &&
                chunk->chunkX == chunkX &&
                chunk->chunkZ == chunkZ)
            {
                continue;
            }

            CreateChunk(chunkX, chunkZ);
        }
    }
}

void WorldDraw(void)
{
    if (!worldReady)
        return;

    for (int x = 0; x < GRID_SIZE; x++)
    {
        for (int z = 0; z < GRID_SIZE; z++)
        {
            TerrainChunk *chunk = &chunks[x][z];

            if (!chunk->loaded)
                continue;

            Vector3 position = {
                (float)(chunk->chunkX * CHUNK_SIZE),
                0.0f,
                (float)(chunk->chunkZ * CHUNK_SIZE)};

            Matrix transform = MatrixTranslate(
                position.x,
                position.y,
                position.z);

            DrawMesh(
                chunk->mesh,
                terrainMaterial,
                transform);
        }
    }
}

void WorldUnload(void)
{
    if (!worldReady)
        return;

    for (int x = 0; x < GRID_SIZE; x++)
    {
        for (int z = 0; z < GRID_SIZE; z++)
        {
            UnloadTerrainChunk(&chunks[x][z]);
        }
    }

    UnloadMaterial(terrainMaterial);
    if (terrainHeightmapReady)
        UnloadImage(terrainHeightmap);

    terrainMaterial = (Material){0};
    terrainTexture = (Texture2D){0};
    terrainShader = (Shader){0};
    terrainHeightmap = (Image){0};
    terrainHeightmapReady = false;

    worldReady = false;

    TraceLog(LOG_INFO, "World unloaded.");
}
