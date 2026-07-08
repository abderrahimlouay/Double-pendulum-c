#include "raylib.h"
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"   // must be included AFTER raylib.h
#include <math.h>
#include <stdlib.h>
#include <time.h>

#define WIDTH 900
#define HEIGHT 600
#define MIN_ANGLE -45.0f
#define MAX_ANGLE 45.0f
#define PENDULUM_LENGTH 200.0f

#define TRAIL_LENGTH 1000
#define PHASE_TRAIL_LENGTH 5000
#define TIME_TRAIL_LENGTH 2000

// ------------------------------------------------------------------
// Simulation parameters (plain globals so GUI sliders can edit them)
// ------------------------------------------------------------------
float M1 = 10.0f;
float M2 = 10.0f;
float G  = 981.0f;          // scaled gravity (pixel-space, not 9.81 m/s^2)
float length1 = PENDULUM_LENGTH;
float length2 = PENDULUM_LENGTH;

// State variables
float angle1, angle2;        // theta1, theta2
float angle1_d, angle2_d;    // omega1, omega2 (angular velocities)
float simTime = 0.0f;

bool isPaused = false;

// ------------------------------------------------------------------
// View mode
// ------------------------------------------------------------------
typedef enum { VIEW_SIM, VIEW_PHASE, VIEW_TIME } ViewMode;
ViewMode currentView = VIEW_SIM;

// ------------------------------------------------------------------
// Position trail (bob-2 screen positions, for the Sim view)
// ------------------------------------------------------------------
Vector2 trail[TRAIL_LENGTH];
int trailIndex = 0;
int trailCount = 0;

void addTrailPoint(Vector2 point)
{
    trail[trailIndex] = point;
    trailIndex = (trailIndex + 1) % TRAIL_LENGTH;
    if (trailCount < TRAIL_LENGTH) trailCount++;
}

void resetTrail(void)
{
    trailIndex = 0;
    trailCount = 0;
}

void drawTrail(void)
{
    for (int i = 0; i < trailCount; i++)
    {
        int idx = (trailIndex - trailCount + i + TRAIL_LENGTH) % TRAIL_LENGTH;
        float t = (float)i / (float)trailCount; // 0 = oldest, 1 = newest
        Color c = Fade(RED, t);
        DrawCircleV(trail[idx], 2.0f, c);
    }
}

// ------------------------------------------------------------------
// Phase-space trail (angle1 vs angle2)
// ------------------------------------------------------------------
Vector2 phaseTrail[PHASE_TRAIL_LENGTH]; // .x = angle1, .y = angle2
int phaseIndex = 0;
int phaseCount = 0;

void addPhasePoint(float a1, float a2)
{
    phaseTrail[phaseIndex] = (Vector2){ a1, a2 };
    phaseIndex = (phaseIndex + 1) % PHASE_TRAIL_LENGTH;
    if (phaseCount < PHASE_TRAIL_LENGTH) phaseCount++;
}

void resetPhaseTrail(void)
{
    phaseIndex = 0;
    phaseCount = 0;
}

// ------------------------------------------------------------------
// Time trail (angle1, angle2 vs time)
// ------------------------------------------------------------------
float timeTrailAngle1[TIME_TRAIL_LENGTH];
float timeTrailAngle2[TIME_TRAIL_LENGTH];
int timeIndex = 0;
int timeCount = 0;

void addTimePoint(float a1, float a2)
{
    timeTrailAngle1[timeIndex] = a1;
    timeTrailAngle2[timeIndex] = a2;
    timeIndex = (timeIndex + 1) % TIME_TRAIL_LENGTH;
    if (timeCount < TIME_TRAIL_LENGTH) timeCount++;
}

void resetTimeTrail(void)
{
    timeIndex = 0;
    timeCount = 0;
    simTime = 0.0f;
}

// ------------------------------------------------------------------
// Utility / random helpers
// ------------------------------------------------------------------
float RandomFloat(float min, float max)
{
    return min + ((float)rand() / RAND_MAX) * (max - min);
}

int RandomInt(int min, int max)
{
    return min + rand() % (max - min + 1);
}

float RandomAngle(float minDeg, float maxDeg)
{
    float degree = minDeg + ((float)rand() / RAND_MAX) * (maxDeg - minDeg);
    return degree * PI / 180.0f;
}

// ------------------------------------------------------------------
// Geometry / drawing (Sim view)
// ------------------------------------------------------------------
Vector2 PendulumEnd(Vector2 start, float angle, float length)
{
    Vector2 end = {
        start.x + length * sinf(angle),
        start.y + length * cosf(angle)
    };
    return end;
}

void drawPendulum(float length, float angle, Vector2 start)
{
    Vector2 end = PendulumEnd(start, angle, length);
    DrawLineV(start, end, WHITE);
    DrawCircleV(end, 8, RED);
}

