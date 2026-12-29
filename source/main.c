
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

#define MENU_MAIN 0
#define MENU_LEVELS 1
#define MENU_HELP 2
#define MENU_RECORDS 3

#define C2D_RGBA(r,g,b,a) \
    ((u32)(r) | ((u32)(g)<<8) | ((u32)(b)<<16) | ((u32)(a)<<24))

static const int dx[4] = {0, 1, 0, -1};
static const int dy[4] = {-1, 0, 1, 0};

static const u32 palette[COLORS] = {
    C2D_RGBA(245,75,85,255),
    C2D_RGBA(65,195,115,255),
    C2D_RGBA(255,205,55,255),
    C2D_RGBA(65,145,245,255),
    C2D_RGBA(175,100,230,255),
    C2D_RGBA(45,205,205,255)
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

static int routeX[MOVES];
static int routeY[MOVES];
static int routeDirection[MOVES];

static bool visited[BOARD][BOARD];
static bool routeUsed[CROSSES][DIRECTIONS];

static int routeStartX, routeStartY;
static unsigned int searchNodes;

static int playerX, playerY;
static int moveCount, mistakes;
static int currentLevel, selectedLevel;
static int bestLevel = 1;

static bool completed = false;
static bool inMenu = true;
static int menuPage = MENU_MAIN;
static int selectedMenu = 0;

static uint32_t rngState = 1;

static const float crossX[3] = {53.0f,160.0f,267.0f};
static const float crossY = 119.0f;
static const float buttonSize = 25.0f;
static const float buttonOffset = 31.0f;


/* RANDOM */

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


/* DRAWING */

static void rect(float x, float y, float w, float h, u32 color)
{
    C2D_DrawRectSolid(x,y,0.5f,w,h,color);
}

static void textAt(const char *value,
                   float x, float y,
                   float scale, u32 color,
                   bool centered)
{
    C2D_Text text;

    const char *result =
        C2D_TextParse(&text,textBuffer,value);

    /* NULL betekent fout; niet-einde betekent buffer vol. */
    if (result == NULL || *result != '\0')
        return;

    C2D_TextOptimize(&text);

    u32 flags = C2D_WithColor;

    if (centered)
        flags |= C2D_AlignCenter;

    C2D_DrawText(
        &text,flags,
        x,y,0.0f,
        scale,scale,color
    );
}

static void panel(float x,float y,float w,float h)
{
    rect(x+3,y+5,w,h,C2D_RGBA(5,15,35,100));
    rect(x,y,w,h,C2D_RGBA(25,45,80,255));
    rect(x+2,y+2,w-4,h-4,C2D_RGBA(48,75,115,255));
}

static void drawBlock(float x,float y,float size,u32 color)
{
    rect(x+4,y+5,size,size,C2D_RGBA(5,10,25,100));
    rect(x,y+3,size,size,C2D_RGBA(20,25,45,255));
    rect(x,y,size,size,color);
    rect(x+3,y+3,size-6,4,C2D_RGBA(255,255,255,75));
    rect(x+3,y+size-5,size-6,2,C2D_RGBA(0,0,0,65));
}

static void drawCoin(float x,float y)
{
    C2D_DrawCircleSolid(
        x+2,y+3,0.2f,8,
        C2D_RGBA(135,85,10,255)
    );

    C2D_DrawCircleSolid(
        x,y,0.1f,8,
        C2D_RGBA(255,210,40,255)
    );

    rect(x-1,y-5,2,10,C2D_RGBA(255,245,140,255));
}


/* RANDOM ROUTE */

static bool buildRandomRoute(int step,int x,int y)
{
    if (++searchNodes > 50000)
        return false;

    if (step >= MOVES)
        return false;

    int cross = step % CROSSES;
    int directions[4] = {UP,RIGHT,DOWN,LEFT};

    for (int i=3;i>0;i--)
    {
        int j=randomRange(i+1);
        int temp=directions[i];
        directions[i]=directions[j];
        directions[j]=temp;
    }

    for (int i=0;i<4;i++)
    {
        int direction=directions[i];

        if (routeUsed[cross][direction])
            continue;

        int nx=x+dx[direction];
        int ny=y+dy[direction];

        if (nx<0 || nx>=BOARD || ny<0 || ny>=BOARD)
            continue;

        if (step==MOVES-1)
        {
            if (nx!=routeStartX || ny!=routeStartY)
                continue;

            routeX[step]=nx;
            routeY[step]=ny;
            routeDirection[step]=direction;
            routeUsed[cross][direction]=true;
            return true;
        }

        if (visited[ny][nx])
            continue;

        visited[ny][nx]=true;
        routeUsed[cross][direction]=true;

        routeX[step]=nx;
        routeY[step]=ny;
        routeDirection[step]=direction;

        if (buildRandomRoute(step+1,nx,ny))
            return true;

        visited[ny][nx]=false;
        routeUsed[cross][direction]=false;
    }

    return false;
}

static bool generateRandomRoute(void)
{
    for (int attempt=0;attempt<100;attempt++)
    {
        memset(visited,0,sizeof(visited));
        memset(routeUsed,0,sizeof(routeUsed));

        routeStartX=randomRange(BOARD);
        routeStartY=randomRange(BOARD);

        visited[routeStartY][routeStartX]=true;
        searchNodes=0;

        if (buildRandomRoute(0,routeStartX,routeStartY))
            return true;
    }

    return false;
}


/* LEVEL GENERATION */

static void generateLevel(void)
{
    memset(removed,0,sizeof(removed));
    memset(buttonUsed,0,sizeof(buttonUsed));

    rngState=0xA341316Cu ^
        ((uint32_t)currentLevel*7919u);

    if (!rngState)
        rngState=1;

    for (int y=0;y<BOARD;y++)
        for (int x=0;x<BOARD;x++)
            boardColors[y][x]=randomRange(COLORS);

    if (!generateRandomRoute())
    {
        const int fx[MOVES]={
            2,3,4,4,4,4,3,2,1,1,1,1
        };

        const int fy[MOVES]={
            1,1,1,2,3,4,4,4,4,3,2,1
        };

        const int fd[MOVES]={
            RIGHT,RIGHT,RIGHT,
            DOWN,DOWN,DOWN,
            LEFT,LEFT,LEFT,
            UP,UP,UP
        };

        routeStartX=1;
        routeStartY=1;

        for (int i=0;i<MOVES;i++)
        {
            routeX[i]=fx[i];
            routeY[i]=fy[i];
            routeDirection[i]=fd[i];
        }
    }

    playerX=routeStartX;
    playerY=routeStartY;

    for (int i=0;i<MOVES;i++)
    {
        int cross=i%CROSSES;
        int direction=routeDirection[i];

        routeTokens[i]=cross*DIRECTIONS+direction;

        buttonColors[cross][direction]=
            boardColors[routeY[i]][routeX[i]];
    }

    moveCount=0;
    mistakes=0;
    completed=false;
}


/* MOVEMENT */

static void makeMove(int cross,int direction)
{
    if (inMenu || completed)
        return;

    if (cross<0 || cross>=CROSSES)
        return;

    if (direction<0 || direction>=DIRECTIONS)
        return;

    if (buttonUsed[cross][direction])
        return;

    int token=cross*DIRECTIONS+direction;

    if (moveCount>=MOVES ||
        routeTokens[moveCount]!=token)
    {
        mistakes++;
        return;
    }

    int nx=playerX+dx[direction];
    int ny=playerY+dy[direction];

    if (nx<0 || nx>=BOARD || ny<0 || ny>=BOARD)
    {
        mistakes++;
        return;
    }

    if (boardColors[ny][nx]!=buttonColors[cross][direction])
    {
        mistakes++;
        return;
    }

    buttonUsed[cross][direction]=true;
    removed[playerY][playerX]=true;

    playerX=nx;
    playerY=ny;

    moveCount++;

    if (moveCount>=MOVES)
    {
        completed=true;
        removed[playerY][playerX]=false;
    }
}


/* TOP GAME SCREEN */

static void drawTopScreen(void)
{
    rect(0,0,400,240,C2D_RGBA(22,35,65,255));

    textAt("COLOR CROSS",200,8,0.72f,
           C2D_RGBA(255,225,75,255),true);

    char info[64];

    snprintf(info,sizeof(info),
             "LEVEL %03d / %03d",
             currentLevel,LEVELS);

    textAt(info,200,35,0.45f,
           C2D_RGBA(205,225,255,255),true);

    panel(64,61,272,157);

    const float tile=27.0f;
    const float gap=7.0f;
    const float startX=97.0f;
    const float startY=74.0f;

    for (int y=0;y<BOARD;y++)
    {
        for (int x=0;x<BOARD;x++)
        {
            float px=startX+x*(tile+gap);
            float py=startY+y*(tile+gap);

            if (removed[y][x])
            {
                rect(px,py,tile,tile,
                     C2D_RGBA(15,25,45,255));
                continue;
            }

            drawBlock(
                px,py,tile,
                palette[boardColors[y][x]]
            );

            if (x==playerX && y==playerY)
            {
                C2D_DrawCircleSolid(
                    px+13.5f,py+13.5f,
                    0.1f,9,
                    C2D_RGBA(255,255,255,255)
                );

                C2D_DrawCircleSolid(
                    px+13.5f,py+13.5f,
                    0.2f,4,
                    C2D_RGBA(35,45,70,255)
                );
            }
        }
    }

    snprintf(info,sizeof(info),
             "STAPPEN %02d / %02d",
             moveCount,MOVES);

    textAt(info,200,224,0.40f,
           C2D_RGBA(220,230,250,255),true);

    if (completed)
    {
        panel(108,91,184,60);

        textAt("LEVEL VOLTOOID!",200,101,0.58f,
               C2D_RGBA(255,225,75,255),true);

        textAt("DRUK OP A",200,128,0.42f,
               C2D_RGBA(255,255,255,255),true);
    }
}


/* BOTTOM GAME SCREEN */

static void drawDirectionButton(
    float cx,float cy,int cross,int direction)
{
    if (buttonUsed[cross][direction])
        return;

    float x=cx-buttonSize/2;
    float y=cy-buttonSize/2;

    u32 color=palette[buttonColors[cross][direction]];

    rect(x+2,y+4,buttonSize,buttonSize,
         C2D_RGBA(0,0,0,100));

    rect(x,y+2,buttonSize,buttonSize,
         C2D_RGBA(15,22,40,255));

    rect(x,y,buttonSize,buttonSize,color);

    rect(x+3,y+3,buttonSize-6,3,
         C2D_RGBA(255,255,255,85));

    textAt(arrows[direction],
           cx,cy-9,0.48f,
           C2D_RGBA(255,255,255,255),true);
}

static void drawCross(int cross)
{
    float cx=crossX[cross];
    float cy=crossY;

    panel(cx-43,48,86,145);

    char label[8];
    snprintf(label,sizeof(label),"%c",'A'+cross);

    textAt(label,cx,53,0.45f,
           C2D_RGBA(255,225,100,255),true);

    C2D_DrawCircleSolid(
        cx,cy,0.4f,11,
        C2D_RGBA(75,90,120,255)
    );

    C2D_DrawCircleSolid(
        cx,cy,0.3f,5,
        C2D_RGBA(180,195,220,255)
    );

    drawDirectionButton(cx,cy-buttonOffset,cross,UP);
    drawDirectionButton(cx+buttonOffset,cy,cross,RIGHT);
    drawDirectionButton(cx,cy+buttonOffset,cross,DOWN);
    drawDirectionButton(cx-buttonOffset,cy,cross,LEFT);
}

static void drawBottomScreen(void)
{
    rect(0,0,320,240,C2D_RGBA(17,26,48,255));

    textAt("KIES EEN KLEURKNOP",160,10,0.50f,
           C2D_RGBA(255,255,255,255),true);

    drawCross(0);
    drawCross(1);
    drawCross(2);

    if (completed)
    {
        textAt("KLAAR! DRUK OP A",160,207,0.42f,
               C2D_RGBA(255,225,75,255),true);
    }
    else
    {
        textAt("TIK OP DE PASSENDE RICHTING",
               160,207,0.34f,
               C2D_RGBA(190,210,240,255),true);
    }

    char stats[48];
    snprintf(stats,sizeof(stats),"FOUTEN: %d",mistakes);

    textAt(stats,160,225,0.34f,
           C2D_RGBA(145,165,200,255),true);
}


/* MENU BACKGROUND */

static void drawMenuBackground(void)
{
    rect(0,0,400,240,C2D_RGBA(90,190,250,255));

    C2D_DrawCircleSolid(65,48,0.1f,19,
        C2D_RGBA(255,255,255,230));

    C2D_DrawCircleSolid(86,45,0.1f,23,
        C2D_RGBA(255,255,255,230));

    C2D_DrawCircleSolid(108,49,0.1f,18,
        C2D_RGBA(255,255,255,230));

    C2D_DrawCircleSolid(300,75,0.1f,18,
        C2D_RGBA(255,255,255,230));

    C2D_DrawCircleSolid(322,70,0.1f,23,
        C2D_RGBA(255,255,255,230));

    C2D_DrawCircleSolid(344,75,0.1f,18,
        C2D_RGBA(255,255,255,230));

    C2D_DrawCircleSolid(75,235,0.1f,95,
        C2D_RGBA(65,185,85,255));

    C2D_DrawCircleSolid(210,250,0.1f,125,
        C2D_RGBA(45,165,75,255));

    C2D_DrawCircleSolid(365,240,0.1f,100,
        C2D_RGBA(75,195,90,255));

    drawCoin(32,132);
    drawCoin(365,116);
}


/* MENU BUTTONS */

static void menuButton(float x,float y,float w,
                       const char *label,u32 color,
                       bool selected)
{
    if (selected)
    {
        rect(x-5,y-4,w+10,42,
             C2D_RGBA(255,225,40,255));
    }

    rect(x+3,y+5,w,34,C2D_RGBA(15,35,65,150));
    rect(x,y,w,34,C2D_RGBA(255,255,255,255));
    rect(x+2,y+2,w-4,30,color);

    textAt(label,x+w/2,y+8,0.46f,
           C2D_RGBA(255,255,255,255),true);
}

static void drawMenuCursor(float x,float y)
{
    rect(x,y,7,26,C2D_RGBA(255,220,40,255));
    rect(x+7,y+5,7,16,C2D_RGBA(255,220,40,255));
    rect(x+14,y+9,7,8,C2D_RGBA(255,220,40,255));
}


/* MENU ACTION */

static void chooseMenuItem(int item)
{
    selectedMenu=item;

    if (item==0)
    {
        currentLevel=selectedLevel;
        inMenu=false;
        generateLevel();
    }
    else if (item==1)
    {
        menuPage=MENU_LEVELS;
    }
    else if (item==2)
    {
        menuPage=MENU_HELP;
    }
    else if (item==3)
    {
        menuPage=MENU_RECORDS;
    }
}


/* TOP MENU */

static void drawMenu(void)
{
    drawMenuBackground();

    panel(70,17,260,65);

    textAt("COLOR CROSS",200,29,0.95f,
           C2D_RGBA(255,220,55,255),true);

    textAt("THE COLOR PUZZLE ADVENTURE",
           200,60,0.35f,
           C2D_RGBA(255,255,255,255),true);

    if (menuPage==MENU_MAIN)
    {
        menuButton(105,99,190,"START GAME",
                   C2D_RGBA(45,175,85,255),selectedMenu==0);

        menuButton(105,140,190,"LEVEL SELECT",
                   C2D_RGBA(50,125,225,255),selectedMenu==1);

        menuButton(105,181,190,"HOW TO PLAY",
                   C2D_RGBA(225,135,35,255),selectedMenu==2);

        textAt("300 LEVELS",200,224,0.36f,
               C2D_RGBA(255,255,255,255),true);
    }
    else if (menuPage==MENU_LEVELS)
    {
        textAt("KIES JE LEVEL",200,100,0.65f,
               C2D_RGBA(255,255,255,255),true);

        char levelText[32];
        snprintf(levelText,sizeof(levelText),
                 "LEVEL %03d",selectedLevel);

        menuButton(130,132,140,levelText,
                   C2D_RGBA(45,125,225,255),true);

        textAt("<       -       >",200,181,0.48f,
               C2D_RGBA(255,255,255,255),true);

        textAt("A = SPELEN     B = TERUG",
               200,218,0.36f,
               C2D_RGBA(255,255,255,255),true);
    }
    else if (menuPage==MENU_HELP)
    {
        textAt("HOE SPEEL JE?",200,103,0.65f,
               C2D_RGBA(255,255,255,255),true);

        textAt("Kies een gekleurde richting.",
               200,132,0.40f,
               C2D_RGBA(255,255,255,255),true);

        textAt("De kleur moet passen bij het vakje.",
               200,153,0.36f,
               C2D_RGBA(255,255,255,255),true);

        textAt("Elke gebruikte knop verdwijnt.",
               200,174,0.36f,
               C2D_RGBA(255,255,255,255),true);

        textAt("B = TERUG",200,218,0.38f,
               C2D_RGBA(255,255,255,255),true);
    }
    else
    {
        char recordText[40];

        snprintf(recordText,sizeof(recordText),
                 "BESTE LEVEL: %03d",bestLevel);

        textAt("JOUW RECORDS",200,115,0.65f,
               C2D_RGBA(255,255,255,255),true);

        textAt(recordText,200,155,0.48f,
               C2D_RGBA(255,230,90,255),true);

        textAt("B = TERUG",200,218,0.38f,
               C2D_RGBA(255,255,255,255),true);
    }
}


/* BOTTOM MENU */

static void drawMenuBottom(void)
{
    rect(0,0,320,240,C2D_RGBA(35,90,155,255));

    if (menuPage==MENU_MAIN)
    {
        menuButton(55,24,210,"START GAME",
                   C2D_RGBA(45,175,85,255),selectedMenu==0);

        menuButton(55,69,210,"LEVEL SELECT",
                   C2D_RGBA(50,125,225,255),selectedMenu==1);

        menuButton(55,114,210,"HOW TO PLAY",
                   C2D_RGBA(225,135,35,255),selectedMenu==2);

        menuButton(55,159,210,"RECORDS",
                   C2D_RGBA(145,85,205,255),selectedMenu==3);

        drawMenuCursor(35,28+selectedMenu*45);

        textAt("KIES MET PIJLTJES OF TOUCH",
               160,215,0.34f,
               C2D_RGBA(255,255,255,255),true);
    }
    else if (menuPage==MENU_LEVELS)
    {
        textAt("LEVEL SELECT",160,65,0.60f,
               C2D_RGBA(255,220,65,255),true);

        char levelText[32];
        snprintf(levelText,sizeof(levelText),
                 "LEVEL %03d",selectedLevel);

        menuButton(75,100,170,levelText,
                   C2D_RGBA(45,125,225,255),true);

        textAt("< -1       +1 >",160,155,0.45f,
               C2D_RGBA(255,255,255,255),true);

        textAt("A = SPELEN   B = TERUG",
               160,205,0.36f,
               C2D_RGBA(255,255,255,255),true);
    }
    else
    {
        textAt("COLOR CROSS",160,85,0.65f,
               C2D_RGBA(255,220,65,255),true);

        textAt("Gebruik A om te kiezen",
               160,125,0.42f,
               C2D_RGBA(255,255,255,255),true);

        textAt("B = TERUG",160,205,0.40f,
               C2D_RGBA(255,255,255,255),true);
    }
}


/* TOUCH */

static void handleTouch(void)
{
    touchPosition touch;
    hidTouchRead(&touch);

    int tx=touch.px;
    int ty=touch.py;

    if (inMenu)
    {
        if (menuPage==MENU_MAIN)
        {
            if (tx>=55 && tx<=265)
            {
                if (ty>=24 && ty<=58)
                    chooseMenuItem(0);
                else if (ty>=69 && ty<=103)
                    chooseMenuItem(1);
                else if (ty>=114 && ty<=148)
                    chooseMenuItem(2);
                else if (ty>=159 && ty<=193)
                    chooseMenuItem(3);
            }
        }
        else if (menuPage==MENU_LEVELS)
        {
            if (ty>=100 && ty<=145)
            {
                if (tx<160 && selectedLevel>1)
                    selectedLevel--;
                else if (tx>=160 && selectedLevel<LEVELS)
                    selectedLevel++;
            }
            else if (ty>=180 && ty<=225)
            {
                if (tx<160 && selectedLevel>1)
                    selectedLevel--;
                else if (tx>=160 && selectedLevel<LEVELS)
                    selectedLevel++;
            }
        }

        return;
    }

    if (completed)
        return;

    for (int cross=0;cross<CROSSES;cross++)
    {
        float cx=crossX[cross];
        float cy=crossY;

        if (tx>=cx-43 && tx<=cx+43 &&
            ty>=48 && ty<=193)
        {
            if (ty<cy-17)
                makeMove(cross,UP);
            else if (ty>cy+17)
                makeMove(cross,DOWN);
            else if (tx<cx-17)
                makeMove(cross,LEFT);
            else if (tx>cx+17)
                makeMove(cross,RIGHT);

            return;
        }
    }
}


/* MAIN */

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

    topTarget=C2D_CreateScreenTarget(GFX_TOP,GFX_LEFT);
    bottomTarget=C2D_CreateScreenTarget(GFX_BOTTOM,GFX_LEFT);

    textBuffer=C2D_TextBufNew(8192);

    if (!topTarget || !bottomTarget || !textBuffer)
    {
        if (textBuffer)
            C2D_TextBufDelete(textBuffer);

        C2D_Fini();
        C3D_Fini();
        gfxExit();
        return 1;
    }

    currentLevel=1;
    selectedLevel=1;
    selectedMenu=0;

    generateLevel();

    while (aptMainLoop())
    {
        hidScanInput();

        u32 pressedKeys=hidKeysDown();

        if (pressedKeys & KEY_START)
            break;

        if (inMenu)
        {
            if (pressedKeys & KEY_B)
            {
                if (menuPage!=MENU_MAIN)
                    menuPage=MENU_MAIN;
            }

            if (menuPage==MENU_MAIN)
            {
                if (pressedKeys & KEY_DOWN)
                {
                    selectedMenu++;
                    if (selectedMenu>3)
                        selectedMenu=0;
                }

                if (pressedKeys & KEY_UP)
                {
                    selectedMenu--;
                    if (selectedMenu<0)
                        selectedMenu=3;
                }

                if (pressedKeys & KEY_A)
                    chooseMenuItem(selectedMenu);
            }
            else if (menuPage==MENU_LEVELS)
            {
                if (pressedKeys & KEY_LEFT)
                {
                    if (selectedLevel>1)
                        selectedLevel--;
                }

                if (pressedKeys & KEY_RIGHT)
                {
                    if (selectedLevel<LEVELS)
                        selectedLevel++;
                }

                if (pressedKeys & KEY_A)
                {
                    currentLevel=selectedLevel;
                    inMenu=false;
                    generateLevel();
                }
            }
            else
            {
                if (pressedKeys & KEY_A)
                    menuPage=MENU_MAIN;
            }
        }
        else
        {
            if (pressedKeys & KEY_B)
            {
                inMenu=true;
                menuPage=MENU_MAIN;
            }

            if (completed && (pressedKeys & KEY_A))
            {
                if (currentLevel>bestLevel)
                    bestLevel=currentLevel;

                if (currentLevel<LEVELS)
                    currentLevel++;
                else
                    currentLevel=1;

                selectedLevel=currentLevel;
                generateLevel();
            }
        }

        if (pressedKeys & KEY_TOUCH)
            handleTouch();

        C3D_FrameBegin(C3D_FRAME_SYNCDRAW);

        /* Eén buffer per frame, voor beide schermen. */
        C2D_TextBufClear(textBuffer);

        /* TOP SCREEN */
        C2D_TargetClear(
            topTarget,
            C2D_RGBA(19,28,52,255)
        );

        C2D_SceneBegin(topTarget);

        if (inMenu)
            drawMenu();
        else
            drawTopScreen();

        /*
         * Flush vóór wisselen van render target:
         * tekst en tekenopdrachten van het bovenste
         * scherm worden eerst afgehandeld.
         */
        C2D_Flush();

        /* BOTTOM SCREEN */
        C2D_TargetClear(
            bottomTarget,
            C2D_RGBA(17,26,48,255)
        );

        C2D_SceneBegin(bottomTarget);

        if (inMenu)
            drawMenuBottom();
        else
            drawBottomScreen();

        C3D_FrameEnd(0);
        gspWaitForVBlank();
    }

    C2D_TextBufDelete(textBuffer);

    C2D_Fini();
    C3D_Fini();
    gfxExit();

    return 0;
}

