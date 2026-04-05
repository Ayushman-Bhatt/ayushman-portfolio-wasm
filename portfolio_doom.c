#include "raylib.h"
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define SCREEN_W 1280
#define SCREEN_H 720
#define MAP_W 16
#define MAP_H 16
#define MAX_RAY_DIST 24.0f
#define FOV (70.0f * DEG2RAD)
#define MAX_PEOPLE 4

typedef struct PortfolioCard {
    const char *title;
    const char *lines[8];
    int lineCount;
    Color accent;
} PortfolioCard;

typedef struct Person {
    Vector2 pos;
    Vector2 vel;
    float radius;
    bool interactive;
    const char *name;
    PortfolioCard card;
    Color color;
    float turnTimer;
} Person;

typedef struct Player {
    Vector2 pos;
    float angle;
} Player;

static const char *WORLD[MAP_H] = {
    "################",
    "#......#.......#",
    "#..##..#..###..#",
    "#......#.......#",
    "#..#.......#...#",
    "#..#..###..#...#",
    "#..............#",
    "#..####....##..#",
    "#......#.......#",
    "#..##..#..##...#",
    "#......#.......#",
    "#..#.......#...#",
    "#..#..###..#...#",
    "#..............#",
    "#..............#",
    "################"
};

#if defined(PLATFORM_WEB)
static const char *FOOTSTEP_SOUND_PATH = "/assets/audio/footsteps.mp3";
static const char *INTERACT_SOUND_PATH = "/assets/audio/click_bing.mp3";
static const char *RESUME_PATH = "/assets/docs/ayushman_resume_nsut_new_9dd8e50667.pdf";
#else
static const char *FOOTSTEP_SOUND_PATH = "assets/audio/footsteps.mp3";
static const char *INTERACT_SOUND_PATH = "assets/audio/click_bing.mp3";
static const char *RESUME_PATH = "/home/ayushman/Downloads/ayushman_resume_nsut_new_9dd8e50667.pdf";
#endif

static float zBuffer[SCREEN_W];

static float ClampAngle(float a) {
    while (a > PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}

static bool IsWall(float x, float y) {
    int mx = (int)floorf(x);
    int my = (int)floorf(y);
    if (mx < 0 || my < 0 || mx >= MAP_W || my >= MAP_H) return true;
    return WORLD[my][mx] == '#';
}

static float CastRay(Vector2 origin, float angle) {
    float dist = 0.02f;
    float step = 0.02f;

    while (dist < MAX_RAY_DIST) {
        float rx = origin.x + cosf(angle) * dist;
        float ry = origin.y + sinf(angle) * dist;
        if (IsWall(rx, ry)) return dist;
        dist += step;
    }

    return MAX_RAY_DIST;
}

static bool IsPositionFree(Vector2 p, float radius) {
    for (int oy = -1; oy <= 1; oy++) {
        for (int ox = -1; ox <= 1; ox++) {
            Vector2 probe = { p.x + ox * radius, p.y + oy * radius };
            if (IsWall(probe.x, probe.y)) return false;
        }
    }
    return true;
}

static void BounceIfBlocked(Person *person) {
    Vector2 next = {
        person->pos.x + person->vel.x,
        person->pos.y + person->vel.y,
    };

    if (IsPositionFree(next, person->radius)) {
        person->pos = next;
    } else {
        float ang = ((float)(rand() % 360)) * DEG2RAD;
        float speed = person->interactive ? 0.0055f : 0.008f;
        person->vel = (Vector2){ cosf(ang) * speed, sinf(ang) * speed };
    }
}

static int FindInteractable(const Player *player, Person *people, int peopleCount) {
    int bestIndex = -1;
    float bestDist = 1000.0f;

    for (int i = 0; i < peopleCount; i++) {
        if (!people[i].interactive) continue;

        float dx = people[i].pos.x - player->pos.x;
        float dy = people[i].pos.y - player->pos.y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist > 2.2f) continue;

        float ang = ClampAngle(atan2f(dy, dx) - player->angle);
        if (fabsf(ang) > 0.45f) continue;

        if (dist < bestDist) {
            bestDist = dist;
            bestIndex = i;
        }
    }

    return bestIndex;
}

