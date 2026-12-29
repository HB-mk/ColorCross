
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#define BOARD 5
#define COLORS 6
#define CROSSES 3
#define DIRECTIONS 4
#define MOVES 12
#define LEVELS 300

#define UP 0
#define RIGHT 1
#define DOWN 2
#define LEFT 3

#define SCREEN_W 400
#define SCREEN_H 240
#define BOTTOM_W 320

#define C2D_RGBA(r,g,b,a) ((u32)(r) | ((u32)(g)<<8) | ((u32)(b)<<16) | ((u32)(a)<<24))

static const int dx[4] = {0, 1, 0, -1};
static const int dy[4] = {-1, 0, 1, 0};

static const u32 palette[COLORS] = {
    C2D_RGBA(245, 75, 85, 255),
    C2D_RGBA(65, 195, 115, 255),
    C2D_RGBA(255, 205, 55, 255),
    C2D_RGBA(65, 145, 245, 255),
    C2D_RGBA(175, 100, 230, 255),
    C2D_RGBA(45, 205, 205, 255)
};

static const char *arrows[4] = {"^", ">", "v", "<"};

static C3D_RenderTarget *topTarget;
static C3D_RenderTarget *bottomTarget;
static C2D_TextBuf textBuffer;

static int boardColors[BOARD][BOARD];
static bool removed[BOARD][BOARD];
static bool buttonUsed[CROSSES][DIRECTIONS];
static int buttonColors[CROSSES][DIRECTIONS];
static int routeTokens[MOVES];

static int playerX, playerY;
static int moveCount, mistakes, currentLevel;
static bool completed;
static bool inMenu = true;
static bool showHelp = false;

static uint32_t rngState = 1;

static const float crossX[3] = {53.0f, 160.0f, 267.0f};
static const float crossY = 119.0f;
static const float buttonSize = 27.0f;
static const float buttonOffset = 34.0f;

/* ---------- RANDOM ---------- */

static uint32_t randomNumber(void)
{
    uint32_t x = rngState;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rngState = x ? x : 1;
    return rngState;
}

static int randomRange(int max)
{
    return (int)(randomNumber() % (uint32_t)max);
}

/* ---------- DRAW HELPERS ---------- */

static void rect(float x, float y, float w, float h, u32 color)
{
    C2D_DrawRectSolid(x, y, 0.5f, w, h, color);
}

static void textAt(const char *value, float x, float y,
                   float scale, u32 color, bool centered)
{
    C2D_Text text;
    C2D_TextBufClear(textBuffer);
    C2D_TextParse(&text, textBuffer, value);
    C2D_TextOptimize(&text);

    u32 flags = C2D_WithColor;
    if (centered) flags |= C2D_AlignCenter;

    C2D_DrawText(&text, flags, x, y, 0.1f,
                 scale, scale, color);
}

static void panel(float x, float y, float w, float h)
{
    rect(x + 3, y + 4, w, h, C2D_RGBA(8, 15, 35, 100));
    rect(x, y, w, h, C2D_RGBA(27, 39, 68, 255));
    rect(x + 2, y + 2, w - 4, h - 4, C2D_RGBA(39, 54, 88, 255));
}

static void drawBlock(float x, float y, float size, u32 color)
{
    rect(x + 3, y + 5, size, size, C2D_RGBA(5, 10, 25, 100));
    rect(x, y + 3, size, size, C2D_RGBA(20, 25, 45, 255));
    rect(x, y, size, size, color);
    rect(x + 3, y + 3, size - 6, 4, C2D_RGBA(255, 255, 255, 65));
    rect(x + 3, y + size - 5, size - 6, 2,
         C2D_RGBA(0, 0, 0, 55));
}

/* ---------- LEVEL GENERATION ---------- */

static void generateLevel(void)
{
    memset(removed, 0, sizeof(removed));
    memset(buttonUsed, 0, sizeof(buttonUsed));

    rngState = 0xA341316Cu ^ ((uint32_t)currentLevel * 7919u);
    if (!rngState) rngState = 1;

    for (int y = 0; y < BOARD; y++)
        for (int x = 0; x < BOARD; x++)
            boardColors[y][x] = randomRange(COLORS);

    /*
       A fixed loop around the outside of the board.
       The 12 destination squares are all different.
       The final move returns to the starting square.
    */
    const int routeX[MOVES] = {
        2, 3, 4, 4, 4, 4, 3, 2, 1, 1, 1, 1
    };
    const int routeY[MOVES] = {
        1, 1, 1, 2, 3, 4, 4, 4, 4, 3, 2, 1
    };

    const int routeDirection[MOVES] = {
        RIGHT, RIGHT, RIGHT,
        DOWN, DOWN, DOWN,
        LEFT, LEFT, LEFT,
        UP, UP, UP
    };

    playerX = 1;
    playerY = 1;

    for (int i = 0; i < MOVES; i++)
    {
        int cross = i % CROSSES;
        int direction = routeDirection[i];
        int color = boardColors[routeY[i]][routeX[i]];

        routeTokens[i] = cross * DIRECTIONS + direction;
        buttonColors[cross][direction] = color;
    }

    moveCount = 0;
    mistakes = 0;
    completed = false;
}

