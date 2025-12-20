#include <SFML/Graphics.hpp>
#include <vector>
#include <ctime>
#include <optional>
#include <cmath>
#include <string>
#include <iostream>
#include <algorithm>

const int TILE_SIZE = 40;
const int MAP_W = 30;
const int MAP_H = 20;
const int UI_HEIGHT = 60;

// 1. 状态枚举保持或细化
enum Tile { Wall, Floor, Exit, Treasure };
enum GameState { Menu, Playing, AskingNext, GameOver }; // GameOver 现在作为死亡选择菜单

struct Enemy {
    sf::Vector2f pos;
    sf::Clock moveTimer;
    float moveDelay = 0.3f;

    Enemy(sf::Vector2i gridPos) {
        pos = sf::Vector2f(gridPos.x * TILE_SIZE, gridPos.y * TILE_SIZE);
    }
};

class DungeonGame {
private:
    sf::RenderWindow window;
    Tile map[MAP_H][MAP_W];
    sf::Vector2f playerPos;
    std::vector<Enemy> enemies;
    int playerHP = 10;
    int level = 1;
    int collectedTreasures = 0;
    int currentLevelTarget = 1;
    GameState state = Menu;
    sf::Font font;
    bool fontLoaded = false;

    // 新增：复活次数限制相关变量
    int reviveCount = 0;
    const int MAX_REVIVES = 3;
    std::string reviveWarningMsg;  // 复活警告消息
    sf::Clock warningTimer;        // 警告消息显示计时器
    bool showWarning = false;      // 是否显示警告

    // ... (generateMap 和 digPath 逻辑保持不变)
    void digPath(sf::Vector2i start, sf::Vector2i end) {
        int x = start.x;
        while (x != end.x) { map[start.y][x] = Floor; x += (end.x > x) ? 1 : -1; }
        int y = start.y;
        while (y != end.y) { map[y][end.x] = Floor; y += (end.y > y) ? 1 : -1; }
    }

    void generateMap() {
        collectedTreasures = 0;
        currentLevelTarget = (level < 5) ? level : 5;
        for (int y = 0; y < MAP_H; y++)
            for (int x = 0; x < MAP_W; x++) map[y][x] = Wall;

        sf::Vector2i center(MAP_W / 2, MAP_H / 2);
        sf::Vector2i walker = center;
        for (int i = 0; i < 2000; i++) {
            map[walker.y][walker.x] = Floor;
            int dir = rand() % 4;
            if (dir == 0 && walker.y > 1) walker.y--;
            else if (dir == 1 && walker.y < MAP_H - 2) walker.y++;
            else if (dir == 2 && walker.x > 1) walker.x--;
            else if (dir == 3 && walker.x < MAP_W - 2) walker.x++;
        }

        sf::Vector2i exitPos(1, 1);
        digPath(center, exitPos);
        map[exitPos.y][exitPos.x] = Exit;

        std::vector<sf::Vector2i> treasureSpots;
        int attempts = 0;
        while (treasureSpots.size() < (size_t)currentLevelTarget && attempts < 1000) {
            attempts++;
            int rx = rand() % (MAP_W - 4) + 2;
            int ry = rand() % (MAP_H - 4) + 2;
            sf::Vector2i potentialPos(rx, ry);
            bool overlapping = false;
            if (potentialPos == exitPos || potentialPos == center) overlapping = true;
            for (auto& s : treasureSpots) if (s == potentialPos) overlapping = true;
            if (!overlapping) treasureSpots.push_back(potentialPos);
        }
        for (auto& spot : treasureSpots) digPath(center, spot);
        for (auto& spot : treasureSpots) map[spot.y][spot.x] = Treasure;

        playerPos = sf::Vector2f(center.x * TILE_SIZE, center.y * TILE_SIZE);
        enemies.clear();
        for (int i = 0; i < 4 + level; i++) {
            sf::Vector2i eg;
            do { eg = {rand() % MAP_W, rand() % MAP_H}; }
            while (map[eg.y][eg.x] != Floor || std::abs(eg.x - center.x) < 4);
            enemies.emplace_back(eg);
        }
    }

    // 显示警告消息
    void showReviveWarning(const std::string& message) {
        reviveWarningMsg = message;
        showWarning = true;
        warningTimer.restart();
    }

public:
    DungeonGame() : window(sf::VideoMode({(unsigned int)MAP_W * TILE_SIZE, (unsigned int)MAP_H * TILE_SIZE + UI_HEIGHT}), "Dungeon Master") {
        srand(static_cast<unsigned>(time(NULL)));
        window.setFramerateLimit(60);
        if (font.openFromFile("font.ttf") || font.openFromFile("C:/Windows/Fonts/simhei.ttf") || font.openFromFile("C:/Windows/Fonts/arial.ttf")) {
            fontLoaded = true;
        }
        generateMap();
    }