static void DrawMinimap(Player player, Person *people, int peopleCount) {
    const int scale = 10;
    const int offsetX = 16;
    const int offsetY = 16;

    DrawRectangle(offsetX - 4, offsetY - 4, MAP_W * scale + 8, MAP_H * scale + 8, (Color){ 7, 10, 16, 220 });
    for (int y = 0; y < MAP_H; y++) {
        for (int x = 0; x < MAP_W; x++) {
            Color c = (WORLD[y][x] == '#') ? (Color){ 30, 34, 43, 255 } : (Color){ 85, 88, 100, 255 };
            DrawRectangle(offsetX + x * scale, offsetY + y * scale, scale - 1, scale - 1, c);
        }
    }

    for (int i = 0; i < peopleCount; i++) {
        int px = offsetX + (int)(people[i].pos.x * scale);
        int py = offsetY + (int)(people[i].pos.y * scale);
        DrawCircle(px, py, people[i].interactive ? 3 : 2, people[i].color);

        if (people[i].interactive) {
            int labelX = px + 6;
            int labelY = py - 5;
            int labelW = MeasureText(people[i].name, 10) + 6;
            DrawRectangle(labelX - 2, labelY - 1, labelW, 12, (Color){ 0, 0, 0, 180 });
            DrawText(people[i].name, labelX, labelY, 10, people[i].color);
        }
    }

    int playerX = offsetX + (int)(player.pos.x * scale);
    int playerY = offsetY + (int)(player.pos.y * scale);
    DrawCircle(playerX, playerY, 4, YELLOW);
    DrawLine(playerX, playerY,
             playerX + (int)(cosf(player.angle) * 10.0f),
             playerY + (int)(sinf(player.angle) * 10.0f), YELLOW);
}

static void DrawResumeOverlay(Person *people, int peopleCount) {
    DrawRectangle(0, 0, SCREEN_W, SCREEN_H, (Color){ 2, 4, 8, 170 });

    DrawRectangle(850, 80, 400, 560, (Color){ 8, 12, 18, 230 });
    DrawRectangleLines(850, 80, 400, 560, (Color){ 120, 170, 255, 255 });

    DrawText("RESUME MODE", 880, 106, 34, (Color){ 135, 200, 255, 255 });
    DrawText("Ayushman Bhatt", 880, 158, 24, RAYWHITE);
    DrawText("B.Tech ECE, NSUT | CGPA 7.37", 880, 188, 20, (Color){ 220, 230, 245, 255 });
    DrawText("Backend + Embedded + Systems", 880, 214, 20, (Color){ 220, 230, 245, 255 });

    DrawText("Top Projects", 880, 258, 24, (Color){ 120, 210, 255, 255 });
    DrawText("- 5G Antenna Optimization", 880, 290, 20, RAYWHITE);
    DrawText("- StudyNotion Backend API", 880, 316, 20, RAYWHITE);
    DrawText("- Retro Console (C++/Arduino)", 880, 342, 20, RAYWHITE);

    DrawText("Sections In World", 880, 390, 24, (Color){ 120, 210, 255, 255 });
    int rowY = 422;
    for (int i = 0; i < peopleCount; i++) {
        if (!people[i].interactive) continue;
        DrawCircle(890, rowY + 10, 6, people[i].color);
        DrawText(people[i].name, 906, rowY, 20, people[i].color);
        rowY += 30;
    }

    DrawText("WASD move | Mouse look", 880, 560, 20, (Color){ 200, 214, 230, 255 });
    DrawText("Press R to return to game mode", 880, 586, 20, (Color){ 200, 214, 230, 255 });
    DrawText("Download Resume", 880, 620, 20, (Color){ 120, 210, 255, 255 });
}