/* ---------- GAME LOGIC ---------- */

static void makeMove(int cross, int direction)
{
    if (inMenu || completed) return;
    if (cross < 0 || cross >= CROSSES) return;
    if (direction < 0 || direction >= DIRECTIONS) return;
    if (buttonUsed[cross][direction]) return;

    int token = cross * DIRECTIONS + direction;

    if (moveCount >= MOVES || routeTokens[moveCount] != token)
    {
        mistakes++;
        return;
    }

    int nx = playerX + dx[direction];
    int ny = playerY + dy[direction];

    if (nx < 0 || nx >= BOARD || ny < 0 || ny >= BOARD)
    {
        mistakes++;
        return;
    }

    if (boardColors[ny][nx] != buttonColors[cross][direction])
    {
        mistakes++;
        return;
    }

    buttonUsed[cross][direction] = true;
    removed[playerY][playerX] = true;

    playerX = nx;
    playerY = ny;
    moveCount++;

    if (moveCount >= MOVES)
    {
        completed = true;
        removed[playerY][playerX] = false;
    }
}

/* ---------- TOP SCREEN ---------- */

static void drawTopScreen(void)
{
    rect(0, 0, 400, 240, C2D_RGBA(19, 28, 52, 255));

    /* Decorative background */
    for (int i = 0; i < 10; i++)
        rect((float)(i * 43), 0, 1, 240,
             C2D_RGBA(255, 255, 255, 10));

    textAt("COLOR CROSS", 200, 8, 0.72f,
           C2D_RGBA(255, 255, 255, 255), true);

    char info[64];
    snprintf(info, sizeof(info), "LEVEL %03d / %03d",
             currentLevel, LEVELS);
    textAt(info, 200, 37, 0.48f,
           C2D_RGBA(180, 205, 245, 255), true);

    panel(64, 65, 272, 153);

    const float tile = 27.0f;
    const float gap = 7.0f;
    const float startX = 97.0f;
    const float startY = 78.0f;

    for (int y = 0; y < BOARD; y++)
    {
        for (int x = 0; x < BOARD; x++)
        {
            float px = startX + x * (tile + gap);
            float py = startY + y * (tile + gap);

            if (removed[y][x])
            {
                rect(px, py, tile, tile,
                     C2D_RGBA(18, 25, 42, 255));
                continue;
            }

            drawBlock(px, py, tile, palette[boardColors[y][x]]);

            if (x == playerX && y == playerY)
            {
                rect(px + 7, py + 7, 13, 13,
                     C2D_RGBA(255, 255, 255, 255));
                rect(px + 10, py + 10, 7, 7,
                     C2D_RGBA(30, 40, 65, 255));
            }
        }
    }

    snprintf(info, sizeof(info), "STAPPEN  %02d / %02d",
             moveCount, MOVES);
    textAt(info, 200, 224, 0.40f,
           C2D_RGBA(220, 230, 250, 255), true);

    if (completed)
    {
        panel(108, 91, 184, 60);
        textAt("LEVEL VOLTOOID!", 200, 101, 0.58f,
               C2D_RGBA(255, 225, 75, 255), true);
        textAt("Druk op A voor verder", 200, 128, 0.38f,
               C2D_RGBA(255, 255, 255, 255), true);
    }
}

/* ---------- BOTTOM SCREEN ---------- */

static void drawDirectionButton(float cx, float cy,
                                int cross, int direction)
{
    if (buttonUsed[cross][direction]) return;

    float x = cx - buttonSize / 2;
    float y = cy - buttonSize / 2;

    u32 color = palette[buttonColors[cross][direction]];

    rect(x + 2, y + 4, buttonSize, buttonSize,
         C2D_RGBA(0, 0, 0, 100));
    rect(x, y + 2, buttonSize, buttonSize,
         C2D_RGBA(15, 22, 40, 255));
    rect(x, y, buttonSize, buttonSize, color);
    rect(x + 3, y + 3, buttonSize - 6, 3,
         C2D_RGBA(255, 255, 255, 85));

    textAt(arrows[direction], cx, cy - 10, 0.55f,
           C2D_RGBA(255, 255, 255, 255), true);
}

static void drawCross(int cross)
{
    float cx = crossX[cross];
    float cy = crossY;

    /* Separate background for each cross */
    panel(cx - 43, 48, 86, 145);

    char label[8];
    snprintf(label, sizeof(label), "%c", 'A' + cross);
    textAt(label, cx, 53, 0.45f,
           C2D_RGBA(255, 225, 100, 255), true);

    /* Small neutral center hub */
    C2D_DrawCircleSolid(cx, cy, 0.4f, 11,
                        C2D_RGBA(75, 90, 120, 255));
    C2D_DrawCircleSolid(cx, cy, 0.3f, 5,
                        C2D_RGBA(180, 195, 220, 255));

    drawDirectionButton(cx, cy - buttonOffset, cross, UP);
    drawDirectionButton(cx + buttonOffset, cy, cross, RIGHT);
    drawDirectionButton(cx, cy + buttonOffset, cross, DOWN);
    drawDirectionButton(cx - buttonOffset, cy, cross, LEFT);
}

