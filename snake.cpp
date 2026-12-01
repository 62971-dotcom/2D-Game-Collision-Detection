// =====================================================================
//  SNAKE  —  Collision Detection Demo #1: Grid / Point Collision
// =====================================================================
//  Algorithm:
//    The world is a grid, so two things collide when they occupy the
//    SAME CELL (x1 == x2 && y1 == y2). Every tick we compute where the
//    head WILL be and test that cell against:
//       1. the walls  (is the cell outside the grid?)
//       2. the body   (does the cell equal any body segment?)
//       3. the food   (does the cell equal the food cell?)
//
//  Compile:
//    g++ -std=c++17 -O2 snake.cpp -o snake        (Linux / macOS / MinGW)
//    Visual Studio / Dev-C++ / Code::Blocks: just build the file.
//
//  Controls: W A S D or arrow keys, Q to quit, R to restart
// =====================================================================
#include <algorithm>
#include <cctype>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <deque>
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
inline int getKey() {                       // -1 if no key waiting
    if (!_kbhit()) return -1;
    int c = _getch();
    if (c == 0 || c == 224) {               // arrow keys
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
    raw.c_lflag &= ~(ICANON | ECHO);        // no line buffering, no echo
    raw.c_cc[VMIN] = 0; raw.c_cc[VTIME] = 0; // non-blocking read
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    std::signal(SIGINT, [](int) { restore(); std::_Exit(0); });
    std::fputs("\033[2J\033[?25l", stdout); std::fflush(stdout);
}
inline void clear() { std::fputs("\033[2J\033[H", stdout); }
inline void home()  { std::fputs("\033[H", stdout); }
inline int getKey() {
    unsigned char c;
    if (read(STDIN_FILENO, &c, 1) != 1) return -1;
    if (c == 27) {                          // arrow keys: ESC [ A/B/C/D
        unsigned char s[2];
        if (read(STDIN_FILENO, &s[0], 1) == 1 && read(STDIN_FILENO, &s[1], 1) == 1 && s[0] == '[')
            switch (s[1]) { case 'A': return 'w'; case 'B': return 's'; case 'D': return 'a'; case 'C': return 'd'; }
        return -1;
    }
    return std::tolower(c);
}
#endif
inline void sleepMs(int ms) { std::this_thread::sleep_for(std::chrono::milliseconds(ms)); }
inline void present(const std::string& frame) {   // draw whole frame at once (no flicker)
    home(); std::fwrite(frame.data(), 1, frame.size(), stdout); std::fflush(stdout);
}
} // namespace term
// --------------------------------------------------------------------

struct Point { int x, y; };
inline bool operator==(Point a, Point b) { return a.x == b.x && a.y == b.y; }

const int W = 24;   // grid columns (each cell is drawn 2 chars wide so it looks square)
const int H = 18;   // grid rows

// ======================= COLLISION DETECTION ========================
// 1) Wall collision: the cell lies outside the grid boundaries.
bool hitsWall(Point p) {
    return p.x < 0 || p.x >= W || p.y < 0 || p.y >= H;
}

// 2) Self collision: the cell equals one of the body segments.
//    When the snake is NOT growing this tick, the tail will move out of
//    its cell at the same moment the head moves in, so we skip the tail.
//    (Linear scan = O(n). For huge snakes, use a bool grid[H][W] for O(1).)
bool hitsBody(Point p, const std::deque<Point>& body, bool skipTail) {
    std::size_t n = body.size() - (skipTail ? 1 : 0);
    for (std::size_t i = 0; i < n; ++i)
        if (body[i] == p) return true;
    return false;
}

// 3) Food collision is simply: head == food   (see main loop)
// ====================================================================

// Place food on a random cell that is NOT covered by the snake
// (uses the same body-collision test).
Point spawnFood(const std::deque<Point>& body, std::mt19937& rng) {
    std::vector<Point> freeCells;
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            if (!hitsBody({x, y}, body, false)) freeCells.push_back({x, y});
    std::uniform_int_distribution<std::size_t> pick(0, freeCells.size() - 1);
    return freeCells[pick(rng)];
}

std::string pad(std::string s, std::size_t w) { if (s.size() < w) s.append(w - s.size(), ' '); return s; }

void draw(const std::deque<Point>& snake, Point food, int score, int best, const std::string& msg) {
    std::vector<std::string> grid(H, std::string(W * 2, ' '));
    auto put = [&](Point p, const char* s) { grid[p.y][p.x * 2] = s[0]; grid[p.y][p.x * 2 + 1] = s[1]; };

    put(food, "<>");
    for (std::size_t i = 1; i < snake.size(); ++i) put(snake[i], "[]");
    put(snake.front(), "()");

    const std::size_t width = W * 2 + 4;
    std::string f;
    f += pad("  SNAKE    Score: " + std::to_string(score) + "    Best: " + std::to_string(best), width) + "\n";
    f += std::string(width, '#') + "\n";
    for (int y = 0; y < H; ++y) f += "##" + grid[y] + "##\n";
    f += std::string(width, '#') + "\n";
    f += pad(msg.empty() ? "  WASD / arrows: move    Q: quit" : msg, width) + "\n";
    term::present(f);
}

int main() {
    term::init();
    std::mt19937 rng(std::random_device{}());
    int best = 0;
    bool quit = false;

    while (!quit) {
        std::deque<Point> snake = {{W / 2, H / 2}, {W / 2 - 1, H / 2}, {W / 2 - 2, H / 2}};
        Point dir = {1, 0};
        std::deque<Point> queued;            // buffered turns, so fast key presses aren't lost
        Point food = spawnFood(snake, rng);
        int score = 0;
        bool over = false, won = false;

        term::clear();
        while (!over && !quit) {
            // ---- input ----
            for (int k; (k = term::getKey()) != -1;) {
                Point nd = {0, 0};
                switch (k) {
                    case 'w': nd = {0, -1}; break;
                    case 's': nd = {0,  1}; break;
                    case 'a': nd = {-1, 0}; break;
                    case 'd': nd = {1,  0}; break;
                    case 'q': quit = true;  break;
                }
                if (nd.x == 0 && nd.y == 0) continue;
                Point last = queued.empty() ? dir : queued.back();
                bool reverse = (nd.x == -last.x && nd.y == -last.y);
                if (!reverse && !(nd == last) && queued.size() < 3) queued.push_back(nd);
            }
            if (quit) break;
            if (!queued.empty()) { dir = queued.front(); queued.pop_front(); }

            // ---- move + collision checks ----
            Point head = {snake.front().x + dir.x, snake.front().y + dir.y};
            bool eating = (head == food);                       // food collision

            if (hitsWall(head) || hitsBody(head, snake, !eating)) {
                over = true;                                    // wall or self collision
            } else {
                snake.push_front(head);
                if (eating) {
                    score += 10;
                    if ((int)snake.size() == W * H) { won = over = true; }
                    else food = spawnFood(snake, rng);
                } else {
                    snake.pop_back();
                }
            }

            best = std::max(best, score);
            draw(snake, food, score, best, "");
            term::sleepMs(std::max(55, 130 - (int)snake.size() * 2));   // speeds up as you grow
        }
        if (quit) break;

        draw(snake, food, score, best, won ? "  YOU WIN!  R: restart   Q: quit"
                                           : "  GAME OVER!  R: restart   Q: quit");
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