int main(void) {
    InitWindow(SCREEN_W, SCREEN_H, "DOOMfolio - raylib one-file portfolio game");
    SetTargetFPS(60);
#if !defined(PLATFORM_WEB)
    DisableCursor();
#endif
    srand((unsigned int)time(NULL));

    InitAudioDevice();
    Sound footstepSfx = LoadSound(FOOTSTEP_SOUND_PATH);
    Sound interactSfx = LoadSound(INTERACT_SOUND_PATH);
    SetSoundVolume(footstepSfx, 0.50f);
    SetSoundVolume(interactSfx, 0.70f);
    SetSoundPitch(interactSfx, 1.35f);

    Player player = { 2.5f, 2.5f, 0.0f };

    Person people[MAX_PEOPLE] = { 0 };
    int peopleCount = 0;

    people[peopleCount++] = (Person){
        .pos = { 4.5f, 3.5f }, .vel = { 0.005f, 0.0035f }, .radius = 0.18f,
        .interactive = true, .name = "ABOUT",
        .card = {
            .title = "About Me",
            .lines = {
                "Ayushman Bhatt | B.Tech ECE, NSUT",
                "2022-Present | CGPA: 7.37",
                "Class XII: 93.8% | Class X: 93.4%",
                "Active Member: DevCom Society, NSUT",
                "Focus: Backend + Embedded + Systems",
            },
            .lineCount = 5,
            .accent = (Color){ 236, 181, 59, 255 },
        },
        .color = (Color){ 236, 181, 59, 255 }, .turnTimer = 1.2f,
    };

    people[peopleCount++] = (Person){
        .pos = { 9.5f, 4.8f }, .vel = { -0.004f, 0.005f }, .radius = 0.18f,
        .interactive = true, .name = "PROJECTS",
        .card = {
            .title = "Projects",
            .lines = {
                "GitHub: https://github.com/Ayushman-Bhatt",
                "1) 5G Antenna Optimization (Python, CST)",
                "ANN+RFR surrogate model for EM simulation",
                "S11: -16.49 dB -> -27.07 dB | Gain: 3.33 -> 3.59",
                "2) StudyNotion Backend: JWT RBAC + payments",
            },
            .lineCount = 5,
            .accent = (Color){ 76, 201, 240, 255 },
        },
        .color = (Color){ 76, 201, 240, 255 }, .turnTimer = 0.7f,
    };

    people[peopleCount++] = (Person){
        .pos = { 6.8f, 10.7f }, .vel = { 0.005f, -0.004f }, .radius = 0.18f,
        .interactive = true, .name = "SKILLS",
        .card = {
            .title = "Skills",
            .lines = {
                "Languages: C, C++, JavaScript, Python, SQL",
                "Backend: Node.js, Express.js, Mongoose",
                "Data/DB: Pandas, NumPy, MongoDB",
                "Tools: Git, GitHub, VS Code, Postman, CST",
                "Core CS: DBMS, OOPS, CN, Operating Systems",
                "Specialization: API Design + Embedded Systems",
            },
            .lineCount = 6,
            .accent = (Color){ 127, 255, 159, 255 },
        },
        .color = (Color){ 127, 255, 159, 255 }, .turnTimer = 0.9f,
    };

    people[peopleCount++] = (Person){
        .pos = { 12.3f, 12.4f }, .vel = { -0.006f, -0.003f }, .radius = 0.18f,
        .interactive = true, .name = "CONTACT",
        .card = {
            .title = "Contact",
            .lines = {
                "Phone: Available on request",
                "Email: ayushmanbhatt204@gmail.com",
                "NPTEL Elite+Gold | 93% | Top 5%",
                "State-level KV football team member",
                "Open to internships and campus placements",
            },
            .lineCount = 5,
            .accent = (Color){ 255, 110, 110, 255 },
        },
        .color = (Color){ 255, 110, 110, 255 }, .turnTimer = 1.0f,
    };

    int selectedPerson = -1;
    bool showHelp = true;
    bool resumeMode = false;
    bool cursorUnlocked = false;
    float footstepTimer = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (dt > 0.033f) dt = 0.033f;

        int prevSelectedPerson = selectedPerson;

        if (IsKeyPressed(KEY_TAB)) showHelp = !showHelp;
        if (IsKeyPressed(KEY_R)) resumeMode = !resumeMode;

        bool movingThisFrame = false;

        if (selectedPerson < 0) {
            Vector2 mouse = GetMouseDelta();
            player.angle = ClampAngle(player.angle + mouse.x * 0.0026f);

            float moveSpeed = 2.8f * dt;
            Vector2 forward = { cosf(player.angle), sinf(player.angle) };
            Vector2 right = { -sinf(player.angle), cosf(player.angle) };

            Vector2 wish = { 0 };
            if (IsKeyDown(KEY_W)) {
                wish.x += forward.x;
                wish.y += forward.y;
            }
            if (IsKeyDown(KEY_S)) {
                wish.x -= forward.x;
                wish.y -= forward.y;
            }
            if (IsKeyDown(KEY_A)) {
                wish.x -= right.x;
                wish.y -= right.y;
            }
            if (IsKeyDown(KEY_D)) {
                wish.x += right.x;
                wish.y += right.y;
            }

            float len = sqrtf(wish.x * wish.x + wish.y * wish.y);
            if (len > 0.001f) {
                movingThisFrame = true;
                wish.x = (wish.x / len) * moveSpeed;
                wish.y = (wish.y / len) * moveSpeed;

                Vector2 testX = { player.pos.x + wish.x, player.pos.y };
                Vector2 testY = { player.pos.x, player.pos.y + wish.y };
                if (IsPositionFree(testX, 0.16f)) player.pos.x = testX.x;
                if (IsPositionFree(testY, 0.16f)) player.pos.y = testY.y;
            }

            int canInteract = FindInteractable(&player, people, peopleCount);
            if (canInteract >= 0 && IsKeyPressed(KEY_E)) {
                selectedPerson = canInteract;
                PlaySound(interactSfx);
            }
            if (canInteract >= 0 && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                selectedPerson = canInteract;
                PlaySound(interactSfx);
            }
        } else {
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_E)) selectedPerson = -1;
        }

        if (movingThisFrame && selectedPerson < 0 && !resumeMode) {
            footstepTimer += dt;
            if (footstepTimer >= 0.35f) {
                PlaySound(footstepSfx);
                footstepTimer = 0.0f;
            }
        } else {
            footstepTimer = 0.20f;
        }

        if ((selectedPerson >= 0 || resumeMode) && !cursorUnlocked) {
            EnableCursor();
            cursorUnlocked = true;
        } else if (selectedPerson < 0 && !resumeMode && cursorUnlocked) {
            DisableCursor();
            cursorUnlocked = false;
        }

        if (prevSelectedPerson >= 0 && selectedPerson < 0) {
            // Prevent immediate re-click interactions when returning to FPS look mode.
            GetMouseDelta();
        }

        for (int i = 0; i < peopleCount; i++) {
            people[i].turnTimer -= dt;
            if (people[i].turnTimer < 0.0f) {
                people[i].turnTimer = 0.5f + (float)(rand() % 150) / 100.0f;
                float a = ((float)(rand() % 360)) * DEG2RAD;
                float speed = people[i].interactive ? 0.0060f : 0.0085f;
                people[i].vel = (Vector2){ cosf(a) * speed, sinf(a) * speed };
            }
            BounceIfBlocked(&people[i]);
        }

        BeginDrawing();
        ClearBackground((Color){ 4, 6, 10, 255 });

        float t = (float)GetTime();

        DrawRectangle(0, 0, SCREEN_W, SCREEN_H / 2, (Color){ 6, 10, 18, 255 });
        DrawRectangle(0, SCREEN_H / 2, SCREEN_W, SCREEN_H / 2, (Color){ 7, 8, 14, 255 });

        for (int x = 0; x < SCREEN_W; x++) {
            float cameraX = (2.0f * (float)x / (float)SCREEN_W) - 1.0f;
            float rayAngle = player.angle + atanf(cameraX * tanf(FOV * 0.5f));
            float dist = CastRay(player.pos, rayAngle);
            float corrected = dist * cosf(rayAngle - player.angle);
            if (corrected < 0.001f) corrected = 0.001f;

            zBuffer[x] = corrected;

            int wallHeight = (int)(SCREEN_H / corrected);
            int startY = SCREEN_H / 2 - wallHeight / 2;
            int endY = startY + wallHeight;
            if (startY < 0) startY = 0;
            if (endY >= SCREEN_H) endY = SCREEN_H - 1;

            int shade = (int)(220.0f / (1.0f + corrected * corrected * 0.12f));
            if (shade < 20) shade = 20;
            Color wall = (Color){ (unsigned char)(shade * 0.26f), (unsigned char)(shade * 0.33f), (unsigned char)(shade * 0.48f), 255 };
            DrawLine(x, startY, x, endY, wall);
        }

        int order[MAX_PEOPLE];
        float distSq[MAX_PEOPLE];
        for (int i = 0; i < peopleCount; i++) {
            order[i] = i;
            float dx = people[i].pos.x - player.pos.x;
            float dy = people[i].pos.y - player.pos.y;
            distSq[i] = dx * dx + dy * dy;
        }

        for (int i = 0; i < peopleCount - 1; i++) {
            for (int j = i + 1; j < peopleCount; j++) {
                if (distSq[order[i]] < distSq[order[j]]) {
                    int tmp = order[i];
                    order[i] = order[j];
                    order[j] = tmp;
                }
            }
        }

        for (int idx = 0; idx < peopleCount; idx++) {
            Person *p = &people[order[idx]];
            float dx = p->pos.x - player.pos.x;
            float dy = p->pos.y - player.pos.y;
            float dist = sqrtf(dx * dx + dy * dy);
            if (dist < 0.1f) continue;

            float relative = ClampAngle(atan2f(dy, dx) - player.angle);
            if (fabsf(relative) > (FOV * 0.62f)) continue;

            float proj = (0.5f + (relative / FOV));
            int spriteX = (int)(proj * SCREEN_W);
            int spriteSize = (int)(SCREEN_H / dist * 0.45f);
            if (spriteSize < 6) spriteSize = 6;
            int sx0 = spriteX - spriteSize / 2;
            int sx1 = spriteX + spriteSize / 2;
            int sy0 = SCREEN_H / 2 - spriteSize / 2;
            int sy1 = sy0 + spriteSize;

            for (int sx = sx0; sx <= sx1; sx++) {
                if (sx < 0 || sx >= SCREEN_W) continue;
                if (dist > zBuffer[sx]) continue;

                float u = (float)(sx - sx0) / (float)(sx1 - sx0 + 1);
                float edge = fabsf(u - 0.5f);
                float alphaFactor = 1.0f - edge * 1.8f;
                if (alphaFactor < 0.2f) alphaFactor = 0.2f;

                Color base = p->color;
                Color shade = {
                    (unsigned char)(base.r * (0.65f + alphaFactor * 0.35f)),
                    (unsigned char)(base.g * (0.65f + alphaFactor * 0.35f)),
                    (unsigned char)(base.b * (0.65f + alphaFactor * 0.35f)),
                    255,
                };

                DrawLine(sx, sy0, sx, sy1, shade);
            }

            int labelY = sy0 - 20;
            if (labelY > 0 && p->interactive && dist < 3.0f) {
                DrawText(p->name, sx0, labelY, 14, RAYWHITE);
            }
        }

        int candidate = FindInteractable(&player, people, peopleCount);
        if (candidate >= 0 && selectedPerson < 0) {
            DrawRectangle(0, SCREEN_H - 40, SCREEN_W, 40, (Color){ 0, 0, 0, 170 });
            DrawText("Press E to view portfolio section", 26, SCREEN_H - 30, 20, people[candidate].card.accent);
        }

        int cx = SCREEN_W / 2;
        int cy = SCREEN_H / 2;
        DrawLine(cx - 8, cy, cx + 8, cy, (Color){ 255, 245, 210, 210 });
        DrawLine(cx, cy - 8, cx, cy + 8, (Color){ 255, 245, 210, 210 });

        DrawMinimap(player, people, peopleCount);

        DrawText("DOOMfolio", SCREEN_W - 190, 18, 26, (Color){ 255, 198, 92, 255 });
        DrawText("TAB: help | R: resume mode", SCREEN_W - 310, 48, 18, (Color){ 210, 210, 210, 255 });

        if (showHelp) {
            DrawRectangle(18, SCREEN_H - 120, 360, 100, (Color){ 0, 0, 0, 165 });
            DrawText("WASD move | Mouse look", 30, SCREEN_H - 107, 20, RAYWHITE);
            DrawText("E interact | ESC close panel", 30, SCREEN_H - 82, 20, RAYWHITE);
            DrawText("R: resume mode overlay", 30, SCREEN_H - 57, 20, RAYWHITE);
        }

        if (resumeMode) {
            DrawResumeOverlay(people, peopleCount);

            Vector2 mousePos = GetMousePosition();
            const char *resumeLine = "Download Resume";
            int resumeTextX = 880;
            int resumeTextY = 620;
            int resumeFontSize = 20;
            Rectangle resumeLink = {
                (float)resumeTextX,
                (float)resumeTextY,
                (float)MeasureText(resumeLine, resumeFontSize),
                (float)resumeFontSize + 6.0f,
            };
            if (CheckCollisionPointRec(mousePos, resumeLink)) {
                DrawRectangleLinesEx(resumeLink, 1.0f, (Color){ 170, 230, 255, 160 });
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    PlaySound(interactSfx);
                    OpenURL(RESUME_PATH);
                }
            }
        }

        if (selectedPerson >= 0) {
            Person *sp = &people[selectedPerson];
            DrawRectangle(120, 90, SCREEN_W - 240, SCREEN_H - 180, (Color){ 8, 10, 14, 230 });
            DrawRectangleLinesEx((Rectangle){ 120, 90, SCREEN_W - 240, SCREEN_H - 180 }, 3, sp->card.accent);
            DrawText(sp->card.title, 150, 125, 40, sp->card.accent);
            DrawText("Press E or ESC to close", SCREEN_W - 430, 130, 22, (Color){ 220, 220, 220, 255 });
            DrawText("Click highlighted links to open", 160, 168, 20, (Color){ 200, 220, 230, 255 });

            for (int i = 0; i < sp->card.lineCount; i++) {
                const char *line = sp->card.lines[i];
                int textX = 160;
                int textY = 200 + i * 44;
                int fontSize = 28;

                const char *url = strstr(line, "https://");
                if (!url) url = strstr(line, "http://");

                Color lineColor = (Color){ 235, 235, 235, 255 };
                if (url) lineColor = (Color){ 120, 210, 255, 255 };

                DrawText(line, textX, textY, fontSize, lineColor);

                if (url) {
                    int lineWidth = MeasureText(line, fontSize);
                    Rectangle clickArea = { (float)textX, (float)textY, (float)lineWidth, (float)fontSize + 6.0f };
                    DrawLine(textX, textY + fontSize + 1, textX + lineWidth, textY + fontSize + 1, lineColor);

                    Vector2 mousePos = GetMousePosition();
                    bool hovering = CheckCollisionPointRec(mousePos, clickArea);
                    if (hovering) {
                        DrawRectangleLinesEx(clickArea, 1.0f, (Color){ 170, 230, 255, 160 });
                        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                            OpenURL(url);
                        }
                    }
                }
            }
        }

        EndDrawing();
    }

    UnloadSound(footstepSfx);
    UnloadSound(interactSfx);
    CloseAudioDevice();
    EnableCursor();
    CloseWindow();
    return 0;
}
