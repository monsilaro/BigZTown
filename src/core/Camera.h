#pragma once
// Camera.h — Camera2D pan/zoom helper (header-only).
#include "raylib.h"
#include "core/Config.h"
#include <algorithm>

inline void initGameCamera(Camera2D& cam) {
    cam.target = { SCREEN_W * 0.5f, SCREEN_H * 0.5f };
    cam.offset = { SCREEN_W * 0.5f, SCREEN_H * 0.5f };
    cam.rotation = 0.0f;
    cam.zoom = 1.0f;
}

// center the camera on a world point (e.g. town origin)
inline void centerCameraOn(Camera2D& cam, Vector2 worldPos) {
    cam.target = worldPos;
}

inline void updateGameCamera(Camera2D& cam, float dt) {
    // pan (WASD / arrows), scaled by 1/zoom so it feels constant on screen
    float panSpeed = PAN_SPEED * dt / cam.zoom;
    Vector2 dir{0,0};
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP))    dir.y -= 1.0f;
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN))  dir.y += 1.0f;
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT))  dir.x -= 1.0f;
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) dir.x += 1.0f;
    cam.target.x += dir.x * panSpeed;
    cam.target.y += dir.y * panSpeed;

    // zoom toward cursor
    float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
        Vector2 mouseScreen = GetMousePosition();
        Vector2 mouseWorldBefore = GetScreenToWorld2D(mouseScreen, cam);
        float factor = 1.0f + wheel * 0.15f;
        cam.zoom = std::clamp(cam.zoom * factor, ZOOM_MIN, ZOOM_MAX);
        Vector2 mouseWorldAfter = GetScreenToWorld2D(mouseScreen, cam);
        cam.target.x += mouseWorldBefore.x - mouseWorldAfter.x;
        cam.target.y += mouseWorldBefore.y - mouseWorldAfter.y;
    }

    // clamp target to map bounds (world is MAP_W*TILE_SIZE wide)
    const float mapWpx = MAP_W * TILE_SIZE;
    const float mapHpx = MAP_H * TILE_SIZE;
    const float halfViewW = (SCREEN_W * 0.5f) / cam.zoom;
    const float halfViewH = (SCREEN_H * 0.5f) / cam.zoom;
    if (mapWpx > halfViewW * 2) {
        cam.target.x = std::clamp(cam.target.x, halfViewW, mapWpx - halfViewW);
    } else {
        cam.target.x = mapWpx * 0.5f;
    }
    if (mapHpx > halfViewH * 2) {
        cam.target.y = std::clamp(cam.target.y, halfViewH, mapHpx - halfViewH);
    } else {
        cam.target.y = mapHpx * 0.5f;
    }
}

// visible tile rectangle (with +1 margin) for culling
inline Rectangle visibleTileRect(const Camera2D& cam) {
    Vector2 tl = GetScreenToWorld2D({0, 0}, cam);
    Vector2 br = GetScreenToWorld2D({(float)SCREEN_W, (float)SCREEN_H}, cam);
    int x0 = (int)(tl.x / TILE_SIZE) - 1;
    int y0 = (int)(tl.y / TILE_SIZE) - 1;
    int x1 = (int)(br.x / TILE_SIZE) + 1;
    int y1 = (int)(br.y / TILE_SIZE) + 1;
    x0 = std::max(x0, 0); y0 = std::max(y0, 0);
    x1 = std::min(x1, MAP_W - 1); y1 = std::min(y1, MAP_H - 1);
    return { (float)x0, (float)y0, (float)(x1 - x0 + 1), (float)(y1 - y0 + 1) };
}