    void run() {
        while (window.isOpen()) {
            while (const std::optional event = window.pollEvent()) {
                if (event->is<sf::Event::Closed>()) window.close();
                if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {

                    // --- 菜单状态处理 ---
                    if (state == Menu && key->code == sf::Keyboard::Key::Enter) {
                        level = 1;
                        playerHP = 10;
                        reviveCount = 0; // 重置复活次数
                        showWarning = false;
                        generateMap();
                        state = Playing;
                    }

                    // --- 死亡菜单处理 (新增逻辑) ---
                    else if (state == GameOver) {
                        if (key->code == sf::Keyboard::Key::Num1) { // 1. 继续游戏 (复活)
                            // 检查复活次数限制
                            if (reviveCount < MAX_REVIVES) {
                                playerHP = 5; // 复活给一半血
                                reviveCount++;
                                showWarning = false;
                                state = Playing;
                            } else {
                                // 复活次数已用完，显示警告
                                showReviveWarning("No revives left! You have used all " + std::to_string(MAX_REVIVES) + " revives.");
                            }
                        }
                        else if (key->code == sf::Keyboard::Key::Num2) { // 2. 重新开始 (回1层)
                            level = 1;
                            playerHP = 10;
                            reviveCount = 0; // 重置复活次数
                            showWarning = false;
                            generateMap();
                            state = Playing;
                        }
                        else if (key->code == sf::Keyboard::Key::Num3) { // 3. 结束游戏
                            window.close();
                        }
                    }

                    else if (state == AskingNext) {
                        if (key->code == sf::Keyboard::Key::Y) {
                            level++;
                            playerHP = 10;
                            generateMap();
                            state = Playing;
                        }
                        else if (key->code == sf::Keyboard::Key::N) window.close();
                    }
                    else if (state == Playing) {
                        sf::Vector2f next = playerPos;
                        if (key->code == sf::Keyboard::Key::W) next.y -= TILE_SIZE;
                        if (key->code == sf::Keyboard::Key::S) next.y += TILE_SIZE;
                        if (key->code == sf::Keyboard::Key::A) next.x -= TILE_SIZE;
                        if (key->code == sf::Keyboard::Key::D) next.x += TILE_SIZE;
                        int gx = (int)(next.x + 10) / TILE_SIZE, gy = (int)(next.y + 10) / TILE_SIZE;
                        if (gx >= 0 && gx < MAP_W && gy >= 0 && gy < MAP_H && map[gy][gx] != Wall) playerPos = next;
                    }
                }
            }

            // --- 游戏逻辑更新 ---
            if (state == Playing) {
                for (auto& e : enemies) {
                    if (e.moveTimer.getElapsedTime().asSeconds() > e.moveDelay) {
                        int dir = rand() % 4;
                        sf::Vector2f np = e.pos;
                        if (dir == 0) np.y -= TILE_SIZE; else if (dir == 1) np.y += TILE_SIZE;
                        else if (dir == 2) np.x -= TILE_SIZE; else if (dir == 3) np.x += TILE_SIZE;
                        int ex = (int)np.x / TILE_SIZE, ey = (int)np.y / TILE_SIZE;
                        if (ex >= 0 && ex < MAP_W && ey >= 0 && ey < MAP_H && map[ey][ex] != Wall) e.pos = np;
                        e.moveTimer.restart();
                    }
                    if (std::sqrt(std::pow(playerPos.x - e.pos.x, 2) + std::pow(playerPos.y - e.pos.y, 2)) < 30.0f) {
                        playerHP--;
                        sf::Vector2i safe; do { safe = {rand() % MAP_W, rand() % MAP_H}; } while (map[safe.y][safe.x] != Floor);
                        e.pos = sf::Vector2f(safe.x * TILE_SIZE, safe.y * TILE_SIZE);
                    }
                }
                int px = (int)(playerPos.x + 20) / TILE_SIZE, py = (int)(playerPos.y + 20) / TILE_SIZE;
                if (map[py][px] == Treasure) { collectedTreasures++; map[py][px] = Floor; }
                if (map[py][px] == Exit && collectedTreasures >= currentLevelTarget) state = AskingNext;
                if (playerHP <= 0) state = GameOver;
            }

            // 检查警告消息显示时间（3秒后自动消失）
            if (showWarning && warningTimer.getElapsedTime().asSeconds() > 3.0f) {
                showWarning = false;
            }

            // --- 渲染部分 ---
            window.clear(sf::Color(15, 15, 25));
            for (int y = 0; y < MAP_H; y++) {
                for (int x = 0; x < MAP_W; x++) {
                    sf::RectangleShape r({TILE_SIZE - 1.f, TILE_SIZE - 1.f});
                    r.setPosition({(float)x * TILE_SIZE, (float)y * TILE_SIZE + UI_HEIGHT});
                    if (map[y][x] == Wall) r.setFillColor(sf::Color(40, 40, 50));
                    else if (map[y][x] == Floor) r.setFillColor(sf::Color(20, 20, 30));
                    else if (map[y][x] == Exit) r.setFillColor(collectedTreasures >= currentLevelTarget ? sf::Color::Green : sf::Color(0, 40, 0));
                    else if (map[y][x] == Treasure) r.setFillColor(sf::Color::Yellow);
                    window.draw(r);
                }
            }

            if (state == Playing || state == AskingNext || state == GameOver) {
                for (auto& e : enemies) {
                    sf::RectangleShape er({30.f, 30.f}); er.setFillColor(sf::Color::Red);
                    er.setPosition({e.pos.x + 5.f, e.pos.y + UI_HEIGHT + 5.f}); window.draw(er);
                }
                sf::CircleShape p(15.f); p.setFillColor(collectedTreasures >= currentLevelTarget ? sf::Color::Yellow : sf::Color::Cyan);
                p.setPosition({playerPos.x + 5.f, playerPos.y + UI_HEIGHT + 5.f}); window.draw(p);
            }

            // UI
            sf::RectangleShape uiBg({(float)MAP_W * TILE_SIZE, (float)UI_HEIGHT});
            uiBg.setFillColor(sf::Color(25, 25, 35)); window.draw(uiBg);
            sf::RectangleShape hpBar({(float)(playerHP > 0 ? playerHP : 0) * 10.f, 8.f});
            hpBar.setFillColor(sf::Color(255, 50, 50)); hpBar.setPosition({20, 38}); window.draw(hpBar);

            if (fontLoaded) {
                // 顶部信息栏：添加复活次数显示
                std::string infoText = "Level: " + std::to_string(level) +
                                      "    Treasures: " + std::to_string(collectedTreasures) + " / " + std::to_string(currentLevelTarget) +
                                      "    Revives: " + std::to_string(MAX_REVIVES - reviveCount) + "/" + std::to_string(MAX_REVIVES);
                sf::Text txt(font, infoText, 18);
                txt.setFillColor(sf::Color::White); txt.setPosition({20, 10}); window.draw(txt);

                if (state == Menu) {
                    sf::Text m(font, "DUNGEON MASTER\n\nPRESS ENTER TO START\n\nRevives: " + std::to_string(MAX_REVIVES) + " per game", 40);
                    m.setPosition({350, 250});
                    window.draw(m);
                }
                else if (state == GameOver) {
                    // 绘制半透明遮罩
                    sf::RectangleShape mask({(float)MAP_W * TILE_SIZE, (float)MAP_H * TILE_SIZE});
                    mask.setFillColor(sf::Color(0, 0, 0, 200)); mask.setPosition({0, (float)UI_HEIGHT}); window.draw(mask);

                    // 构建死亡菜单文本
                    int revivesLeft = MAX_REVIVES - reviveCount;
                    std::string deathText = "--- YOU DIED ---\n\n";

                    if (revivesLeft > 0) {
                        deathText += "[1] CONTINUE (Revive) (" + std::to_string(revivesLeft) + " left)\n";
                    } else {
                        // 高亮显示没有复活次数
                        deathText += "[1] CONTINUE (NO REVIVES LEFT!)\n";
                    }

                    deathText += "[2] RESTART (Level 1)\n";
                    deathText += "[3] EXIT GAME";

                    sf::Text m(font, deathText, 40);

                    // 根据是否有复活次数设置颜色
                    if (revivesLeft > 0) {
                        m.setFillColor(sf::Color::Red);
                    } else {
                        // 没有复活次数时使用更醒目的颜色
                        m.setFillColor(sf::Color(255, 100, 100)); // 亮红色
                    }
                    m.setPosition({350, 250});
                    window.draw(m);

                    // 显示警告消息（如果有）
                    if (showWarning) {
                        sf::Text warning(font, reviveWarningMsg, 28);
                        warning.setFillColor(sf::Color::Yellow);
                        // 设置背景框让文字更清晰
                        sf::RectangleShape warningBg({600.f, 50.f});
                        warningBg.setFillColor(sf::Color(0, 0, 0, 180));
                        warningBg.setPosition({250, 500});
                        window.draw(warningBg);

                        warning.setPosition({260, 510});
                        window.draw(warning);
                    }
                }
                else if (state == AskingNext) {
                    sf::Text m(font, "LEVEL CLEAR!\nNEXT LEVEL? (Y/N)", 35);
                    m.setFillColor(sf::Color::Green);
                    m.setPosition({350, 400});
                    window.draw(m);
                }
            }
            window.display();
        }
    }
};

int main() {
    DungeonGame game;
    game.run();
    return 0;
}
