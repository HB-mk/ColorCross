
#include <3ds.h>
#include <stdio.h>
#include <stdbool.h>
#include <string.h>

#define UP      0
#define RIGHT   1
#define DOWN    2
#define LEFT    3

#define CYAN    46
#define RED     41
#define BLUE    44
#define PURPLE  45
#define GREEN   42
#define YELLOW  43
#define ORANGE  43
#define PINK    45

static PrintConsole topConsole;
static PrintConsole bottomConsole;

static const int tileColors[6] = {
    CYAN, RED, BLUE,
    PURPLE, GREEN, YELLOW
};

static const int crossColors[2][4] = {
    { ORANGE, RED, YELLOW, GREEN },
    { PINK, BLUE, CYAN, PURPLE }
};

static const int dx[4] = { 0, 1, 0, -1 };
static const int dy[4] = { -1, 0, 1, 0 };

static bool used[2][4];
static bool removed[6];

static int playerX = 0;
static int playerY = 0;

static bool won = false;
static char message[64];

static void resetGame(void)
{
    memset(used, 0, sizeof(used));
    memset(removed, 0, sizeof(removed));

    playerX = 0;
    playerY = 0;
    won = false;

    strcpy(message, "Kies een gekleurde richting!");
}

static void moveCursor(int row, int col)
{
    printf("\x1b[%d;%dH", row, col);
}

static void drawButton(
    int row,
    int col,
    const char *label,
    int color,
    bool disabled
)
{
    moveCursor(row, col);

    if (disabled)
        printf("\x1b[47;30m  X  \x1b[0m");
    else
        printf("\x1b[%dm%s\x1b[0m", color, label);
}

static void drawTopScreen(void)
{
    consoleSelect(&topConsole);

    printf("\x1b[2J");
    printf("\x1b[?25l");

    moveCursor(2, 15);
    printf("COLOR CROSS");

    moveCursor(4, 13);
    printf("Bezoek alle vakjes!");

    for (int i = 0; i < 6; i++)
    {
        int x = i % 3;
        int y = i / 3;

        int row = 9 + y * 5;
        int col = 15 + x * 7;

        moveCursor(row, col);

        if (removed[i])
        {
            printf("    ");
        }
        else if (playerX == x && playerY == y)
        {
            printf("\x1b[47;30m P  \x1b[0m");
        }
        else
        {
            printf("\x1b[%dm    \x1b[0m", tileColors[i]);
        }
    }

    moveCursor(23, 12);
    printf("P = jouw positie");

    if (won)
    {
        moveCursor(26, 13);
        printf("PUZZEL VOLTOOID!");
    }
}

static void drawBottomScreen(void)
{
    consoleSelect(&bottomConsole);

    printf("\x1b[2J");
    printf("\x1b[?25l");

    moveCursor(2, 11);
    printf("KIES EEN RICHTING");

    moveCursor(4, 7);
    printf("KRUIS 1");

    moveCursor(4, 27);
    printf("KRUIS 2");

    for (int c = 0; c < 2; c++)
    {
        int center = c == 0 ? 10 : 30;

        drawButton(
            8, center - 2, " UP  ",
            crossColors[c][UP], used[c][UP]
        );

        drawButton(
            15, center + 3, "RIGHT",
            crossColors[c][RIGHT], used[c][RIGHT]
        );

        drawButton(
            22, center - 2, "DOWN ",
            crossColors[c][DOWN], used[c][DOWN]
        );

        drawButton(
            15, center - 7, "LEFT ",
            crossColors[c][LEFT], used[c][LEFT]
        );
    }

    moveCursor(26, 2);
    printf("%-45s", message);

    moveCursor(28, 4);
    printf("START = opnieuw");
}

static void makeMove(int cross, int direction)
{
    if (won || used[cross][direction])
        return;

    int newX = playerX + dx[direction];
    int newY = playerY + dy[direction];

    if (newX < 0 || newX >= 3 ||
        newY < 0 || newY >= 2)
    {
        strcpy(message, "Daar ligt geen vakje!");
        return;
    }

    int next = newY * 3 + newX;

    if (removed[next])
    {
        strcpy(message, "Dat vakje is al weg!");
        return;
    }

    if (tileColors[next] != crossColors[cross][direction])
    {
        strcpy(message, "De kleur klopt niet!");
        return;
    }

    int current = playerY * 3 + playerX;

    removed[current] = true;
    used[cross][direction] = true;

    playerX = newX;
    playerY = newY;

    int count = 0;

    for (int i = 0; i < 6; i++)
    {
        if (removed[i])
            count++;
    }

    if (count == 5)
    {
        won = true;
        strcpy(message, "Gewonnen! Goed gedaan!");
    }
    else
    {
        strcpy(message, "Goede zet!");
    }
}

static void handleTouch(touchPosition touch)
{
    int cross = touch.px < 160 ? 0 : 1;
    int x = touch.px % 160;
    int y = touch.py;

    int direction = -1;

    if (x >= 50 && x <= 110 &&
        y >= 40 && y <= 95)
    {
        direction = UP;
    }
    else if (x >= 105 &&
             y >= 85 && y <= 155)
    {
        direction = RIGHT;
    }
    else if (x >= 50 && x <= 110 &&
             y >= 145 && y <= 205)
    {
        direction = DOWN;
    }
    else if (x <= 55 &&
             y >= 85 && y <= 155)
    {
        direction = LEFT;
    }

    if (direction >= 0)
        makeMove(cross, direction);
}

int main(void)
{
    gfxInitDefault();

    consoleInit(GFX_TOP, &topConsole);
    consoleInit(GFX_BOTTOM, &bottomConsole);

    resetGame();

    /* Verberg de knipperende tekstcursor op beide schermen. */
    consoleSelect(&topConsole);
    printf("\x1b[?25l");

    consoleSelect(&bottomConsole);
    printf("\x1b[?25l");

    bool redraw = true;

    while (aptMainLoop())
    {
        hidScanInput();

        u32 keys = hidKeysDown();

        if (keys & KEY_START)
        {
            resetGame();
            redraw = true;
        }

        if (keys & KEY_B)
            break;

        if (keys & KEY_TOUCH)
        {
            touchPosition touch;
            hidTouchRead(&touch);

            handleTouch(touch);
            redraw = true;
        }

        if (redraw)
        {
            drawTopScreen();
            drawBottomScreen();

            gfxFlushBuffers();

            redraw = false;
        }

        gspWaitForVBlank();
    }

    gfxExit();
    return 0;
}
