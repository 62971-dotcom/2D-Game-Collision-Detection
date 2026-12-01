// =====================================================================
//  CAR RACING  —  Collision Detection Demo #3: Two-Phase Detection
//                 (Broad phase AABB  +  Narrow phase per-pixel)
// =====================================================================
//  Algorithm:
//    1. BROAD PHASE  – cheap AABB rectangle test. If the bounding boxes
//       of two cars don't overlap, they definitely don't collide.
//    2. NARROW PHASE – only if the boxes overlap, look at the actual
//       sprite characters inside the overlapping region. It's a hit only
//       if BOTH sprites have a solid (non-space) character in the same
//       cell. So clipping a car's empty corner is not a crash.
//
//    The same AABB test is also used when spawning traffic, so new cars
//    never appear on top of each other.
//
//  Compile:
//    g++ -std=c++17 -O2 car_racing.cpp -o car_racing
//
//  Controls: A/D (or Left/Right) steer, W/S (or Up/Down) move,
//            Q quit, R restart
// =====================================================================
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <thread>
#include <vector>

// ---------------- tiny cross-platform terminal layer ----------------
#ifdef _WIN32
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
  #include <conio.h>
#else
  #include <termios.h>
  #include <unistd.h>
#endif

namespace term {
#ifdef _WIN32
inline void showCursor(bool show) {
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    CONSOLE_CURSOR_INFO ci; GetConsoleCursorInfo(h, &ci);
    ci.bVisible = show ? TRUE : FALSE; SetConsoleCursorInfo(h, &ci);
}
inline void init()    { std::system("cls"); showCursor(false); }
inline void restore() { showCursor(true); }
inline void clear()   { std::system("cls"); }
inline void home()    { COORD c = {0, 0}; SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), c); }
inline int getKey() {
    if (!_kbhit()) return -1;
    int c = _getch();
    if (c == 0 || c == 224) {
        switch (_getch()) { case 72: return 'w'; case 80: return 's'; case 75: return 'a'; case 77: return 'd'; }
        return -1;
    }
    return std::tolower(c);
}
#else
inline termios& saved() { static termios t; return t; }
inline void restore() {
    tcsetattr(STDIN_FILENO, TCSANOW, &saved());
    std::fputs("\033[?25h\n", stdout); std::fflush(stdout);
}
inline void init() {
    tcgetattr(STDIN_FILENO, &saved());
    termios raw = saved();
    raw.c_lflag &= ~(ICANON | ECHO);
    raw.c_cc[VMIN] = 0; raw.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    std::signal(SIGINT, [](int) { restore(); std::_Exit(0); });
    std::fputs("\033[2J\033[?25l", stdout); std::fflush(stdout);
}
inline void clear() { std::fputs("\033[2J\033[H", stdout); }
inline void home()  { std::fputs("\033[H", stdout); }
inline int getKey() {
    unsigned char c;
    if (read(STDIN_FILENO, &c, 1) != 1) return -1;
    if (c == 27) {
        unsigned char s[2];
        if (read(STDIN_FILENO, &s[0], 1) == 1 && read(STDIN_FILENO, &s[1], 1) == 1 && s[0] == '[')
            switch (s[1]) { case 'A': return 'w'; case 'B': return 's'; case 'D': return 'a'; case 'C': return 'd'; }
        return -1;
    }
    return std::tolower(c);
}
#endif
inline void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline void present(const std::string& frame) {
    home(); std::fwrite(frame.data(), 1, frame.size(), stdout); std::fflush(stdout);
}
} // namespace term
// --------------------------------------------------------------------

// ---- world settings ----
const int ROAD_W = 26;               // drivable width (3 lanes of 8 + 2 dividers)
const int H = 22;                    // screen rows
const int CAR_W = 3, CAR_H = 3;

typedef const char* Sprite[CAR_H];
// Spaces are "empty" – they never count in the narrow-phase test.
Sprite PLAYER  = {" ^ ", "|#|", "O-O"};
Sprite ENEMY_A = {"o-o", "|X|", " v "};
Sprite ENEMY_B = {"o-o", "[%]", "o-o"};
const char* const* ENEMY_SPRITES[] = {ENEMY_A, ENEMY_B};

struct Rect  { int x, y, w, h; };
struct Enemy { int x; float y; int type; bool passed; };

// ======================= COLLISION DETECTION ========================
// Broad phase: AABB rectangle overlap.
bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w &&
           a.y < b.y + b.h && b.y < a.y + a.h;
}

// Narrow phase: check only the cells inside the intersection of the two
// boxes. Hit if both sprites have a solid character in the same cell.
bool spritesTouch(const Rect& a, const char* const* sa, const Rect& b, const char* const* sb) {
    int x0 = std::max(a.x, b.x), x1 = std::min(a.x + a.w, b.x + b.w);
    int y0 = std::max(a.y, b.y), y1 = std::min(a.y + a.h, b.y + b.h);
    for (int y = y0; y < y1; ++y)
        for (int x = x0; x < x1; ++x)
            if (sa[y - a.y][x - a.x] != ' ' && sb[y - b.y][x - b.x] != ' ')
                return true;
    return false;
}

