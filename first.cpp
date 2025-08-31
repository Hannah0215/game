#include <graphics.h>
#include <conio.h>
#include <windows.h>
#include <ctime>
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <cmath>
#pragma comment(lib, "winmm.lib")   // 链接多媒体库
using namespace std;

// 物理参数常量&游戏参数常量
const float MIN_VELOCITY_THRESHOLD = 0.05f, GRAVITY = 0.5f, FRICTION = 0.98f;
const float ELASTICITY = 0.3f, ROLLING_FRICTION = 0.95f, STABLE_THRESHOLD = 0.1f;
const float STABLE_TIME = 200, FAIL_TIME_THRESHOLD = 1000;
const int WIDTH = 500, HEIGHT = 500, WIN_RADIUS = 100, GAME_OVER_LINE = HEIGHT / 5; // 宽度改为500
const int BALL_SIZES[] = { 10,20,30,40,50,60,70,80,90,100 }, BALL_TYPE_COUNT = 4, LAUNCHER_Y = 50;
const int START_BOX_WIDTH = 192, START_BOX_HEIGHT = 108, END_BOX_WIDTH = 240, END_BOX_HEIGHT = 135;
const wstring MUSIC_FILE = L"sound\\bgm.mp3";

// 球体类定义
class Ball {
public:
    float x, y;             // 球心坐标
    float velX, velY;       // 速度分量
    float angularVel;       // 角速度
    float mass;             // 质量
    int radius;             // 半径
    bool isActive;          // 是否激活状态
    bool isStable;          // 是否稳定状态
    bool isOnGround;        // 是否在地面上
    bool isOnOtherBall;     // 是否在其他球上
    clock_t stableTime;     // 稳定计时器
    clock_t touchLineTime;  // 触线计时器
    int imageIndex;         // 图像索引

    // 构造函数
    Ball(float x = 0, float y = 0, int radius = 10)
        : x(x), y(y), velX(0), velY(0), angularVel(0),
        mass(radius), radius(radius), isActive(true),
        isStable(false), isOnGround(false), isOnOtherBall(false),
        stableTime(0), touchLineTime(0),
        imageIndex(0) {
    }
};

// 游戏主类
class BallGame {
private:
    // 图像资源
    IMAGE ballOriginals[10], ballMasks[10], winBallSmallOriginal, winBallSmallMask;
    IMAGE backgroundImg, scaledBackground, startBackgroundImg, scaledStartBackground;
    IMAGE winBackgroundImg, scaledWinBackground, loseBackgroundImg, scaledLoseBackground;
    IMAGE ballSmallOriginals[10], ballSmallMasks[10]; // 小球合成顺序贴图

    // 游戏状态
    vector<Ball> balls;     // 所有球体
    Ball nextBall;          // 下一个待发射的球
    int launcherX;          // 发射器X坐标
    bool gameOver;          // 游戏结束标志
    bool gameWon;           // 游戏胜利标志
    bool gameStarted;       // 游戏已开始标志
    bool spacePressed;      // 空格键按下状态
    bool showRestartOption; // 显示重新开始选项
    clock_t startTime;      // 游戏开始时间
    clock_t endTime;        // 游戏结束时间
    bool imagesLoaded;      // 图像已加载标志
    bool musicPlaying;      // 音乐播放中标志

public:
    // 构造函数
    BallGame() : launcherX(400 / 2), gameOver(false), gameWon(false),
        gameStarted(false), spacePressed(false), showRestartOption(false),
        imagesLoaded(false), musicPlaying(false) {
        srand((unsigned)time(NULL));

        LoadBallImages();
        ResetGame();
    }

    // 初始化/重置游戏
    void ResetGame() {
        balls.clear();
        launcherX = 400 / 2; // 游戏区宽度为400
        gameOver = gameWon = gameStarted = spacePressed = showRestartOption = false;

        // 初始化下一个球
        nextBall.radius = BALL_SIZES[rand() % BALL_TYPE_COUNT];
        nextBall.isActive = false;
        nextBall.isStable = true;
        nextBall.x = launcherX;
        nextBall.y = LAUNCHER_Y - 30;
        nextBall.isOnGround = nextBall.isOnOtherBall = false;
        nextBall.imageIndex = GetImageIndex(nextBall.radius);
    }