static void drawBottomScreen(void)
{
    rect(0, 0, 320, 240, C2D_RGBA(17, 26, 48, 255));

    textAt("KIES EEN KLEURKNOP", 160, 10, 0.55f,
           C2D_RGBA(255, 255, 255, 255), true);

    drawCross(0);
    drawCross(1);
    drawCross(2);

    if (completed)
        textAt("KLAAR! DRUK OP A", 160, 207, 0.42f,
               C2D_RGBA(255, 225, 75, 255), true);
    else
        textAt("Tik op de passende richting", 160, 207, 0.38f,
               C2D_RGBA(190, 210, 240, 255), true);

    char stats[48];
    snprintf(stats, sizeof(stats), "FOUTEN: %d", mistakes);
    textAt(stats, 160, 225, 0.34f,
           C2D_RGBA(145, 165, 200, 255), true);
}

/* ---------- MENU ---------- */

static void drawMenu(void)
{
    rect(0, 0, 400, 240, C2D_RGBA(19, 28, 52, 255));

    textAt("COLOR CROSS", 200, 42, 1.15f,
           C2D_RGBA(255, 220, 75, 255), true);

    textAt("KLEUREN • RICHTINGEN • PUZZELS", 200, 85, 0.45f,
           C2D_RGBA(220, 235, 255, 255), true);

    panel(92, 116, 216, 48);
    textAt("DRUK OP A OM TE STARTEN", 200, 130, 0.48f,
           C2D_RGBA(255, 255, 255, 255), true);

    textAt("300 LEVELS", 200, 183, 0.48f,
           C2D_RGBA(100, 220, 170, 255), true);

    textAt("B = MENU / TERUG", 200, 213, 0.35f,
           C2D_RGBA(165, 185, 220, 255), true);
}

/* ---------- TOUCH ---------- */

static void handleTouch(void)
{
    if (inMenu) return;
    if (completed) return;

    touchPosition touch;
    hidTouchRead(&touch);

    float tx = (float)touch.px;
    float ty = (float)touch.py;

    for (int cross = 0; cross < CROSSES; cross++)
    {
        float cx = crossX[cross];
        float cy = crossY;

        if (tx >= cx - 43 && tx <= cx + 43 &&
            ty >= 48 && ty <= 193)
        {
            if (ty < cy - 17)
                makeMove(cross, UP);
            else if (ty > cy + 17)
                makeMove(cross, DOWN);
            else if (tx < cx - 17)
                makeMove(cross, LEFT);
            else if (tx > cx + 17)
                makeMove(cross, RIGHT);

            return;
        }
    }
}

/* ---------- MAIN ---------- */

int main(void)
{
    gfxInitDefault();

    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE))
    {
        gfxExit();
        return 1;
    }

    if (!C2D_Init(C2D_DEFAULT_MAX_OBJECTS))
    {
        C3D_Fini();
        gfxExit();
        return 1;
    }

    C2D_Prepare();

    topTarget = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    bottomTarget = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);

    textBuffer = C2D_TextBufNew(2048);

    if (!topTarget || !bottomTarget || !textBuffer)
    {
        if (textBuffer) C2D_TextBufDelete(textBuffer);
        C2D_Fini();
        C3D_Fini();
        gfxExit();
        return 1;
    }

    currentLevel = 1;
    generateLevel();

    while (aptMainLoop())
    {
        hidScanInput();

        u32 pressedKeys = hidKeysDown();

        if (pressedKeys & KEY_START)
            break;

        if (pressedKeys & KEY_B)
        {
            if (inMenu)
                inMenu = false;
            else
                inMenu = true;
        }

        if (pressedKeys & KEY_A)
        {
            if (inMenu)
            {
                inMenu = false;
                generateLevel();
            }
            else if (completed)
            {
                currentLevel++;
                if (currentLevel > LEVELS)
                    currentLevel = 1;
                generateLevel();
            }
        }

        if (pressedKeys & KEY_TOUCH)
            handleTouch();

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

        C2D_SceneBegin(topTarget);
        if (inMenu)
            drawMenu();
        else
            drawTopScreen();

        C2D_SceneBegin(bottomTarget);
        if (inMenu)
        {
            rect(0, 0, 320, 240, C2D_RGBA(17, 26, 48, 255));
            textAt("COLOR CROSS", 160, 65, 0.75f,
                   C2D_RGBA(255, 220, 75, 255), true);
            textAt("Gebruik A om te starten", 160, 112, 0.45f,
                   C2D_RGBA(255, 255, 255, 255), true);
            textAt("START = afsluiten", 160, 185, 0.38f,
                   C2D_RGBA(165, 185, 220, 255), true);
        }
        else
            drawBottomScreen();

        C3D_FrameEnd();
        gspWaitForVBlank();
    }

    C2D_TextBufDelete(textBuffer);
    C2D_Fini();
    C3D_Fini();
    gfxExit();

    return 0;
}
