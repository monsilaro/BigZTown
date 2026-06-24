#include "raylib.h"
#include "core/Config.h"
#include "core/Types.h"
#include "world/Tiles.h"
#include "world/World.h"
#include "render/TextureGen.h"
#include "sim/Buildings.h"
#include "sim/Citizens.h"
#include "sim/Economy.h"
#include "sim/AutoBuilder.h"
#include "core/Camera.h"

#include <vector>
#include <cstdio>
#include <cstring>

// ---- sim speed control ----
struct SimSpeed { float mul; const char* label; };
static const SimSpeed SPEEDS[] = {
    { 0.0f, "PAUSE" },
    { 1.0f, "1x" },
    { 2.0f, "2x" },
    { 4.0f, "4x" },
};
static int g_speedIdx = 1; // default 1x

// ---- rendering ----
static void drawTerrain(Texture2D terrain) { DrawTexture(terrain, 0, 0, WHITE); }

static void drawBuildings(const std::vector<Building>& buildings, Texture2D atlas) {
    for (const auto& b : buildings) {
        if (!b.complete) continue; // construction drawn separately via tasks
        Rectangle src = TextureGen::srcBuilding(buildingTypeIndex(b.type));
        Vector2 pos{ (float)(b.tx * TILE_SIZE), (float)(b.ty * TILE_SIZE) };
        DrawTextureRec(atlas, src, pos, WHITE);
        Rectangle r{ (float)(b.tx * TILE_SIZE), (float)(b.ty * TILE_SIZE),
                     (float)(b.w * TILE_SIZE), (float)(b.h * TILE_SIZE) };
        DrawRectangleLinesEx(r, 1.0f, Color{20,24,28,180});
    }
}

// draw construction sites (planned/in-progress) with progress bar
static void drawConstruction(const AutoBuilder& ab) {
    using namespace TextureGen::UI;
    for (const auto& t : ab.tasks) {
        float px = (float)(t.tx * TILE_SIZE);
        float py = (float)(t.ty * TILE_SIZE);
        float sz = 2 * TILE_SIZE;
        Rectangle r{ px, py, sz, sz };
        // scaffold: dashed yellow outline + translucent fill
        DrawRectangleRec(r, Color{ 240, 200, 60, 45 });
        DrawRectangleLinesEx(r, 1.0f, Color{ 240, 200, 60, 230 });
        // little cross-hatch to read as "under construction"
        for (int i = 0; i < 4; ++i) {
            float x0 = px + i * (sz / 4.0f);
            DrawLine(x0, py, x0 + sz / 4.0f, py + sz, Color{240,200,60,60});
        }
        // progress bar (materials)
        float prog = t.woodNeeded > 0 ? (float)t.woodDelivered / t.woodNeeded : 0.0f;
        if (t.materialsDone) prog = 1.0f;
        float barW = sz - 6;
        float barX = px + 3, barY = py - 10;
        DrawRectangle(barX, barY, barW, 6, Color{0,0,0,180});
        DrawRectangle(barX, barY, barW * prog, 6, Accent);
        DrawRectangleLines(barX, barY, barW, 6, Border);
    }
}

static void drawCitizens(const std::vector<Citizen>& citizens, Texture2D atlas) {
    for (const auto& c : citizens) drawCitizen(c, atlas);
}

// ---- HUD ----
static void drawHUD(const Economy& econ, const std::vector<Citizen>& citizens,
                    const AutoBuilder& ab, int capacity)
{
    using namespace TextureGen::UI;
    const int barH = 40;
    const int screenW = GetScreenWidth();

    DrawRectangle(0, 0, screenW, barH, Panel);
    DrawLine(0, barH, screenW, barH, Border);

    auto stat = [&](int baseX, const char* label, const char* value, Color swatch) {
        DrawRectangle(baseX, 11, 18, 18, swatch);
        DrawRectangleLines(baseX, 11, 18, 18, Border);
        DrawText(label, baseX + 26, 7, 11, TextDim);
        DrawText(value, baseX + 26, 19, 17, Text);
    };

    char buf[32];
    snprintf(buf, sizeof(buf), "%d", econ.wood);                 stat(18,  "WOOD",     buf, TextureGen::Pal::Woodcutter);
    snprintf(buf, sizeof(buf), "%d", econ.stone);                stat(148, "STONE",    buf, TextureGen::Pal::Rock);
    snprintf(buf, sizeof(buf), "%d/%d", (int)citizens.size(), capacity);
    stat(278, "POP", buf, TextureGen::Pal::Citizen);

    // build pill (current policy)
    DrawText("POLICY", screenW - 430, 13, 12, TextDim);
    int pillX = screenW - 370, pillW = 130;
    DrawRectangle(pillX, 9, pillW, 22, Accent);
    DrawRectangleLines(pillX, 9, pillW, 22, Border);
    const char* pn = policyName(ab.policy);
    int tw = MeasureText(pn, 14);
    DrawText(pn, pillX + (pillW - tw)/2, 13, 14, AccentInk);

    // speed pill
    DrawText("SPEED", screenW - 230, 13, 12, TextDim);
    int sx = screenW - 170, sw = 80;
    DrawRectangle(sx, 9, sw, 22, SPEEDS[g_speedIdx].mul == 0.0f ? Color{180,60,60,255} : Color{40,46,52,255});
    DrawRectangleLines(sx, 9, sw, 22, Border);
    const char* sl = SPEEDS[g_speedIdx].label;
    tw = MeasureText(sl, 14);
    DrawText(sl, sx + (sw - tw)/2, 13, 14, SPEEDS[g_speedIdx].mul == 0.0f ? RAYWHITE : Text);

    // pending builds count
    char qbuf[48];
    snprintf(qbuf, sizeof(qbuf), "Building: %d", (int)ab.tasks.size());
    DrawText(qbuf, screenW - 560, 14, 13, TextDim);

    // legend
    const char* legend = "Auto-village   |   Space pause   1/2/3/4 speed   B policy   WASD pan   Wheel zoom";
    DrawRectangle(8, barH + 8, 660, 20, Color{14,17,20,200});
    DrawText(legend, 14, barH + 11, 12, TextDim);
}