    // 加载图像资源
    void LoadImage(IMAGE* img, const wstring& path, int w, int h) {
        if (_waccess(path.c_str(), 0) != -1) {
            loadimage(img, path.c_str());
            img->Resize(w, h);
        }
        else {
            // 如果文件不存在，创建空白图像
            SetWorkingImage(img);
            setbkcolor(WHITE);
            cleardevice();
            SetWorkingImage();
        }
    }

    // 加载所有球体图像
    void LoadBallImages() {
        if (imagesLoaded) return;

        wstring backgroundPath = L"image\\background.jpg";

        // 加载背景图像
        if (_waccess(backgroundPath.c_str(), 0) != -1) {
            loadimage(&backgroundImg, backgroundPath.c_str());
            float scale = max((float)WIDTH / backgroundImg.getwidth(),
                (float)HEIGHT / backgroundImg.getheight());
            scaledBackground.Resize(backgroundImg.getwidth() * scale,
                backgroundImg.getheight() * scale);
            SetStretchBltMode(GetImageHDC(&scaledBackground), HALFTONE);
            StretchBlt(GetImageHDC(&scaledBackground), 0, 0,
                scaledBackground.getwidth(), scaledBackground.getheight(),
                GetImageHDC(&backgroundImg), 0, 0,
                backgroundImg.getwidth(), backgroundImg.getheight(), SRCCOPY);
        }
        else {
            // 创建默认背景
            scaledBackground.Resize(WIDTH, HEIGHT);
            SetWorkingImage(&scaledBackground);
            cleardevice();
            SetWorkingImage();
        }

        // 加载其他背景图像
        wstring bgPaths[] = {
            L"image\\background_1.jpg",
            L"image\\background_2.jpg",
            L"image\\background_3.jpg"
        };
        IMAGE* bgImgs[] = { &scaledStartBackground, &scaledWinBackground, &scaledLoseBackground };
        const int sizes[][2] = { {START_BOX_WIDTH,START_BOX_HEIGHT},
                                {END_BOX_WIDTH,END_BOX_HEIGHT},
                                {END_BOX_WIDTH,END_BOX_HEIGHT} };
        COLORREF colors[] = { RGB(139,69,19), RGB(220,255,220), RGB(255,220,220) };

        for (int i = 0; i < 3; i++) {
            if (_waccess(bgPaths[i].c_str(), 0) != -1) {
                loadimage(&startBackgroundImg, bgPaths[i].c_str());
                bgImgs[i]->Resize(sizes[i][0], sizes[i][1]);
                SetStretchBltMode(GetImageHDC(bgImgs[i]), HALFTONE);
                StretchBlt(GetImageHDC(bgImgs[i]), 0, 0, sizes[i][0], sizes[i][1],
                    GetImageHDC(&startBackgroundImg), 0, 0,
                    startBackgroundImg.getwidth(), startBackgroundImg.getheight(), SRCCOPY);
            }
            else {
                // 创建默认背景
                bgImgs[i]->Resize(sizes[i][0], sizes[i][1]);
                SetWorkingImage(bgImgs[i]);
                setbkcolor(colors[i]);
                cleardevice();
                SetWorkingImage();
            }
        }

        // 加载球体图像
        for (int i = 0; i < 10; i++) {
            wstring originalPath = L"image\\ball_original_" + to_wstring(i + 1) + L".png";
            wstring maskPath = L"image\\ball_mask_" + to_wstring(i + 1) + L".jpg";
            int targetSize = 2 * BALL_SIZES[i];

            if (_waccess(originalPath.c_str(), 0) == -1 || _waccess(maskPath.c_str(), 0) == -1) {
                wchar_t msg[256];
                swprintf_s(msg, 256, L"图片文件不存在: %s 或 %s\n请确保image文件夹与可执行文件在同一目录下",
                    originalPath.c_str(), maskPath.c_str());
                MessageBox(NULL, msg, L"错误", MB_ICONERROR);
                exit(1);
            }

            // 加载并缩放图像
            IMAGE srcOriginal, srcMask;
            loadimage(&srcOriginal, originalPath.c_str());
            loadimage(&srcMask, maskPath.c_str());
            ballOriginals[i].Resize(targetSize, targetSize);
            ballMasks[i].Resize(targetSize, targetSize);
            SetStretchBltMode(GetImageHDC(&ballOriginals[i]), HALFTONE);
            SetStretchBltMode(GetImageHDC(&ballMasks[i]), HALFTONE);
            StretchBlt(GetImageHDC(&ballOriginals[i]), 0, 0, targetSize, targetSize,
                GetImageHDC(&srcOriginal), 0, 0,
                srcOriginal.getwidth(), srcOriginal.getheight(), SRCCOPY);
            StretchBlt(GetImageHDC(&ballMasks[i]), 0, 0, targetSize, targetSize,
                GetImageHDC(&srcMask), 0, 0,
                srcMask.getwidth(), srcMask.getheight(), SRCCOPY);

            // 创建小球合成顺序贴图 (半径20)
            int smallSize = 40; // 40x40图像
            ballSmallOriginals[i].Resize(smallSize, smallSize);
            ballSmallMasks[i].Resize(smallSize, smallSize);
            SetStretchBltMode(GetImageHDC(&ballSmallOriginals[i]), HALFTONE);
            SetStretchBltMode(GetImageHDC(&ballSmallMasks[i]), HALFTONE);
            StretchBlt(GetImageHDC(&ballSmallOriginals[i]), 0, 0, smallSize, smallSize,
                GetImageHDC(&srcOriginal), 0, 0,
                srcOriginal.getwidth(), srcOriginal.getheight(), SRCCOPY);
            StretchBlt(GetImageHDC(&ballSmallMasks[i]), 0, 0, smallSize, smallSize,
                GetImageHDC(&srcMask), 0, 0,
                srcMask.getwidth(), srcMask.getheight(), SRCCOPY);
        }

        // 创建胜利球的小图标
        int smallSize = 30;
        winBallSmallOriginal.Resize(smallSize, smallSize);
        winBallSmallMask.Resize(smallSize, smallSize);
        IMAGE& winBallOriginal = ballOriginals[9];
        IMAGE& winBallMask = ballMasks[9];
        SetStretchBltMode(GetImageHDC(&winBallSmallOriginal), HALFTONE);
        SetStretchBltMode(GetImageHDC(&winBallSmallMask), HALFTONE);
        StretchBlt(GetImageHDC(&winBallSmallOriginal), 0, 0, smallSize, smallSize,
            GetImageHDC(&winBallOriginal), 0, 0,
            winBallOriginal.getwidth(), winBallOriginal.getheight(), SRCCOPY);
        StretchBlt(GetImageHDC(&winBallSmallMask), 0, 0, smallSize, smallSize,
            GetImageHDC(&winBallMask), 0, 0,
            winBallMask.getwidth(), winBallMask.getheight(), SRCCOPY);

        imagesLoaded = true;
    }

