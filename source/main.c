
#include <3ds.h>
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

static const int dx[4] = { 0, 1, 0, -1 };
static const int dy[4] = { -1, 0, 1, 0 };

static const int colorRGB[COLORS][3] = {
    {235, 65, 65},    // Rood
    {65, 205, 95},    // Groen
    {255, 215, 55},   // Geel
    {65, 135, 245},   // Blauw
    {185, 90, 225},   // Paars
    {55, 215, 215}    // Cyaan
};

static PrintConsole topConsole;
static PrintConsole bottomConsole;

static int boardColors[BOARD][BOARD];
static bool removed[BOARD][BOARD];

static int buttonColors[CROSSES][DIRECTIONS];
static bool buttonUsed[CROSSES][DIRECTIONS];

static int routeTokens[MOVES];

static int playerX;
static int playerY;

static int moveCount;
static int mistakes;
static int currentLevel;

static bool completed;
static bool redraw = true;

static bool inMenu = true;
static bool showHelp = false;
static bool quitRequested = false;

static int menuSelection = 0;

static char message[100];

static uint32_t rngState = 1;

/* RANDOM GENERATOR */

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

/* KLEUREN */

static void setColor(int color)
{
    if (color < 0 || color >= COLORS)
        color = 0;

    printf("\x1b[48;2;%d;%d;%dm",
        colorRGB[color][0],
        colorRGB[color][1],
        colorRGB[color][2]);
}

static void resetColor(void)
{
    printf("\x1b[0m");
}

static void drawColorBlock(int color)
{
    setColor(color);
    printf("   ");
    resetColor();
}

static bool insideBoard(int x, int y)
{
    return x >= 0 && x < BOARD &&
           y >= 0 && y < BOARD;
}

/* LEVEL GENERATOR */

