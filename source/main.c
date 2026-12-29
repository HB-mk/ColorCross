#include <3ds.h>
#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>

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

static const int dx[DIRECTIONS] = { 0, 1, 0, -1 };
static const int dy[DIRECTIONS] = { -1, 0, 1, 0 };

static const char *colorNames[COLORS] = {
    "ROOD", "GROEN", "GEEL",
    "BLAUW", "PAARS", "CYAAN"
};

static const char colorLetters[COLORS] = {
    'R', 'G', 'Y', 'B', 'P', 'C'
};

static PrintConsole topConsole;
static PrintConsole bottomConsole;

static int boardColors[BOARD][BOARD];
static bool removed[BOARD][BOARD];

static int buttonColors[CROSSES][DIRECTIONS];
static int routeTokens[MOVES];

static int playerX;
static int playerY;

static int moveCount;
static int mistakes;
static int currentLevel;

static bool completed;
static bool redraw;

static char message[100];

static uint32_t rngState = 1;

/* -------------------------------------------------- */
/* RANDOM                                               */
/* -------------------------------------------------- */

static uint32_t randomNumber(void)
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;

    return rngState;
}

static int randomRange(int max)
{
    if (max <= 0)
        return 0;

    return (int)(randomNumber() % (uint32_t)max);
}

/* -------------------------------------------------- */
/* GAME HELPERS                                         */
/* -------------------------------------------------- */

static bool insideBoard(int x, int y)
{
    return x >= 0 && x < BOARD &&
           y >= 0 && y < BOARD;
}

static char colorLetter(int color)
{
    if (color < 0 || color >= COLORS)
        return '?';

    return colorLetters[color];
}

/* -------------------------------------------------- */
/* LEVEL GENERATION                                     */
/* -------------------------------------------------- */

static void generateLevel(void)
{
    memset(removed, 0, sizeof(removed));

    rngState = 0xA341316Cu ^
               ((uint32_t)currentLevel * 2654435761u);

    if (rngState == 0)
        rngState = 1;

    /* Fill the board with random colors. */

    for (int y = 0; y < BOARD; y++)
    {
        for (int x = 0; x < BOARD; x++)
        {
            boardColors[y][x] = randomRange(COLORS);
        }
    }

    /*
       Fixed route around the outside of the board:

       (1,1) -> right -> right -> right
       down -> down -> down
       left -> left -> left
       up -> up -> up

       Every direction is used three times.
    */

    const int directions[MOVES] = {
        RIGHT, RIGHT, RIGHT,
        DOWN, DOWN, DOWN,
        LEFT, LEFT, LEFT,
        UP, UP, UP
    };

    int routeX[MOVES + 1];
    int routeY[MOVES + 1];

    routeX[0] = 1;
    routeY[0] = 1;

    /* Build the route and assign the twelve buttons. */

    for (int i = 0; i < MOVES; i++)
    {
        int direction = directions[i];

        int cross = i % CROSSES;

        int token = cross * DIRECTIONS + direction;

        routeTokens[i] = token;

        routeX[i + 1] = routeX[i] + dx[direction];
        routeY[i + 1] = routeY[i] + dy[direction];
    }

    /*
       Give each destination tile a color.
       The matching button receives the same color.
    */

    for (int i = 0; i < MOVES; i++)
    {
        int token = routeTokens[i];

        int cross = token / DIRECTIONS;
        int direction = token % DIRECTIONS;

        int x = routeX[i + 1];
        int y = routeY[i + 1];

        int color = randomRange(COLORS);

        if (insideBoard(x, y))
        {
            boardColors[y][x] = color;
            buttonColors[cross][direction] = color;
        }
    }

    playerX = routeX[0];
    playerY = routeY[0];

    moveCount = 0;
    mistakes = 0;
    completed = false;

    strcpy(
        message,
        "Volg de kleuren en gebruik alle richtingen!"
    );

    redraw = true;
}

/* -------------------------------------------------- */
/* MOVEMENT                                             */
/* -------------------------------------------------- */

static void makeMove(int cross, int direction)
{
    if (completed)
        return;

    if (cross < 0 || cross >= CROSSES)
        return;

    if (direction < 0 || direction >= DIRECTIONS)
        return;

    int expectedToken = routeTokens[moveCount];

    int selectedToken =
        cross * DIRECTIONS + direction;

    /* Only the expected button can be used. */

    if (selectedToken != expectedToken)
    {
        mistakes++;

        strcpy(message, "Verkeerde richting!");

        redraw = true;
        return;
    }

    int nx = playerX + dx[direction];
    int ny = playerY + dy[direction];

    if (!insideBoard(nx, ny))
    {
        mistakes++;

        strcpy(message, "Je kunt daar niet heen!");

        redraw = true;
        return;
    }

    int selectedColor = buttonColors[cross][direction];
    int tileColor = boardColors[ny][nx];

    /* The button color must match the next tile. */

    if (selectedColor != tileColor)
    {
        mistakes++;

        strcpy(message, "De kleur klopt niet!");

        redraw = true;
        return;
    }

    /* Remove the tile we are leaving. */

    removed[playerY][playerX] = true;

    /* Move the player. */

    playerX = nx;
    playerY = ny;

    moveCount++;

    if (moveCount >= MOVES)
    {
        completed = true;

        /*
           The route returns to its starting tile.
           Restore that tile so the player is visible.
        */

        removed[playerY][playerX] = false;

        strcpy(message, "LEVEL VOLTOOID! Druk op A.");
    }
    else
    {
        strcpy(message, "Goed gedaan!");
    }

    redraw = true;
}