    // 根据半径获取图像索引
    int GetImageIndex(int r) {
        for (int i = 0; i < 9; i++)
            if (r <= BALL_SIZES[i])
                return i;
        return 8;
    }

    // 获取游戏时间字符串
    wstring GetGameTimeString() const {
        if (!gameStarted) return L"";

        clock_t currentTime = gameOver ? endTime : clock();
        double seconds = (double)(currentTime - startTime) / CLOCKS_PER_SEC;
        wstringstream wss;
        wss << L"用时: " << (int)seconds / 60 << L"分 "
            << fixed << setprecision(1) << fmod(seconds, 60) << L"秒";
        return wss.str();
    }

    // 发射新球
    void LaunchBall() {
        if (!gameStarted) {
            gameStarted = true;
            startTime = clock();
        }

        // 创建新球并添加到球列表
        Ball newBall(launcherX, LAUNCHER_Y, nextBall.radius);
        newBall.velY = 3.0f;
        newBall.imageIndex = nextBall.imageIndex;
        newBall.x = max(newBall.radius, min(400 - newBall.radius, newBall.x));
        balls.push_back(newBall);

        // 生成下一个球
        nextBall.radius = BALL_SIZES[rand() % BALL_TYPE_COUNT];
        nextBall.mass = (float)nextBall.radius;
        nextBall.imageIndex = GetImageIndex(nextBall.radius);
    }

