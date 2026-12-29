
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

#define C_RED 41
#define C_GREEN 42
#define C_YELLOW 43
#define C_BLUE 44
#define C_PURPLE 45
#define C_CYAN 46

static const int colorCodes[COLORS] = {
    C_RED, C_GREEN, C_YELLOW,
    C_BLUE, C_PURPLE, C_CYAN
};

static const int dx[4] = {0, 1, 0, -1};
static const int dy[4] = {-1, 0, 1, 0};

static PrintConsole topConsole;
static PrintConsole bottomConsole;

static uint32_t rngState = 1;

static int boardColors[BOARD][BOARD];
static bool removed[BOARD][BOARD];
static bool used[CROSSES][DIRECTIONS];

static int routeTokens[MOVES];
static int routeX[MOVES + 1];
static int routeY[MOVES + 1];
static int buttonColors[CROSSES][DIRECTIONS];

static int playerX;
static int playerY;
static int currentLevel = 1;
static int moveCount = 0;
static int mistakes = 0;

static bool completed = false;
static char message[64] = "Kies een richting.";

static uint32_t randomNumber(void)
{
    rngState ^= rngState << 13;
    rngState ^= rngState >> 17;
    rngState ^= rngState << 5;
    return rngState;
}

static int randomRange(int max)
{
    return (int)(randomNumber() % (uint32_t)max);
}

static bool insideBoard(int x, int y)
{
    return x >= 0 && x < BOARD &&
           y >= 0 && y < BOARD;
}

static bool visited[BOARD][BOARD];

static bool generatePath(int step)
{
    if (step == MOVES)
        return true;

    int choices[MOVES];
    int count = 0;

    for (int i = 0; i < MOVES; i++)
    {
        bool alreadyUsed = false;

        for (int j = 0; j < step; j++)
            if (routeTokens[j] == i)
                alreadyUsed = true;

        if (!alreadyUsed)
            choices[count++] = i;
    }

    for (int i = count - 1; i > 0; i--)
    {
        int j = randomRange(i + 1);
        int temp = choices[i];
        choices[i] = choices[j];
        choices[j] = temp;
    }

    int x = routeX[step];
    int y = routeY[step];

    for (int i = 0; i < count; i++)
    {
        int token = choices[i];
        int direction = token % DIRECTIONS;

        int nx = x + dx[direction];
        int ny = y + dy[direction];

        if (!insideBoard(nx, ny) || visited[ny][nx])
            continue;

        routeTokens[step] = token;
        routeX[step + 1] = nx;
        routeY[step + 1] = ny;

        visited[ny][nx] = true;

        if (generatePath(step + 1))
            return true;

        visited[ny][nx] = false;
    }

    return false;
}

static void generateLevel(void)
{
    memset(visited, 0, sizeof(visited));
    memset(removed, 0, sizeof(removed));
    memset(used, 0, sizeof(used));

    rngState = 0xA341316Cu ^
               ((uint32_t)currentLevel * 2654435761u);

    if (rngState == 0)
        rngState = 1;

    for (int y = 0; y < BOARD; y++)
        for (int x = 0; x < BOARD; x++)
            boardColors[y][x] = randomRange(COLORS);

    routeX[0] = 2;
    routeY[0] = 2;
    visited[2][2] = true;

    while (!generatePath(0))
    {
        memset(visited, 0, sizeof(visited));
        routeX[0] = 2;
        routeY[0] = 2;
        visited[2][2] = true;
    }

    for (int i = 0; i < MOVES; i++)
    {
        int token = routeTokens[i];
        int cross = token / DIRECTIONS;
        int direction = token % DIRECTIONS;

        int x = routeX[i + 1];
        int y = routeY[i + 1];

        int color = randomRange(COLORS);

        boardColors[y][x] = color;
        buttonColors[cross][direction] = color;
    }

    playerX = routeX[0];
    playerY = routeY[0];

    moveCount = 0;
    mistakes = 0;
    completed = false;

    strcpy(message, "Volg de kleuren en gebruik alle richtingen!");
}

static void resetGame(void)
{
    generateLevel();
}

static void moveCursor(int row, int col)
{
    printf("\x1b[%d;%dH", row, col);
}

static void drawTile(int x, int y)
{
    int row = 7 + y * 3;
    int col = 17 + x * 5;

    moveCursor(row, col);

    if (removed[y][x])
    {
        printf("     ");
    }
    else if (x == playerX && y == playerY)
    {
        printf("\x1b[47;30m  P  \x1b[0m");
    }
    else
    {
        printf("\x1b[%dm     \x1b[0m",
               colorCodes[boardColors[y][x]]);
    }
}

