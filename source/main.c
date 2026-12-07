#include <nds.h>
#include <stdio.h>
#include <stdlib.h>

// World & Entity definitions
#define MAX_NODES 18
#define SCREEN_W 256
#define SCREEN_H 192

typedef enum { NODE_EMPTY = 0, NODE_TREE, NODE_ROCK, NODE_BERRY, NODE_FIRE } NodeType;

typedef struct {
    int x, y;
    NodeType type;
    int hp;
} WorldNode;

WorldNode nodes[MAX_NODES];

// Player state
int px = 120, py = 90;
int hp = 100, hunger = 100, warmth = 100;
int wood = 0, stone = 0, berries = 0;
int dayCount = 1;
int timeTicks = 0; // 0-1799 = Day (30s), 1800-3599 = Night (30s)
bool isNight = false;
int actionCooldown = 0;
char statusMsg[42] = "D-Pad: Move | A: Gather | Tap: Craft";

// Helper to draw a solid rectangle on the top 16-bit bitmap screen
void drawRect(u16* fb, int x, int y, int w, int h, u16 color) {
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > SCREEN_W) w = SCREEN_W - x;
    if (y + h > SCREEN_H) h = SCREEN_H - y;
    for (int j = y; j < y + h; j++) {
        for (int i = x; i < x + w; i++) {
            fb[j * SCREEN_W + i] = color;
        }
    }
}

void spawnWorld() {
    srand(42);
    for (int i = 0; i < MAX_NODES; i++) {
        nodes[i].x = 16 + (rand() % 13) * 16;
        nodes[i].y = 16 + (rand() % 9) * 16;
        if (abs(nodes[i].x - px) < 24 && abs(nodes[i].y - py) < 24) {
            nodes[i].x += 48;
        }
        int r = rand() % 10;
        if (r < 5) { nodes[i].type = NODE_TREE; nodes[i].hp = 3; }
        else if (r < 8) { nodes[i].type = NODE_ROCK; nodes[i].hp = 3; }
        else { nodes[i].type = NODE_BERRY; nodes[i].hp = 1; }
    }
}

void placeCampfire() {
    for (int i = 0; i < MAX_NODES; i++) {
        if (nodes[i].type == NODE_EMPTY) {
            nodes[i].type = NODE_FIRE;
            nodes[i].x = px;
            nodes[i].y = py - 14;
            if (nodes[i].y < 8) nodes[i].y = py + 14;
            nodes[i].hp = 1800; // Burns for 30 seconds
            return;
        }
    }
    // Overwrite first node if full
    nodes[0].type = NODE_FIRE;
    nodes[0].x = px;
    nodes[0].y = py - 14;
    nodes[0].hp = 1800;
}

void gatherNearby() {
    for (int i = 0; i < MAX_NODES; i++) {
        if (nodes[i].type == NODE_EMPTY || nodes[i].type == NODE_FIRE) continue;
        if (abs((px + 5) - (nodes[i].x + 6)) < 18 && abs((py + 5) - (nodes[i].y + 6)) < 18) {
            nodes[i].hp--;
            if (nodes[i].type == NODE_TREE) {
                wood++;
                snprintf(statusMsg, sizeof(statusMsg), "Chopped tree! (+1 Wood)");
            } else if (nodes[i].type == NODE_ROCK) {
                stone++;
                snprintf(statusMsg, sizeof(statusMsg), "Mined rock! (+1 Stone)");
            } else if (nodes[i].type == NODE_BERRY) {
                berries++;
                snprintf(statusMsg, sizeof(statusMsg), "Picked berries! (+1 Berry)");
            }
            if (nodes[i].hp <= 0) {
                nodes[i].type = NODE_EMPTY;
            }
            return;
        }
    }
    snprintf(statusMsg, sizeof(statusMsg), "Nothing close enough to gather.");
}

void drawBottomUI() {
    consoleClear();
    printf("\x1b[1;1H=== DS SURVIVAL: DAY %d (%s) ===", dayCount, isNight ? "NIGHT" : "DAY");
    printf("\x1b[3;1HHP: %3d%%  Hunger: %3d%%  Warm: %3d%%", hp, hunger, warmth);
    printf("\x1b[5;1HWood: %2d   Stone: %2d   Berries: %2d", wood, stone, berries);
    printf("\x1b[7;1H> %s", statusMsg);

    // Touchscreen Button 1 (Y: rows 10-14 -> pixels 80-118)
    printf("\x1b[10;1H+------------------------------+");
    printf("\x1b[11;1H| [TAP] CRAFT CAMPFIRE         |");
    printf("\x1b[12;1H| Cost: 3 Wood + 2 Stone       |");
    printf("\x1b[13;1H+------------------------------+");

    // Touchscreen Button 2 (Y: rows 15-19 -> pixels 120-158)
    printf("\x1b[15;1H+------------------------------+");
    printf("\x1b[16;1H| [TAP] EAT BERRY (+25 Hunger) |");
    printf("\x1b[17;1H| Cost: 1 Berry                |");
    printf("\x1b[18;1H+------------------------------+");

    // Touchscreen Button 3 (Y: rows 20-23 -> pixels 160-188)
    printf("\x1b[20;1H+------------------------------+");
    printf("\x1b[21;1H| [TAP] FORAGE / RESPAWN NODES |");
    printf("\x1b[22;1H+------------------------------+");
}