static void generateLevel(void)
{
    memset(removed, 0, sizeof(removed));
    memset(buttonUsed, 0, sizeof(buttonUsed));

    rngState = 0xA341316Cu ^
               ((uint32_t)currentLevel * 2654435761u);

    if (rngState == 0)
        rngState = 1;

    for (int y = 0; y < BOARD; y++)
    {
        for (int x = 0; x < BOARD; x++)
        {
            boardColors[y][x] = randomRange(COLORS);
        }
    }

    /*
       Route rondom het speelbord.

       RIGHT x3
       DOWN  x3
       LEFT  x3
       UP    x3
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

    for (int i = 0; i < MOVES; i++)
    {
        int direction = directions[i];
        int cross = i % CROSSES;

        int token = cross * DIRECTIONS + direction;

        routeTokens[i] = token;

        routeX[i + 1] =
            routeX[i] + dx[direction];

        routeY[i + 1] =
            routeY[i] + dy[direction];
    }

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

    strcpy(message, "Veel succes!");

    redraw = true;
}

/* SPELERBEWEGING */

static void makeMove(int cross, int direction)
{
    if (completed || inMenu)
        return;

    if (cross < 0 || cross >= CROSSES)
        return;

    if (direction < 0 || direction >= DIRECTIONS)
        return;

    if (buttonUsed[cross][direction])
    {
        strcpy(message, "Deze knop is al gebruikt!");
        redraw = true;
        return;
    }

    if (moveCount >= MOVES)
        return;

    int selectedToken =
        cross * DIRECTIONS + direction;

    int expectedToken = routeTokens[moveCount];

    if (selectedToken != expectedToken)
    {
        mistakes++;
        strcpy(message, "Probeer een andere richting!");
        redraw = true;
        return;
    }

    int nx = playerX + dx[direction];
    int ny = playerY + dy[direction];

    if (!insideBoard(nx, ny))
    {
        mistakes++;
        strcpy(message, "Dat vakje is buiten het bord!");
        redraw = true;
        return;
    }

    int selectedColor = buttonColors[cross][direction];
    int tileColor = boardColors[ny][nx];

    if (selectedColor != tileColor)
    {
        mistakes++;
        strcpy(message, "De kleur klopt niet!");
        redraw = true;
        return;
    }

    // Oude positie verdwijnt.
    removed[playerY][playerX] = true;

    // Gebruikte knop verdwijnt.
    buttonUsed[cross][direction] = true;

    // Speler verplaatsen.
    playerX = nx;
    playerY = ny;

    moveCount++;

    if (moveCount >= MOVES)
    {
        completed = true;

        // Speler blijft zichtbaar op het eindvakje.
        removed[playerY][playerX] = false;

        strcpy(message, "LEVEL VOLTOOID!");
    }
    else
    {
        strcpy(message, "Goed gedaan!");
    }

    redraw = true;
}

/* SPEELBORD */

static void drawTopScreen(void)
{
    consoleSelect(&topConsole);
    consoleClear();

    printf("\n");
    printf("          COLOR CROSS\n");
    printf("     =====================\n\n");

    printf("  LEVEL       %d / %d\n",
        currentLevel, LEVELS);

    printf("  VOORTGANG   %d / %d\n",
        moveCount, MOVES);

    printf("  FOUTEN      %d\n\n", mistakes);

    printf("          SPEELBORD\n\n");

    for (int y = 0; y < BOARD; y++)
    {
        printf("       ");

        for (int x = 0; x < BOARD; x++)
        {
            if (x == playerX && y == playerY)
            {
                // Speler op een gekleurd vakje.
                setColor(boardColors[y][x]);
                printf(" @ ");
                resetColor();
            }
            else if (removed[y][x])
            {
                printf("   ");
            }
            else
            {
                drawColorBlock(boardColors[y][x]);
            }

            printf(" ");
        }

        printf("\n\n");
    }

    printf("\n");

    if (completed)
    {
        printf("      *** GEWONNEN! ***\n");
        printf("        Druk op A\n");
    }
    else
    {
        printf("       @ = SPELER\n");
        printf("     VOLG DE KLEUREN!\n");
    }
}

/* RICHTINGSKNOP */

static void drawButton(int cross, int direction, char symbol)
{
    if (buttonUsed[cross][direction])
    {
        printf("   ");
        return;
    }

    setColor(buttonColors[cross][direction]);

    // Witte pijl op gekleurde achtergrond.
    printf("\x1b[38;2;255;255;255m");
    printf(" %c ", symbol);

    resetColor();
}

/* KLEINE KRUISBEDIENING */

static void drawCross(int cross)
{
    printf("     ");

    // Boven
    drawButton(cross, UP, '^');

    printf("     ");

    // Links en rechts
    printf("\n     ");

    drawButton(cross, LEFT, '<');

    printf("       ");

    drawButton(cross, RIGHT, '>');

    printf("\n     ");

    // Onder
    drawButton(cross, DOWN, 'v');

    printf("\n");
}

/* TOUCHSCREEN */

static void drawBottomScreen(void)
{
    consoleSelect(&bottomConsole);
    consoleClear();

    printf("\n");
    printf("       KLEURBEDIENING\n");
    printf("    =====================\n\n");

    printf("   KRUIS 1       KRUIS 2       KRUIS 3\n\n");

    // Bovenste knoppen van alle kruizen.
    printf("     ");

    for (int c = 0; c < CROSSES; c++)
    {
        drawButton(c, UP, '^');
        printf("          ");
    }

    printf("\n\n");

    // Linker- en rechterknoppen.
    for (int c = 0; c < CROSSES; c++)
    {
        drawButton(c, LEFT, '<');
        printf("       ");
        drawButton(c, RIGHT, '>');
        printf("   ");
    }

    printf("\n\n");

    // Onderste knoppen.
    printf("     ");

    for (int c = 0; c < CROSSES; c++)
    {
        drawButton(c, DOWN, 'v');
        printf("          ");
    }

    printf("\n\n");

    printf("------------------------------\n");
    printf("%s\n", message);

    printf("\n");
    printf("Tik op een gekleurde pijl.\n");
    printf("B = Opnieuw\n");
    printf("START = Afsluiten\n");
}

/* HOOFDMENU */

static void drawMenu(void)
{
    consoleSelect(&topConsole);
    consoleClear();

    printf("\n\n");
    printf("       COLOR CROSS\n");
    printf("    ===================\n\n");

    printf("       * SPEEL HET SPEL *\n\n");

    if (menuSelection == 0)
        printf("      > START SPEL <\n");
    else
        printf("        START SPEL\n");

    if (menuSelection == 1)
        printf("      > SPELUITLEG <\n");
    else
        printf("        SPELUITLEG\n");

    if (menuSelection == 2)
        printf("      > AFSLUITEN <\n");
    else
        printf("        AFSLUITEN\n");

    consoleSelect(&bottomConsole);
    consoleClear();

    printf("\n\n");
    printf("       COLOR CROSS\n\n");

    if (showHelp)
    {
        printf("  HOE SPEEL JE?\n\n");
        printf("  1. Kijk naar het volgende\n");
        printf("     gekleurde vakje.\n\n");
        printf("  2. Kies een pijl met\n");
        printf("     dezelfde kleur.\n\n");
        printf("  3. De gebruikte pijl\n");
        printf("     verdwijnt daarna.\n\n");
        printf("  4. Maak alle 12 zetten.\n\n");
        printf("  B = TERUG");
    }
    else
    {
        printf("  Kies een optie met\n");
        printf("  OMHOOG en OMLAAG.\n\n");
        printf("  A = BEVESTIGEN\n\n");
        printf("  START = AFSLUITEN\n\n");
        printf("  Veel plezier!");
    }
}

/* MENU BEDIENING */

static void handleMenuInput(u32 keys)
{
    if (showHelp)
    {
        if (keys & KEY_B)
        {
            showHelp = false;
            redraw = true;
        }

        return;
    }

    if (keys & KEY_UP)
    {
        menuSelection--;

        if (menuSelection < 0)
            menuSelection = 2;

        redraw = true;
    }

    if (keys & KEY_DOWN)
    {
        menuSelection++;

        if (menuSelection > 2)
            menuSelection = 0;

        redraw = true;
    }

    if (keys & KEY_A)
    {
        if (menuSelection == 0)
        {
            inMenu = false;
            currentLevel = 1;
            generateLevel();
        }
        else if (menuSelection == 1)
        {
            showHelp = true;
            redraw = true;
        }
        else
        {
            quitRequested = true;
        }
    }
}

/* TOUCHSCREEN BEDIENING */

static void handleTouch(void)
{
    if (completed || inMenu)
        return;

    touchPosition touch;
    hidTouchRead(&touch);

    int x = touch.px;
    int y = touch.py;

    if (x >= 320 || y >= 240)
        return;

    int cross = (x * CROSSES) / 320;

    if (cross < 0 || cross >= CROSSES)
        return;

    int direction;

    if (y < 85)
    {
        direction = UP;
    }
    else if (y >= 155)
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

/* MAIN */

int main(void)
{
    gfxInitDefault();

    consoleInit(GFX_TOP, &topConsole);
    consoleInit(GFX_BOTTOM, &bottomConsole);

    currentLevel = 1;

    while (aptMainLoop() && !quitRequested)
    {
        hidScanInput();

        u32 pressedKeys = hidKeysDown();

        if (pressedKeys & KEY_START)
            break;

        if (inMenu)
        {
            handleMenuInput(pressedKeys);
        }
        else
        {
            if (pressedKeys & KEY_B)
            {
                generateLevel();
            }

            if ((pressedKeys & KEY_A) && completed)
            {
                if (currentLevel < LEVELS)
                    currentLevel++;
                else
                    currentLevel = 1;

                generateLevel();
            }

            if (pressedKeys & KEY_TOUCH)
            {
                handleTouch();
            }
        }

        if (redraw)
        {
            if (inMenu)
            {
                drawMenu();
            }
            else
            {
                drawTopScreen();
                drawBottomScreen();
            }

            gfxFlushBuffers();
            gfxSwapBuffers();

            redraw = false;
        }

        gspWaitForVBlank();
    }

    gfxExit();

    return 0;
}