void drawdubPendulum(float len1, float len2, float a1, float a2, Vector2 start)
{
    drawPendulum(len1, a1, start);
    drawPendulum(len2, a2, PendulumEnd(start, a1, len1));
}

// ------------------------------------------------------------------
// Generic 2D graph helpers (Phase view + Time view)
// ------------------------------------------------------------------
Vector2 GraphToScreen(Rectangle area, float x, float y, float xMin, float xMax, float yMin, float yMax)
{
    float px = area.x + (x - xMin) / (xMax - xMin) * area.width;
    // flip y since screen y grows downward
    float py = area.y + (1.0f - (y - yMin) / (yMax - yMin)) * area.height;
    return (Vector2){ px, py };
}

void drawGraphAxes(Rectangle area, const char* xLabel, const char* yLabel)
{
    DrawRectangleLinesEx(area, 1, GRAY);
    DrawLineV((Vector2){ area.x, area.y + area.height / 2 },
              (Vector2){ area.x + area.width, area.y + area.height / 2 }, DARKGRAY);
    DrawLineV((Vector2){ area.x + area.width / 2, area.y },
              (Vector2){ area.x + area.width / 2, area.y + area.height }, DARKGRAY);
    DrawText(xLabel, (int)(area.x + area.width - 40), (int)(area.y + area.height / 2 + 5), 14, GRAY);
    DrawText(yLabel, (int)(area.x + area.width / 2 + 5), (int)(area.y + 5), 14, GRAY);
}

void drawPhaseGraph(Rectangle area)
{
    drawGraphAxes(area, "angle1", "angle2");
    float range = 0.5f* PI; // adjust zoom as needed

    for (int i = 1; i < phaseCount; i++)
    {
        int idx0 = (phaseIndex - phaseCount + i - 1 + PHASE_TRAIL_LENGTH) % PHASE_TRAIL_LENGTH;
        int idx1 = (phaseIndex - phaseCount + i     + PHASE_TRAIL_LENGTH) % PHASE_TRAIL_LENGTH;

        Vector2 p0 = GraphToScreen(area, phaseTrail[idx0].x, phaseTrail[idx0].y, -range, range, -range, range);
        Vector2 p1 = GraphToScreen(area, phaseTrail[idx1].x, phaseTrail[idx1].y, -range, range, -range, range);

        DrawLineV(p0, p1, GREEN);
    }
}

void drawTimeGraph(Rectangle area)
{
    drawGraphAxes(area, "t", "angle");
    float range = 2.0f * PI;

    for (int i = 1; i < timeCount; i++)
    {
        int idx0 = (timeIndex - timeCount + i - 1 + TIME_TRAIL_LENGTH) % TIME_TRAIL_LENGTH;
        int idx1 = (timeIndex - timeCount + i     + TIME_TRAIL_LENGTH) % TIME_TRAIL_LENGTH;

        float x0 = (float)(i - 1) / timeCount;
        float x1 = (float)i / timeCount;

        Vector2 a1p0 = GraphToScreen(area, x0, timeTrailAngle1[idx0], 0, 1, -range, range);
        Vector2 a1p1 = GraphToScreen(area, x1, timeTrailAngle1[idx1], 0, 1, -range, range);
        DrawLineV(a1p0, a1p1, SKYBLUE);

        Vector2 a2p0 = GraphToScreen(area, x0, timeTrailAngle2[idx0], 0, 1, -range, range);
        Vector2 a2p1 = GraphToScreen(area, x1, timeTrailAngle2[idx1], 0, 1, -range, range);
        DrawLineV(a2p0, a2p1, ORANGE);
    }

    DrawText("angle1", (int)(area.x + 10), (int)(area.y + 10), 14, SKYBLUE);
    DrawText("angle2", (int)(area.x + 10), (int)(area.y + 28), 14, ORANGE);
}

// ------------------------------------------------------------------
// Physics: equations of motion for the double pendulum
// ------------------------------------------------------------------
float angle1_dd(float a1, float a2, float w1, float w2)
{
    float num = -G * (2 * M1 + M2) * sinf(a1)
                - M2 * G * sinf(a1 - 2 * a2)
                - 2 * sinf(a1 - a2) * M2 * (w2 * w2 * length2 + w1 * w1 * length1 * cosf(a1 - a2));
    float den = length1 * (2 * M1 + M2 - M2 * cosf(2 * a1 - 2 * a2));
    return num / den;
}

float angle2_dd(float a1, float a2, float w1, float w2)
{
    float num = 2 * sinf(a1 - a2) * (w1 * w1 * length1 * (M1 + M2)
                + G * (M1 + M2) * cosf(a1)
                + w2 * w2 * length2 * M2 * cosf(a1 - a2));
    float den = length2 * (2 * M1 + M2 - M2 * cosf(2 * a1 - 2 * a2));
    return num / den;
}

