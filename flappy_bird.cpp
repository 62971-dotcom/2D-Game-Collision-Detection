// =====================================================================
//  FLAPPY BIRD  —  Collision Detection Demo #2: AABB (Axis-Aligned
//                  Bounding Box) Rectangle Overlap
// =====================================================================
//  Algorithm:
//    The bird and every pipe are rectangles {x, y, w, h}. Two
//    rectangles overlap only if they overlap on BOTH axes:
//
//        a.x < b.x + b.w   &&   b.x < a.x + a.w     (overlap on X)
//        a.y < b.y + b.h   &&   b.y < a.y + a.h     (overlap on Y)
//
//    Each pipe is two rectangles (top part + bottom part) with a gap
//    between them. The ground is a simple boundary check.
//    Collision uses the SAME integer rectangles that are drawn on
//    screen, so "what you see is what you hit".
//
//  Compile:
//    g++ -std=c++17 -O2 flappy_bird.cpp -o flappy_bird
//
//  Controls: SPACE or W (or Up arrow) to flap, Q to quit, R to restart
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
const int W = 60, H = 22;            // screen size (rows include the ground)
const int GROUND = H - 1;            // ground row
const int BIRD_X = 12, BIRD_W = 2, BIRD_H = 1;
const int PIPE_W = 5, GAP_H = 7, PIPE_SPACING = 24;
const float GRAVITY = 0.09f, FLAP_VELOCITY = -0.8f, MAX_FALL = 1.0f, PIPE_SPEED = 0.5f;

struct Rect { int x, y, w, h; };
struct Pipe { float x; int gapY; bool scored; };

// ======================= COLLISION DETECTION ========================
// AABB overlap test: true if rectangles a and b share at least one cell.
bool overlaps(const Rect& a, const Rect& b) {
    return a.x < b.x + b.w && b.x < a.x + a.w &&   // overlap on the X axis
           a.y < b.y + b.h && b.y < a.y + a.h;     // overlap on the Y axis
}

Rect birdRect(float y)            { return {BIRD_X, (int)std::lround(y), BIRD_W, BIRD_H}; }
Rect topPipeRect(const Pipe& p)   { return {(int)std::floor(p.x), 0, PIPE_W, p.gapY}; }
Rect bottomPipeRect(const Pipe& p) {
    int y = p.gapY + GAP_H;
    return {(int)std::floor(p.x), y, PIPE_W, GROUND - y};
}

bool birdCollides(float birdY, const std::vector<Pipe>& pipes) {
    Rect b = birdRect(birdY);
    if (b.y + b.h > GROUND) return true;                    // hit the ground
    for (const Pipe& p : pipes)
        if (overlaps(b, topPipeRect(p)) || overlaps(b, bottomPipeRect(p)))
            return true;                                    // hit a pipe
    return false;
}
// ====================================================================

std::string pad(std::string s, std::size_t w) { if (s.size() < w) s.append(w - s.size(), ' '); return s; }

void fillRect(std::vector<std::string>& g, const Rect& r, char c) {
    for (int y = std::max(0, r.y); y < std::min(H, r.y + r.h); ++y)
        for (int x = std::max(0, r.x); x < std::min(W, r.x + r.w); ++x)
            g[y][x] = c;
}

void draw(float birdY, float vy, const std::vector<Pipe>& pipes, int score, int best,
          int frame, const std::string& msg) {
    std::vector<std::string> g(H, std::string(W, ' '));

    for (const Pipe& p : pipes) {
        Rect t = topPipeRect(p), b = bottomPipeRect(p);
        fillRect(g, t, '#');
        fillRect(g, b, '#');
        fillRect(g, {t.x, t.y + t.h - 1, t.w, 1}, '=');   // pipe lips (same hitbox)
        fillRect(g, {b.x, b.y, b.w, 1}, '=');
    }
    for (int x = 0; x < W; ++x)                           // scrolling ground
        g[GROUND][x] = ((x + frame / 2) % 4 < 2) ? '=' : '-';

    Rect br = birdRect(birdY);
    if (br.y >= 0 && br.y < H) {
        g[br.y][br.x]     = vy < 0 ? '^' : 'v';           // wing up / wing down
        g[br.y][br.x + 1] = '>';
    }

    std::string f;
    f += pad("  FLAPPY BIRD    Score: " + std::to_string(score) + "    Best: " + std::to_string(best), W + 2) + "\n";
    f += "+" + std::string(W, '-') + "+\n";
    for (int y = 0; y < H; ++y) f += "|" + g[y] + "|\n";
    f += "+" + std::string(W, '-') + "+\n";
    f += pad(msg.empty() ? "  SPACE / W: flap    Q: quit" : msg, W + 2) + "\n";
    term::present(f);
}

int main() {
    term::init();
    std::mt19937 rng(std::random_device{}());
    std::uniform_int_distribution<int> gapDist(2, GROUND - GAP_H - 2);
    int best = 0;
    bool quit = false;

    while (!quit) {
        float birdY = H / 2.0f, vy = 0.0f;
        std::vector<Pipe> pipes;
        int score = 0, frame = 0;
        bool started = false, dead = false;

        term::clear();
        while (!dead && !quit) {
            // ---- input ----
            bool flap = false;
            for (int k; (k = term::getKey()) != -1;) {
                if (k == ' ' || k == 'w') flap = true;
                if (k == 'q') quit = true;
            }
            if (quit) break;

            if (!started) {                                    // "get ready" screen
                birdY = H / 2.0f + std::sin(frame * 0.15f) * 0.6f;
                if (flap) { started = true; pipes.push_back({(float)W + 10, gapDist(rng), false}); }
            }

            if (started) {
                // ---- physics ----
                if (flap) vy = FLAP_VELOCITY;
                vy = std::min(vy + GRAVITY, MAX_FALL);
                birdY += vy;
                if (birdY < 0) { birdY = 0; vy = 0; }          // ceiling

                // ---- pipes ----
                for (Pipe& p : pipes) {
                    p.x -= PIPE_SPEED;
                    if (!p.scored && p.x + PIPE_W < BIRD_X) { p.scored = true; ++score; }
                }
                pipes.erase(std::remove_if(pipes.begin(), pipes.end(),
                                           [](const Pipe& p) { return p.x + PIPE_W < 0; }),
                            pipes.end());
                if (pipes.empty() || pipes.back().x < W - PIPE_SPACING)
                    pipes.push_back({(float)W, gapDist(rng), false});

                // ---- collision ----
                if (birdCollides(birdY, pipes)) dead = true;
            }

            best = std::max(best, score);
            draw(birdY, vy, pipes, score, best, frame,
                 started ? "" : "  Press SPACE / W to start flapping!");
            ++frame;
            term::sleepMs(33);                                 // ~30 FPS
        }
        if (quit) break;

        draw(birdY, vy, pipes, score, best, frame, "  CRASH!  R: restart   Q: quit");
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