int main(void) {
    // Top screen: 16-bit bitmap mode
    videoSetMode(MODE_5_2D);
    vramSetBankA(VRAM_A_MAIN_BG);
    int bg = bgInit(3, BgType_Bmp16, BgSize_B16_256x256, 0, 0);
    u16* fb = bgGetGfxPtr(bg);

    // Bottom screen: text console for stats & touch buttons
    consoleDemoInit();

    spawnWorld();
    touchPosition touch;

    while (pmMainLoop()) {
        scanKeys();
        u32 held = keysHeld();
        u32 down = keysDown();

        if (hp > 0) {
            // Movement
            int speed = 2;
            if ((held & KEY_LEFT) && px > 4) px -= speed;
            if ((held & KEY_RIGHT) && px < SCREEN_W - 14) px += speed;
            if ((held & KEY_UP) && py > 4) py -= speed;
            if ((held & KEY_DOWN) && py < SCREEN_H - 14) py += speed;

            // Gather with A button
            if (down & KEY_A) {
                gatherNearby();
            }

            // Touchscreen crafting & actions
            if (down & KEY_TOUCH) {
                touchRead(&touch);
                if (touch.py >= 80 && touch.py <= 115) {
                    if (wood >= 3 && stone >= 2) {
                        wood -= 3;
                        stone -= 2;
                        placeCampfire();
                        snprintf(statusMsg, sizeof(statusMsg), "Built a Campfire!");
                    } else {
                        snprintf(statusMsg, sizeof(statusMsg), "Need 3 Wood & 2 Stone!");
                    }
                } else if (touch.py >= 120 && touch.py <= 155) {
                    if (berries >= 1) {
                        berries--;
                        hunger += 25;
                        if (hunger > 100) hunger = 100;
                        hp += 5;
                        if (hp > 100) hp = 100;
                        snprintf(statusMsg, sizeof(statusMsg), "Ate a berry! (+25 Hunger)");
                    } else {
                        snprintf(statusMsg, sizeof(statusMsg), "No berries in bag!");
                    }
                } else if (touch.py >= 160 && touch.py <= 190) {
                    spawnWorld();
                    snprintf(statusMsg, sizeof(statusMsg), "Explored new resource nodes!");
                }
            }

            // Time & Survival Stats (60 FPS)
            timeTicks++;
            if (timeTicks >= 3600) {
                timeTicks = 0;
                dayCount++;
            }
            isNight = (timeTicks >= 1800);

            // Check warmth near campfire
            bool nearFire = false;
            for (int i = 0; i < MAX_NODES; i++) {
                if (nodes[i].type == NODE_FIRE) {
                    nodes[i].hp--;
                    if (nodes[i].hp <= 0) nodes[i].type = NODE_EMPTY;
                    if (abs(px - nodes[i].x) < 36 && abs(py - nodes[i].y) < 36) {
                        nearFire = true;
                    }
                }
            }

            // Drain hunger & warmth every 1.5 seconds (90 frames)
            if (timeTicks % 90 == 0) {
                if (hunger > 0) hunger--;
                if (nearFire) {
                    warmth += 4;
                    if (warmth > 100) warmth = 100;
                } else if (isNight) {
                    warmth -= 2;
                    if (warmth < 0) warmth = 0;
                } else {
                    if (warmth < 100) warmth++;
                }

                if (hunger == 0 || warmth == 0) {
                    hp -= 3;
                    if (hp < 0) hp = 0;
                }
            }
        } else {
            snprintf(statusMsg, sizeof(statusMsg), "YOU PERISHED! Press START to retry");
            if (down & KEY_START) {
                hp = 100; hunger = 100; warmth = 100;
                wood = 0; stone = 0; berries = 0;
                dayCount = 1; timeTicks = 0;
                px = 120; py = 90;
                spawnWorld();
                snprintf(statusMsg, sizeof(statusMsg), "New run started!");
            }
        }

        // Render Top Screen
        u16 groundColor = isNight ? RGB15(3, 6, 10) : RGB15(6, 16, 6);
        drawRect(fb, 0, 0, SCREEN_W, SCREEN_H, groundColor);

        for (int i = 0; i < MAX_NODES; i++) {
            if (nodes[i].type == NODE_TREE) {
                drawRect(fb, nodes[i].x + 4, nodes[i].y + 8, 4, 6, RGB15(14, 8, 3));
                drawRect(fb, nodes[i].x + 1, nodes[i].y + 1, 10, 8, RGB15(2, 22, 4));
            } else if (nodes[i].type == NODE_ROCK) {
                drawRect(fb, nodes[i].x + 2, nodes[i].y + 3, 10, 8, RGB15(16, 16, 18));
            } else if (nodes[i].type == NODE_BERRY) {
                drawRect(fb, nodes[i].x + 2, nodes[i].y + 3, 9, 8, RGB15(3, 14, 3));
                drawRect(fb, nodes[i].x + 4, nodes[i].y + 5, 2, 2, RGB15(31, 4, 4));
                drawRect(fb, nodes[i].x + 8, nodes[i].y + 7, 2, 2, RGB15(31, 4, 4));
            } else if (nodes[i].type == NODE_FIRE) {
                // Warm glow ring + flame
                drawRect(fb, nodes[i].x - 6, nodes[i].y - 6, 22, 22, RGB15(18, 10, 2));
                drawRect(fb, nodes[i].x + 2, nodes[i].y + 2, 6, 6, RGB15(31, 24, 2));
            }
        }

        // Draw Survivor
        drawRect(fb, px, py, 10, 10, RGB15(28, 22, 16)); // Head/skin
        drawRect(fb, px + 1, py + 5, 8, 5, RGB15(4, 14, 28)); // Tunic

        if (timeTicks % 6 == 0) {
            drawBottomUI();
        }

        swiWaitForVBlank();
    }
    return 0;
}