    // 检查两个球是否碰撞
    bool CheckCollision(const Ball& a, const Ball& b) const {
        if (!a.isActive || !b.isActive) return false;
        float dx = a.x - b.x, dy = a.y - b.y;
        return dx * dx + dy * dy < (a.radius + b.radius) * (a.radius + b.radius);
    }

    // 解决碰撞物理效果
    void ResolveCollision(Ball& a, Ball& b) {
        float dx = b.x - a.x, dy = b.y - a.y;
        float distanceSq = dx * dx + dy * dy;
        if (distanceSq == 0) return;

        float distance = sqrtf(distanceSq);
        float penetration = (a.radius + b.radius) - distance;
        if (penetration <= 0) return;

        float nx = dx / distance, ny = dy / distance;
        float totalMass = a.mass + b.mass;

        // 位置修正
        a.x -= penetration * (b.mass / totalMass) * nx * 1.01f;
        a.y -= penetration * (b.mass / totalMass) * ny * 1.01f;
        b.x += penetration * (a.mass / totalMass) * nx * 1.01f;
        b.y += penetration * (a.mass / totalMass) * ny * 1.01f;

        // 边界约束
        a.x = max(a.radius, min(400 - a.radius, a.x));
        a.y = max(a.radius, min(HEIGHT - a.radius, a.y));
        b.x = max(b.radius, min(400 - b.radius, b.x));
        b.y = max(b.radius, min(HEIGHT - b.radius, b.y));

        // 速度计算
        float velocityAlongNormal = (b.velX - a.velX) * nx + (b.velY - a.velY) * ny;
        if (velocityAlongNormal > 0) return;

        // 碰撞冲量
        float impulse = -(1.0f + ELASTICITY) * velocityAlongNormal / (1.0f / a.mass + 1.0f / b.mass);
        a.velX -= impulse * nx / a.mass;
        a.velY -= impulse * ny / a.mass;
        b.velX += impulse * nx / b.mass;
        b.velY += impulse * ny / b.mass;
    }

    // 检查球体支撑状态
    void CheckBallSupport() {
        for (auto& ball : balls) {
            if (!ball.isActive) continue;

            ball.isOnGround = false;
            ball.isOnOtherBall = false;

            // 检查是否在地面上
            if (ball.y + ball.radius >= HEIGHT - 1) {
                ball.isOnGround = true;
                continue;
            }

            // 检查是否在其他球上
            for (const auto& other : balls) {
                if (!other.isActive || &other == &ball || !other.isStable) continue;

                float dx = ball.x - other.x, dy = ball.y - other.y;
                float distance = sqrtf(dx * dx + dy * dy);

                if (distance < ball.radius + other.radius + 1.0f &&
                    ball.y < other.y &&
                    fabs(cosf(atan2f(dy, dx))) > 0.707f) {
                    ball.isOnOtherBall = true;
                    break;
                }
            }
        }
    }

    // 检查球体稳定性
    void CheckStableBalls() {
        for (auto& ball : balls) {
            if (!ball.isActive || ball.isStable) continue;

            // 速度低于阈值时停止运动
            if (fabs(ball.velX) < MIN_VELOCITY_THRESHOLD &&
                fabs(ball.velY) < MIN_VELOCITY_THRESHOLD) {
                ball.velX = ball.velY = ball.angularVel = 0;
            }

            // 检查是否达到稳定条件
            if (fabs(ball.velX) < STABLE_THRESHOLD &&
                fabs(ball.velY) < STABLE_THRESHOLD &&
                (ball.isOnGround || ball.isOnOtherBall)) {
                if (ball.stableTime == 0) {
                    ball.stableTime = clock();
                }
                else if (clock() - ball.stableTime > STABLE_TIME) {
                    ball.isStable = true;
                }
            }
            else {
                ball.stableTime = 0;
            }

            // 稳定球失去支撑时恢复运动
            if (ball.isStable && !ball.isOnGround && !ball.isOnOtherBall) {
                ball.isStable = false;
                ball.stableTime = 0;
                ball.velY = 0.5f;
            }
        }
    }