/* -------------------------------------------------- */
/* TOP SCREEN                                           */
/* -------------------------------------------------- */

static void drawTopScreen(void)
{
    consoleSelect(&topConsole);
    consoleClear();

    printf("\n");
    printf("          COLOR CROSS\n");
    printf("       ----------------\n\n");

    printf("  LEVEL: %d / %d\n", currentLevel, LEVELS);

    printf(
        "  VOORTGANG: %d / %d\n",
        moveCount,
        MOVES
    );

    printf("  FOUTEN: %d\n\n", mistakes);

    printf("       SPEELBORD\n\n");

    for (int y = 0; y < BOARD; y++)
    {
        printf("       ");

        for (int x = 0; x < BOARD; x++)
        {
            if (x == playerX && y == playerY)
            {
                printf("[@]");
            }
            else if (removed[y][x])
            {
                printf("[ ]");
            }
            else
            {
                printf(
                    "[%c]",
                    colorLetter(boardColors[y][x])
                );
            }
        }

        printf("\n\n");
    }

    printf("\n");

    if (completed)
    {
        printf("       LEVEL VOLTOOID!\n");
        printf("       Druk op A voor\n");
        printf("       het volgende level.\n");
    }
    else
    {
        printf("       @ = JOUW SPELER\n");
        printf("       R G Y B P C\n");
    }
}

/* -------------------------------------------------- */
/* BOTTOM SCREEN                                        */
/* -------------------------------------------------- */

static void drawBottomScreen(void)
{
    consoleSelect(&bottomConsole);
    consoleClear();

    printf("\n");
    printf("          BEDIENING\n");
    printf("      ----------------\n\n");

    for (int cross = 0; cross < CROSSES; cross++)
    {
        printf("        KRUIS %d\n", cross + 1);

        printf(
            "          [UP %c]\n",
            colorLetter(buttonColors[cross][UP])
        );

        printf(
            " [LEFT %c]     [RIGHT %c]\n",
            colorLetter(buttonColors[cross][LEFT]),
            colorLetter(buttonColors[cross][RIGHT])
        );

        printf(
            "          [DOWN %c]\n\n",
            colorLetter(buttonColors[cross][DOWN])
        );
    }

    printf("------------------------------\n");

    printf("%s\n", message);

    printf("\n");

    printf("Tik op een kruis en richting.\n");
    printf("A = Volgend level\n");
    printf("B = Opnieuw beginnen\n");
}

/* -------------------------------------------------- */
/* TOUCHSCREEN                                          */
/* -------------------------------------------------- */

static void handleTouch(void)
{
    if (completed)
        return;

    touchPosition touch;

    hidTouchRead(&touch);

    int x = touch.px;
    int y = touch.py;

    if (x < 0 || x >= 320 ||
        y < 0 || y >= 240)
    {
        return;
    }

    /* Select one of the three crosses. */

    int cross = (x * CROSSES) / 320;

    if (cross < 0)
        cross = 0;

    if (cross >= CROSSES)
        cross = CROSSES - 1;

    /*
       Divide the touchscreen into four directions:

       Top    = UP
       Right  = RIGHT
       Bottom = DOWN
       Left   = LEFT
    */

    int direction;

    if (y < 80)
    {
        direction = UP;
    }
    else if (y >= 160)
    {
        direction = DOWN;
    }
    else
    {
        int localX = x % (320 / CROSSES);

        if (localX < (320 / CROSSES) / 2)
            direction = LEFT;
        else
            direction = RIGHT;
    }

    makeMove(cross, direction);
}

/* -------------------------------------------------- */
/* MAIN                                                 */
/* -------------------------------------------------- */

int main(void)
{
    gfxInitDefault();

    consoleInit(GFX_TOP, &topConsole);
    consoleInit(GFX_BOTTOM, &bottomConsole);

    currentLevel = 1;

    resetGame:
    generateLevel();

    while (aptMainLoop())
    {
        hidScanInput();

        u32 keysDown = hidKeysDown();

        if (keysDown & KEY_START)
            break;

        if (keysDown & KEY_B)
        {
            generateLevel();
        }

        if (keysDown & KEY_A)
        {
            if (completed)
            {
                if (currentLevel < LEVELS)
                    currentLevel++;
                else
                    currentLevel = 1;

                generateLevel();
            }
        }

        if (keysDown & KEY_TOUCH)
        {
            handleTouch();
        }

        if (redraw)
        {
            drawTopScreen();
            drawBottomScreen();

            gfxFlushBuffers();
            gfxSwapBuffers();

            redraw = false;
        }

        gspWaitForVBlank();
    }

    gfxExit();

    return 0;
}