static void drawTopScreen(void)
{
    consoleSelect(&topConsole);
    printf("\x1b[2J\x1b[?25l");

    moveCursor(2, 18);
    printf("\x1b[1;36mCOLOR CROSS\x1b[0m");

    moveCursor(4, 17);
    printf("LEVEL %03d / %03d", currentLevel, LEVELS);

    moveCursor(5, 15);
    printf("VOORTGANG: %02d / %02d", moveCount, MOVES);

    for (int y = 0; y < BOARD; y++)
        for (int x = 0; x < BOARD; x++)
            drawTile(x, y);

    moveCursor(24, 15);
    printf("FOUTEN: %d", mistakes);

    if (completed)
    {
        moveCursor(26, 13);
        printf("\x1b[1;32mLEVEL VOLTOOID!\x1b[0m");

        moveCursor(28, 10);
        printf("DRUK OP A VOOR HET VOLGENDE LEVEL");
    }
    else
    {
        moveCursor(27, 15);
        printf("P = SPELER");
    }
}

static void drawButton(
    int row,
    int col,
    int color,
    bool disabled,
    const char *label
)
{
    moveCursor(row, col);

    if (disabled)
        printf("\x1b[47;30m  X  \x1b[0m");
    else
        printf("\x1b[%dm %s \x1b[0m",
               colorCodes[color], label);
}

static void drawBottomScreen(void)
{
    consoleSelect(&bottomConsole);
    printf("\x1b[2J\x1b[?25l");

    moveCursor(2, 16);
    printf("KIES JE KRUIS");

    for (int c = 0; c < CROSSES; c++)
    {
        int center = 9 + c * 15;

        moveCursor(4, center - 3);
        printf("KRUIS %d", c + 1);

        drawButton(
            7, center - 2,
            buttonColors[c][UP],
            used[c][UP], "UP"
        );

        drawButton(
            13, center + 2,
            buttonColors[c][RIGHT],
            used[c][RIGHT], "RIGHT"
        );

        drawButton(
            19, center - 2,
            buttonColors[c][DOWN],
            used[c][DOWN], "DOWN"
        );

        drawButton(
            13, center - 6,
            buttonColors[c][LEFT],
            used[c][LEFT], "LEFT"
        );
    }

    moveCursor(23, 2);
    printf("----------------------------------------------");

    moveCursor(25, 2);
    printf("%.45s", message);

    moveCursor(28, 2);
    printf("START: OPNIEUW   B: TERUG");
}

static void makeMove(int cross, int direction)
{
    if (completed || used[cross][direction])
        return;

    int expected = routeTokens[moveCount];

    if (expected != cross * DIRECTIONS + direction)
    {
        mistakes++;
        strcpy(message, "Niet de juiste richting. Probeer opnieuw!");
        return;
    }

    int nx = playerX + dx[direction];
    int ny = playerY + dy[direction];

    if (!insideBoard(nx, ny))
    {
        strcpy(message, "Ongeldige beweging!");
        return;
    }

    if (boardColors[ny][nx] != buttonColors[cross][direction])
    {
        mistakes++;
        strcpy(message, "De kleur komt niet overeen!");
        return;
    }

    removed[playerY][playerX] = true;
    used[cross][direction] = true;

    playerX = nx;
    playerY = ny;

    moveCount++;

    if (moveCount == MOVES)
    {
        completed = true;
        strcpy(message, "Geweldig! Alle 12 richtingen gebruikt!");
    }
    else
    {
        strcpy(message, "Goed gedaan! Ga verder.");
    }
}

static void handleTouch(touchPosition touch)
{
    int cross = touch.px / 106;

    if (cross < 0 || cross >= CROSSES)
        return;

    int localX = touch.px - cross * 106;
    int y = touch.py;

    int direction = -1;

    if (y >= 35 && y < 85 &&
        localX >= 25 && localX <= 80)
        direction = UP;

    else if (y >= 85 && y < 155)
    {
        if (localX < 35)
            direction = LEFT;
        else if (localX > 70)
            direction = RIGHT;
    }

    else if (y >= 155 && y < 215 &&
             localX >= 25 && localX <= 80)
        direction = DOWN;

    if (direction >= 0)
        makeMove(cross, direction);
}

int main(void)
{
    gfxInitDefault();

    consoleInit(GFX_TOP, &topConsole);
    consoleInit(GFX_BOTTOM, &bottomConsole);

    resetGame();

    consoleSelect(&topConsole);
    printf("\x1b[?25l");

    consoleSelect(&bottomConsole);
    printf("\x1b[?25l");

    bool redraw = true;

    while (aptMainLoop())
    {
        hidScanInput();

        u32 keys = hidKeysDown();

        if (keys & KEY_B)
            break;

        if (keys & KEY_START)
        {
            resetGame();
            redraw = true;
        }

        if (completed && (keys & KEY_A))
        {
            if (currentLevel < LEVELS)
                currentLevel++;
            else
                currentLevel = 1;

            resetGame();
            redraw = true;
        }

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
            gfxSwapBuffers();

            redraw = false;
        }

        gspWaitForVBlank();
    }

    gfxExit();
    return 0;
}