    // 更新所有球体状态
    void UpdateBalls() {
        if (gameOver || !gameStarted) return;

        CheckBallSupport();
        const int ITERATIONS = 4;

        // 多轮碰撞检测和解决
        for (int iter = 0; iter < ITERATIONS; iter++) {
            for (size_t i = 0; i < balls.size(); i++) {
                if (!balls[i].isActive) continue;

                for (size_t j = i + 1; j < balls.size(); j++) {
                    if (!balls[j].isActive) continue;

                    if (CheckCollision(balls[i], balls[j])) {
                        ResolveCollision(balls[i], balls[j]);
                    }
                }
            }

            // 边界约束
            for (auto& ball : balls) {
                if (ball.isActive) {
                    ball.x = max(ball.radius, min(400 - ball.radius, ball.x));
                    ball.y = max(ball.radius, min(HEIGHT - ball.radius, ball.y));
                }
            }
        }

        // 更新球体位置和速度
        for (auto& ball : balls) {
            if (!ball.isActive || ball.isStable) continue;

            // 应用重力
            ball.velY += GRAVITY;

            // 应用摩擦力
            ball.velX *= FRICTION;
            ball.velY *= FRICTION;
            ball.angularVel *= ROLLING_FRICTION;

            // 计算新位置
            float newX = ball.x + ball.velX;
            float newY = ball.y + ball.velY;

            // 边界约束
            newX = max(ball.radius, min(400 - ball.radius, newX));
            newY = max(ball.radius, min(HEIGHT - ball.radius, newY));

            // 边界反弹
            if (newX <= ball.radius || newX >= 400 - ball.radius) {
                ball.velX = -ball.velX * ELASTICITY;
            }
            if (newY >= HEIGHT - ball.radius) {
                ball.velY = -ball.velY * ELASTICITY;
                newY = HEIGHT - ball.radius;
                ball.isOnGround = true;
            }

            ball.x = newX;
            ball.y = newY;
        }

        CheckBallSupport();

        // 检查球体合并
        for (size_t i = 0; i < balls.size(); i++) {
            if (!balls[i].isActive) continue;

            for (size_t j = i + 1; j < balls.size(); j++) {
                if (!balls[j].isActive) continue;

                if (CheckCollision(balls[i], balls[j])) {
                    // 相同大小且未达到胜利条件的球合并
                    if (balls[i].radius == balls[j].radius && balls[i].radius < WIN_RADIUS) {
                        Ball newBall(
                            (balls[i].x + balls[j].x) / 2,
                            (balls[i].y + balls[j].y) / 2,
                            balls[i].radius + 10
                        );

                        newBall.velX = (balls[i].velX + balls[j].velX) / 2;
                        newBall.velY = (balls[i].velY + balls[j].velY) / 2;
                        newBall.imageIndex = GetImageIndex(balls[i].radius + 10);

                        balls[i].isActive = balls[j].isActive = false;
                        balls.push_back(newBall);

                        // 检查胜利条件
                        if (newBall.radius >= WIN_RADIUS) {
                            gameOver = gameWon = true;
                            endTime = clock();
                            showRestartOption = true;
                            return;
                        }
                        break;
                    }
                    else {
                        ResolveCollision(balls[i], balls[j]);
                    }
                }
            }
        }

        // 检查球体稳定性
        CheckStableBalls();

        // 检查失败条件（球体超过警戒线）
        clock_t currentTime = clock();
        bool anyBallOnLine = false;

        for (auto& ball : balls) {
            if (ball.isActive && ball.y - ball.radius <= GAME_OVER_LINE) {
                if (ball.touchLineTime == 0) {
                    ball.touchLineTime = currentTime;
                }
                else if (currentTime - ball.touchLineTime > FAIL_TIME_THRESHOLD) {
                    gameOver = true;
                    endTime = currentTime;
                    showRestartOption = true;
                    return;
                }
                anyBallOnLine = true;
            }
            else {
                ball.touchLineTime = 0;
            }
        }

        if (!anyBallOnLine) {
            for (auto& ball : balls)
                ball.touchLineTime = 0;
        }

        // 移除不活跃的球
        balls.erase(remove_if(balls.begin(), balls.end(),
            [](const Ball& b) { return !b.isActive; }),
            balls.end());
    }

    // 绘制球体（带透明效果）
    void DrawBallWithImages(int x, int y, int r, int idx) const {
        putimage(x - r, y - r, &ballMasks[idx], SRCAND);
        putimage(x - r, y - r, &ballOriginals[idx], SRCPAINT);

        // 胜利球添加高亮边框
        if (r == WIN_RADIUS) {
            setlinecolor(RGB(255, 255, 255));
            circle(x, y, r + 2);
        }
    }