// Simple Euler step. Swap for RK4 later if you want better long-term accuracy.
void movement(float dt)
{
    float w1 = angle1_d;
    float w2 = angle2_d;

    float a1_dd = angle1_dd(angle1, angle2, w1, w2);
    float a2_dd = angle2_dd(angle1, angle2, w1, w2);

    angle1_d += a1_dd * dt;
    angle2_d += a2_dd * dt;

    angle1 += angle1_d * dt;
    angle2 += angle2_d * dt;
}

void init_values(void)
{
    angle1 = RandomAngle(MIN_ANGLE, MAX_ANGLE);
    angle2 = RandomAngle(MIN_ANGLE, MAX_ANGLE);
    angle1_d = 0.0f;
    angle2_d = 0.0f;
}

void resetAll(void)
{
    init_values();
    resetTrail();
    resetPhaseTrail();
    resetTimeTrail();
}

// ------------------------------------------------------------------
// GUI panel (sliders, pause/reset)
// ------------------------------------------------------------------
bool showSettings = true;

void drawSettingsPanel(void)
{
    if (showSettings)
    {
        DrawRectangle(10, 10, 280, 270, Fade(BLACK, 0.6f));

        GuiSliderBar((Rectangle){ 100, 20, 170, 20 }, "M1", TextFormat("%.1f", M1), &M1, 1.0f, 50.0f);
        GuiSliderBar((Rectangle){ 100, 50, 170, 20 }, "M2", TextFormat("%.1f", M2), &M2, 1.0f, 50.0f);
        GuiSliderBar((Rectangle){ 100, 80, 170, 20 }, "L1", TextFormat("%.0f", length1), &length1, 50.0f, 300.0f);
        GuiSliderBar((Rectangle){ 100, 110, 170, 20 }, "L2", TextFormat("%.0f", length2), &length2, 50.0f, 300.0f);
        GuiSliderBar((Rectangle){ 100, 140, 170, 20 }, "G",  TextFormat("%.0f", G), &G, 100.0f, 3000.0f);

        if (GuiButton((Rectangle){ 20, 180, 120, 30 }, isPaused ? "Resume" : "Pause"))
            isPaused = !isPaused;

        if (GuiButton((Rectangle){ 150, 180, 120, 30 }, "Reset"))
            resetAll();

        if (GuiButton((Rectangle){ 20, 220, 250, 30 }, "Hide Panel"))
            showSettings = false;
    }
    else
    {
        if (GuiButton((Rectangle){ 10, 10, 120, 30 }, "Show Panel"))
            showSettings = true;
    }
}

// ------------------------------------------------------------------
// View tabs (Sim / Phase / Time) - bottom of screen
// ------------------------------------------------------------------
void drawViewTabs(void)
{
    if (GuiButton((Rectangle){ 10, HEIGHT - 40, 90, 30 }, "Sim"))    currentView = VIEW_SIM;
    if (GuiButton((Rectangle){ 110, HEIGHT - 40, 90, 30 }, "Phase")) currentView = VIEW_PHASE;
    if (GuiButton((Rectangle){ 210, HEIGHT - 40, 90, 30 }, "Time"))  currentView = VIEW_TIME;
}

// ------------------------------------------------------------------
// Main
// ------------------------------------------------------------------
int main(void)
{
    InitWindow(WIDTH, HEIGHT, "Double Pendulum");
    SetTargetFPS(60);
    srand((unsigned int)time(NULL));

    Vector2 start_pos = { WIDTH / 2.0f, 100.0f };
    Rectangle viewArea = { 0, 0, WIDTH, HEIGHT - 50 }; // leave room for tabs at bottom

    init_values();

    while (!WindowShouldClose())
    {
        float dt = GetFrameTime();

        if (!isPaused)
        {
            movement(dt);
            simTime += dt;

            Vector2 joint = PendulumEnd(start_pos, angle1, length1);
            Vector2 bob2  = PendulumEnd(joint, angle2, length2);
            addTrailPoint(bob2);
            addPhasePoint(angle1, angle2);
            addTimePoint(angle1, angle2);
        }

        BeginDrawing();
        ClearBackground(BLACK);

        switch (currentView)
        {
            case VIEW_SIM:
                drawTrail();
                drawdubPendulum(length1, length2, angle1, angle2, start_pos);
                break;
            case VIEW_PHASE:
                drawPhaseGraph(viewArea);
                break;
            case VIEW_TIME:
                drawTimeGraph(viewArea);
                break;
        }

        drawSettingsPanel();
        drawViewTabs();

        EndDrawing();
    }

    CloseWindow();
    return 0;
}