bool carsCollide(const Rect& a, const char* const* sa, const Rect& b, const char* const* sb) {
    if (!overlaps(a, b)) return false;        // broad phase rejects most pairs quickly
    return spritesTouch(a, sa, b, sb);        // narrow phase for the few close ones
}
// Note: traffic moves at most 1 row per tick and cars are 3 rows tall,
// so a car can never "tunnel" through another between two frames.
// ====================================================================

Rect enemyRect(const Enemy& e) { return {e.x, (int)std::floor(e.y), CAR_W, CAR_H}; }

std::string pad(std::string s, std::size_t w) { if (s.size() < w) s.append(w - s.size(), ' '); return s; }

void drawSprite(std::vector<std::string>& g, const Rect& r, const char* const* s) {
    for (int y = 0; y < CAR_H; ++y)
        for (int x = 0; x < CAR_W; ++x) {
            int gy = r.y + y, gx = r.x + x;
            if (s[y][x] != ' ' && gy >= 0 && gy < H && gx >= 0 && gx < ROAD_W) g[gy][gx] = s[y][x];
        }
}

void draw(const Rect& player, const std::vector<Enemy>& enemies, int score, int best,
          float speed, float distance, const std::string& msg) {
    int off = (int)distance;
    std::vector<std::string> g(H, std::string(ROAD_W, ' '));

    for (int y = 0; y < H; ++y) {                              // scrolling lane markers
        bool on = (((y - off) % 4) + 4) % 4 < 2;
        if (on) { g[y][8] = ':'; g[y][17] = ':'; }
    }
    for (const Enemy& e : enemies) drawSprite(g, enemyRect(e), ENEMY_SPRITES[e.type]);
    drawSprite(g, player, PLAYER);

    std::vector<std::string> hud(H);
    hud[1]  = "CAR RACING";
    hud[3]  = "Score : " + std::to_string(score);
    hud[4]  = "Best  : " + std::to_string(best);
    hud[5]  = "Speed : " + std::to_string((int)(speed * 200)) + " km/h";
    hud[8]  = "A/D  steer";
    hud[9]  = "W/S  forward/back";
    hud[10] = "Q    quit";
    hud[13] = msg;

    std::string f;
    for (int y = 0; y < H; ++y) {
        char edge = (((y - off) % 2) + 2) % 2 ? ':' : '|';     // scrolling road edge
        f += " "; f += edge; f += g[y]; f += edge;
        f += "   " + pad(hud[y], 32) + "\n";
    }
    term::present(f);
}

int main() {
    term::init();
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> xDist(0, ROAD_W - CAR_W), typeDist(0, 1);
    int best = 0;
    bool quit = false;

    while (!quit) {
        Rect player = {ROAD_W / 2 - 1, H - CAR_H - 1, CAR_W, CAR_H};
        std::vector<Enemy> enemies;
        int score = 0, spawnTimer = 0;
        float distance = 0;
        bool crashed = false;
        float speed = 0.30f;

        term::clear();
        while (!crashed && !quit) {
            speed = std::min(1.0f, 0.30f + score * 0.012f);   // rows per tick (max 1)

            // ---- input ----
            for (int k; (k = term::getKey()) != -1;) {
                switch (k) {
                    case 'a': player.x -= 2; break;
                    case 'd': player.x += 2; break;
                    case 'w': player.y -= 1; break;
                    case 's': player.y += 1; break;
                    case 'q': quit = true;   break;
                }
            }
            if (quit) break;
            player.x = std::max(0, std::min(ROAD_W - CAR_W, player.x));   // stay on the road
            player.y = std::max(H / 2, std::min(H - CAR_H, player.y));

            // ---- spawn traffic (AABB keeps new cars apart) ----
            if (--spawnTimer <= 0) {
                Enemy e = {xDist(rng), (float)-CAR_H, typeDist(rng), false};
                Rect zone = {e.x - 1, (int)e.y - 2, CAR_W + 2, CAR_H + 4};  // box with a safety margin
                bool clear = true;
                for (const Enemy& o : enemies) if (overlaps(zone, enemyRect(o))) { clear = false; break; }
                if (clear) {
                    enemies.push_back(e);
                    spawnTimer = std::max(6, 18 - score / 3);
                }
            }

            // ---- move traffic + score ----
            for (Enemy& e : enemies) {
                e.y += speed;
                if (!e.passed && e.y > player.y + CAR_H) { e.passed = true; ++score; }
            }
            enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
                                         [](const Enemy& e) { return e.y >= H; }),
                          enemies.end());
            distance += speed;

            // ---- collision ----
            for (const Enemy& e : enemies)
                if (carsCollide(player, PLAYER, enemyRect(e), ENEMY_SPRITES[e.type])) { crashed = true; break; }

            best = std::max(best, score);
            draw(player, enemies, score, best, speed, distance, "");
            term::sleepMs(40);
        }
        if (quit) break;

        draw(player, enemies, score, best, speed, distance, "CRASH!  R: restart  Q: quit");
        for (;;) {
            int k = term::getKey();
            if (k == 'r') break;
            if (k == 'q') { quit = true; break; }
            term::sleepMs(30);
        }
    }
    term::restore();
    return 0;
}