    // 绘制结束界面
    void DrawEndBox(int x, int y) const {
        const IMAGE* endBackground = gameWon ? &scaledWinBackground : &scaledLoseBackground;
        putimage(x, y, endBackground);
        setlinecolor(gameWon ? RGB(0, 150, 0) : RGB(150, 0, 0));
        rectangle(x, y, x + END_BOX_WIDTH, y + END_BOX_HEIGHT);

        wstring winText = gameWon ? L"恭喜胜利!" : L"游戏失败";
        wstring resultText = GetGameTimeString();
        wstring restartText = L"按R键重新开始";
        wstring exitText = L"按ESC键退出";

        settextstyle(16, 0, _T("宋体"));
        setbkmode(TRANSPARENT);
        int lineHeight = textheight(winText.c_str());
        int textY = y + 20;

        settextcolor(gameWon ? RGB(0, 100, 0) : RGB(150, 0, 0));
        outtextxy(x + (END_BOX_WIDTH - textwidth(winText.c_str())) / 2, textY, winText.c_str());
        textY += lineHeight + 10;

        settextcolor(RGB(30, 30, 30));
        outtextxy(x + (END_BOX_WIDTH - textwidth(resultText.c_str())) / 2, textY, resultText.c_str());

        if (showRestartOption) {
            textY += lineHeight + 15;
            settextcolor(RGB(0, 0, 150));
            outtextxy(x + (END_BOX_WIDTH - textwidth(restartText.c_str())) / 2, textY, restartText.c_str());
            textY += lineHeight + 10;
            outtextxy(x + (END_BOX_WIDTH - textwidth(exitText.c_str())) / 2, textY, exitText.c_str());
        }
    }

    // 绘制小球合成顺序提示
    void DrawSynthesisHint() const {
        setlinecolor(GREEN);
        line(400, 0, 400, HEIGHT);

        // 绘制合成顺序的小球
        int startX = 430;
        int startY = 50;
        int spacing = 45;

        // 绘制10个小球 (从小到大)
        for (int i = 0; i < 10; i++) {
            int yPos = startY + i * spacing;
            putimage(startX - 20, yPos - 20, &ballSmallMasks[i], SRCAND);
            putimage(startX - 20, yPos - 20, &ballSmallOriginals[i], SRCPAINT);
        }

        // 在右侧绘制向下的箭头符号
        int arrowX = startX + 30; // 贴图右侧位置
        int arrowY = startY + (10 * spacing) / 2; // 竖直居中位置

        settextstyle(40, 0, _T("宋体"));
        settextcolor(WHITE);
        setbkmode(TRANSPARENT);
        outtextxy(arrowX, arrowY - 20, L"↓");
    }