// ---- input ----
static void handleInput(AutoBuilder& ab) {
    if (IsKeyPressed(KEY_SPACE)) { g_speedIdx = 0; }          // pause
    if (IsKeyPressed(KEY_ONE))   g_speedIdx = 1;
    if (IsKeyPressed(KEY_TWO))   g_speedIdx = 2;
    if (IsKeyPressed(KEY_THREE)) g_speedIdx = 3;
    if (IsKeyPressed(KEY_FOUR))  g_speedIdx = 3;               // (3 is max array idx)
    if (IsKeyPressed(KEY_B)) {
        int p = (int)ab.policy + 1;
        if (p >= (int)Policy::Count) p = 0;
        ab.policy = (Policy)p;
    }
}

int main(void) {
    InitWindow(SCREEN_W, SCREEN_H, "city-builder · auto-village");
    SetWindowState(FLAG_WINDOW_RESIZABLE);
    SetTargetFPS(60);

    World world;
    world.generate(WORLD_SEED);

    Texture2D terrain = TextureGen::bakeTerrain(world);
    Texture2D atlas   = TextureGen::bakeAtlas();

    Economy econ;
    std::vector<Building> buildings;
    std::vector<Citizen> citizens;

    AutoBuilder autoBuilder;
    autoBuilder.bootstrap(world, buildings);   // free Storehouse + Woodcutter
    seedCitizens(citizens, world);

    Camera2D cam;
    initGameCamera(cam);
    centerCameraOn(cam, worldCenterOf(world.origin));

    float spawnTimer = 0.0f;

    while (!WindowShouldClose()) {
        float realDt = GetFrameTime();
        updateGameCamera(cam, realDt);
        handleInput(autoBuilder);

        float simDt = realDt * SPEEDS[g_speedIdx].mul;
        if (simDt > 0.0f) {
            // sim tick (scaled by speed)
            assignBuildJobs(citizens, autoBuilder);
            assignJobs(citizens, buildings);
            for (auto& c : citizens)
                updateCitizen(c, simDt, world, buildings, econ, autoBuilder);

            int capacity = computeCapacity(buildings);
            autoBuilder.update(simDt, world, buildings, econ, (int)citizens.size(), capacity);

            // population growth
            spawnTimer += simDt;
            if (spawnTimer >= CITIZEN_SPAWN_INTERVAL) {
                spawnTimer = 0.0f;
                if ((int)citizens.size() < capacity) {
                    spawnCitizen(citizens, world, buildings);
                }
            }

            // push depleted-tile repaints
            for (int idx : world.dirtyTiles)
                TextureGen::repaintTile(terrain, world, idx);
            world.dirtyTiles.clear();
        }
        TextureGen::flushTerrain(terrain);

        BeginDrawing();
            ClearBackground(BLACK);
            BeginMode2D(cam);
                drawTerrain(terrain);
                drawBuildings(buildings, atlas);
                drawConstruction(autoBuilder);
                drawCitizens(citizens, atlas);
            EndMode2D();
            drawHUD(econ, citizens, autoBuilder, computeCapacity(buildings));
            DrawFPS(GetScreenWidth() - 80, GetScreenHeight() - 22);
        EndDrawing();
    }

    TextureGen::unload(atlas);
    TextureGen::unload(terrain);
    TextureGen::unloadTerrain();
    CloseWindow();
    return 0;
}