    // 绘制整个游戏场景
    void DrawGame() const {
        cleardevice();

        // 绘制背景
        putimage(0, 0, &scaledBackground);

        // 绘制警戒线
        setlinestyle(PS_DASH, 1);
        setlinecolor(GREEN);
        line(0, GAME_OVER_LINE, 400, GAME_OVER_LINE); // 只覆盖游戏区

        // 绘制胜利条件提示
        settextstyle(14, 0, _T("宋体"));
        setbkmode(TRANSPARENT);
        settextcolor(WHITE);
        int textHeight = textheight(L"胜利条件: 合成");
        int imgHeight = winBallSmallOriginal.getheight();
        int imgWidth = winBallSmallOriginal.getwidth();
        int imgY = 15 + (textHeight - imgHeight) / 2;

        outtextxy(10, 15, L"胜利条件: 合成");
        int imgX = 10 + textwidth(L"胜利条件: 合成") + 5;
        putimage(imgX, imgY, &winBallSmallMask, SRCAND);
        putimage(imgX, imgY, &winBallSmallOriginal, SRCPAINT);

        // 绘制所有球体
        for (const auto& ball : balls) {
            if (ball.isActive) {
                DrawBallWithImages(ball.x, ball.y, ball.radius, ball.imageIndex);
            }
        }

        // 绘制发射器和下一个球
        setfillcolor(RGB(100, 100, 100));
        fillrectangle(launcherX - 30, LAUNCHER_Y - 5, launcherX + 30, LAUNCHER_Y + 5);
        DrawBallWithImages(launcherX, LAUNCHER_Y - 30, nextBall.radius, nextBall.imageIndex);

        // 显示游戏时间
        if (gameStarted) {
            wstring timeText = GetGameTimeString();
            outtextxy(400 - textwidth(timeText.c_str()) - 10, 10, timeText.c_str()); // 游戏区右上角
        }

        // 绘制开始界面
        if (!gameStarted) {
            const wchar_t* texts[] = {
                L"按空格键开始游戏",
                L"按左右键移动发射器",
                L"按空格发射小球"
            };
            const int textCount = sizeof(texts) / sizeof(texts[0]);

            settextcolor(WHITE);

            // 计算总高度
            int totalHeight = 0;
            for (int i = 0; i < textCount; i++) {
                totalHeight += textheight(texts[i]) + 15;
            }
            totalHeight -= 15;

            // 居中绘制文本
            int y = (HEIGHT - totalHeight) / 2;
            for (int i = 0; i < textCount; i++) {
                int textWidth = textwidth(texts[i]);
                int x = (400 - textWidth) / 2; // 在游戏区居中
                outtextxy(x, y, texts[i]);
                y += textheight(texts[i]) + 15;
            }
        }

        // 绘制结束界面
        else if (gameOver) {
            DrawEndBox(400 / 2 - END_BOX_WIDTH / 2,
                HEIGHT / 2 - END_BOX_HEIGHT / 2);
        }

        // 绘制合成顺序提示 (右侧区域)
        DrawSynthesisHint();
    }

    // 处理用户输入
    void ProcessInput() {
        // 左右方向键移动发射器 (限制在游戏区内)
        if (GetAsyncKeyState(VK_LEFT) & 0x8000) {
            launcherX = max(30, launcherX - 5);
        }
        if (GetAsyncKeyState(VK_RIGHT) & 0x8000) {
            launcherX = min(400 - 30, launcherX + 5);
        }

        // 空格键发射球（防连发）
        if (!gameOver && GetAsyncKeyState(VK_SPACE) & 0x8000 && !spacePressed) {
            LaunchBall();
            spacePressed = true;
        }
        else if (!(GetAsyncKeyState(VK_SPACE) & 0x8000)) {
            spacePressed = false;
        }
    }

    // 播放背景音乐
    void PlayBackgroundMusic() {
        wstring musicPath = MUSIC_FILE;

        if (_waccess(musicPath.c_str(), 0) != -1) {
            wstring cmd = L"open \"" + musicPath + L"\" type mpegvideo alias bgm";
            mciSendString(cmd.c_str(), NULL, 0, NULL);
            mciSendString(L"play bgm repeat", NULL, 0, NULL);
            musicPlaying = true;
        }
    }

    // 停止背景音乐
    void StopBackgroundMusic() {
        if (musicPlaying) {
            mciSendString(L"close bgm", NULL, 0, NULL);
            musicPlaying = false;
        }
    }

    // 游戏主循环
    void Run() {
        // 初始化图形窗口
        initgraph(WIDTH, HEIGHT, EW_SHOWCONSOLE | EW_DBLCLKS);
        HWND hWnd = GetHWnd();

        if (!hWnd) {
            MessageBox(NULL, _T("无法初始化图形窗口"), _T("错误"), MB_ICONERROR);
            return;
        }

        // 设置背景模式
        setbkcolor(WHITE);
        setbkmode(TRANSPARENT);

        // 开始批量绘制
        BeginBatchDraw();
        PlayBackgroundMusic();

        bool running = true;
        while (running) {
            // 处理键盘输入
            if (_kbhit()) {
                int key = _getch();
                if (key == 27) { // ESC键
                    running = false;
                }
                if (gameOver && (key == 'r' || key == 'R')) {
                    ResetGame();
                }
            }

            if (!IsWindow(hWnd)) break;

            ProcessInput();
            UpdateBalls();
            DrawGame();
            FlushBatchDraw();
            Sleep(10);
        }

        // 清理资源
        EndBatchDraw();
        StopBackgroundMusic();
        if (IsWindow(hWnd)) closegraph();
    }
};

int main() {
    BallGame game;
    game.Run();
    return 0;
}